/*
 * BMCU诊断工具 - 检查LED红色和电机不动的原因
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <stdint.h>
#include <time.h>
#include <linux/serial.h>

uint8_t crc8_calc(const uint8_t *data, size_t len) {
    static uint8_t table[256];
    static int init = 0;
    if (!init) {
        for (int i = 0; i < 256; i++) {
            uint8_t crc = i;
            for (int j = 0; j < 8; j++)
                crc = (crc & 0x80) ? ((crc << 1) ^ 0x39) & 0xFF : (crc << 1) & 0xFF;
            table[i] = crc;
        }
        init = 1;
    }
    uint8_t crc = 0x66;
    for (size_t i = 0; i < len; i++) crc = table[crc ^ data[i]];
    return crc;
}

uint16_t crc16_calc(const uint8_t *data, size_t len) {
    static uint16_t table[256];
    static int init = 0;
    if (!init) {
        for (int i = 0; i < 256; i++) {
            uint16_t val = i << 8;
            for (int j = 0; j < 8; j++)
                val = (val & 0x8000) ? ((val << 1) ^ 0x1021) & 0xFFFF : (val << 1) & 0xFFFF;
            table[i] = val;
        }
        init = 1;
    }
    uint16_t val = 0x913D;
    for (size_t i = 0; i < len; i++)
        val = table[((val >> 8) ^ data[i]) & 0xFF] ^ ((val << 8) & 0xFFFF);
    return val & 0xFFFF;
}

int setup_serial(const char *dev) {
    int fd = open(dev, O_RDWR | O_NOCTTY);
    if (fd < 0) { perror("打开串口"); return -1; }

    struct termios tty;
    memset(&tty, 0, sizeof(tty));
    tty.c_cflag = B38400 | CS8 | CREAD | CLOCAL;
    tty.c_cc[VMIN] = 0;
    tty.c_cc[VTIME] = 1;
    tcsetattr(fd, TCSANOW, &tty);

    struct serial_struct serinfo;
    if (ioctl(fd, TIOCGSERIAL, &serinfo) == 0) {
        serinfo.custom_divisor = serinfo.baud_base / 1250000;
        serinfo.flags = (serinfo.flags & ~ASYNC_SPD_MASK) | ASYNC_SPD_CUST;
        ioctl(fd, TIOCSSERIAL, &serinfo);
    }
    return fd;
}

void analyze_response_packets(int fd, int duration) {
    uint8_t raw[1024];
    uint8_t decoded[50000];
    int dec_len = 0;
    int valid_packets = 0;
    int motion_responses = 0;
    int has_error_packets = 0;

    time_t start = time(NULL);
    while (time(NULL) - start < duration) {
        int n = read(fd, raw, sizeof(raw));
        if (n > 0) {
            for (int i = 0; i < n && dec_len < (int)sizeof(decoded) - 100; i++) {
                decoded[dec_len++] = raw[i] & 0x3F;
            }

            // 查找完整包
            for (int i = 0; i < dec_len - 8; i++) {
                if (decoded[i] != 0x3D) continue;

                for (int len = 8; len <= 63 && i + len <= dec_len; len++) {
                    uint16_t crc_r = decoded[i + len - 2] | (decoded[i + len - 1] << 8);
                    uint16_t crc_c = crc16_calc(&decoded[i], len - 2);

                    if (crc_r == crc_c) {
                        valid_packets++;

                        // 分析包内容
                        uint8_t cmd = (len > 4) ? decoded[i + 4] : 0;

                        printf("\n✓ 收到有效包 #%d:\n", valid_packets);
                        printf("  长度: %d字节\n", len);
                        printf("  命令: 0x%02X ", cmd);

                        switch(cmd) {
                            case 0x20:
                                printf("(心跳应答)\n");
                                break;
                            case 0x03:
                            case 0x04:
                                printf("(运动控制应答)\n");
                                motion_responses++;

                                if (len >= 10) {
                                    printf("  AMS编号: %d\n", decoded[i + 5]);
                                    printf("  状态标志: 0x%02X\n", decoded[i + 6]);
                                    printf("  在线标志: 0x%02X ", decoded[i + 9]);

                                    // 解析在线标志
                                    uint8_t online = decoded[i + 9];
                                    printf("(");
                                    for (int slot = 0; slot < 4; slot++) {
                                        if (online & (1 << slot)) {
                                            printf("仓%d在线 ", slot);
                                        }
                                    }
                                    printf(")\n");

                                    // 检查错误标志
                                    if (decoded[i + 6] == 0x00) {
                                        printf("  ⚠ 警告: 状态标志为0x00 (可能错误状态)\n");
                                        has_error_packets++;
                                    }
                                }
                                break;
                            case 0x05:
                                printf("(上线检测应答)\n");
                                break;
                            default:
                                printf("(其他命令)\n");
                        }

                        printf("  原始数据: ");
                        for (int k = 0; k < len && k < 20; k++) {
                            printf("%02X ", decoded[i + k]);
                        }
                        if (len > 20) printf("...");
                        printf("\n");

                        memmove(decoded, &decoded[i + len], dec_len - i - len);
                        dec_len -= (i + len);
                        break;
                    }
                }
            }

            if (dec_len > 40000) {
                memmove(decoded, &decoded[30000], dec_len - 30000);
                dec_len -= 30000;
            }
        }
        usleep(10000);
    }

    printf("\n════════════════════════════════════════\n");
    printf("统计:\n");
    printf("  有效包总数: %d\n", valid_packets);
    printf("  运动控制响应: %d\n", motion_responses);
    printf("  疑似错误包: %d\n", has_error_packets);

    if (motion_responses == 0) {
        printf("\n⚠ 严重问题: 没有收到任何运动控制响应!\n");
        printf("  可能原因:\n");
        printf("  1. BMCU不认为自己已上线\n");
        printf("  2. 设备类型未正确设置\n");
        printf("  3. BMCU处于错误状态\n");
    }
}

int main() {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║      BMCU诊断工具                      ║\n");
    printf("║   检查LED红色和电机不动原因            ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    int fd = setup_serial("/dev/ttyUSB0");
    if (fd < 0) return 1;

    printf("✓ 串口已打开\n\n");

    // 测试1: 监听5秒，看BMCU是否持续广播
    printf("【测试1】监听BMCU自主广播 (5秒)\n");
    printf("════════════════════════════════════════\n");
    printf("目的: 检查BMCU是否正常运行\n\n");

    tcflush(fd, TCIFLUSH);
    analyze_response_packets(fd, 5);

    // 测试2: 发送心跳包
    printf("\n\n【测试2】发送心跳包并检查响应\n");
    printf("════════════════════════════════════════\n");

    uint8_t heartbeat[] = {0x3D, 0xC0, 0x08, 0x00, 0x20, 0x00, 0x00, 0x00};
    heartbeat[3] = crc8_calc(heartbeat, 3);
    uint16_t crc = crc16_calc(heartbeat, 6);
    heartbeat[5] = crc & 0xFF;
    heartbeat[6] = (crc >> 8) & 0xFF;

    tcflush(fd, TCIFLUSH);
    write(fd, heartbeat, sizeof(heartbeat));
    printf("→ 已发送心跳包\n\n");

    analyze_response_packets(fd, 3);

    // 测试3: 发送长格式版本查询
    printf("\n\n【测试3】发送版本查询 (设置设备类型)\n");
    printf("════════════════════════════════════════\n");

    uint8_t version[17] = {0};
    version[0] = 0x3D;
    version[1] = 0x00;
    version[2] = 0x11;
    version[3] = 0x00;
    version[7] = 0x00;
    version[8] = 0x07;  // 目标地址 0x0700 (AMS)
    version[11] = 0x03;
    version[12] = 0x01;

    version[6] = crc8_calc(version, 6);
    crc = crc16_calc(version, 15);
    version[15] = crc & 0xFF;
    version[16] = (crc >> 8) & 0xFF;

    tcflush(fd, TCIFLUSH);
    write(fd, version, sizeof(version));
    printf("→ 已发送版本查询 (目标0x0700)\n\n");

    analyze_response_packets(fd, 3);

    // 测试4: 发送运动控制命令
    printf("\n\n【测试4】发送运动控制命令\n");
    printf("════════════════════════════════════════\n");

    uint8_t motion[62] = {0};
    motion[0] = 0x3D;
    motion[1] = 0xC0;
    motion[2] = 0x3C;
    motion[4] = 0x04;
    motion[5] = 0x00;  // AMS编号
    motion[6] = 0x03;  // 状态标志
    motion[7] = 0x00;  // 运动标志
    motion[9] = 0x00;  // 料仓0

    motion[3] = crc8_calc(motion, 3);
    crc = crc16_calc(motion, 60);
    motion[60] = crc & 0xFF;
    motion[61] = (crc >> 8) & 0xFF;

    tcflush(fd, TCIFLUSH);
    write(fd, motion, sizeof(motion));
    printf("→ 已发送运动控制 (料仓0送料)\n");
    printf("  观察LED颜色和电机...\n\n");

    analyze_response_packets(fd, 5);

    close(fd);

    printf("\n\n╔════════════════════════════════════════╗\n");
    printf("║  诊断完成                              ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    printf("LED红色可能原因:\n");
    printf("  1. 压力传感器异常 (MC_PULL_stu[i] == 1)\n");
    printf("  2. AS5600磁编码器未检测到\n");
    printf("  3. BMCU处于错误/初始化状态\n");
    printf("  4. 电机驱动问题\n\n");

    printf("下一步调试:\n");
    printf("  1. 检查BMCU硬件: AS5600传感器、电机连接\n");
    printf("  2. 查看BMCU是否有串口调试输出\n");
    printf("  3. 尝试重新刷写BMCU固件\n");
    printf("  4. 检查BMCU供电电压是否正常\n\n");

    return 0;
}
