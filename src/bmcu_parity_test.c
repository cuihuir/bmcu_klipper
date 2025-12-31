/*
 * BMCU奇偶校验测试 - 尝试不同的串口配置
 * 测试8E1模式是否能让BMCU识别我们的数据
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

int setup_serial(const char *dev, int use_parity) {
    int fd = open(dev, O_RDWR | O_NOCTTY);
    if (fd < 0) return -1;

    struct termios tty;
    memset(&tty, 0, sizeof(tty));

    // 基础配置
    if (use_parity) {
        // 8E1: 8数据位 + 偶校验 + 1停止位
        tty.c_cflag = B38400 | CS8 | PARENB | CREAD | CLOCAL;
        tty.c_iflag = IGNPAR;  // 忽略校验错误（用于接收）
        printf("✓ 使用8E1模式 (8数据位 + 偶校验)\n");
    } else {
        // 8N1: 8数据位 + 无校验 + 1停止位
        tty.c_cflag = B38400 | CS8 | CREAD | CLOCAL;
        printf("✓ 使用8N1模式 (8数据位 + 无校验)\n");
    }

    tty.c_cc[VMIN] = 0;
    tty.c_cc[VTIME] = 1;
    tcsetattr(fd, TCSANOW, &tty);

    // 设置自定义波特率1250000
    struct serial_struct serinfo;
    if (ioctl(fd, TIOCGSERIAL, &serinfo) == 0) {
        serinfo.custom_divisor = serinfo.baud_base / 1250000;
        serinfo.flags = (serinfo.flags & ~ASYNC_SPD_MASK) | ASYNC_SPD_CUST;
        ioctl(fd, TIOCSSERIAL, &serinfo);
    }
    return fd;
}

void monitor_responses(int fd, int duration_sec) {
    printf("← 监听BMCU响应 (%d秒)...\n", duration_sec);

    uint8_t raw[2048];
    int total_bytes = 0;
    int got_any_response = 0;

    time_t start = time(NULL);
    while (time(NULL) - start < duration_sec) {
        int n = read(fd, raw, sizeof(raw));
        if (n > 0) {
            total_bytes += n;
            got_any_response = 1;

            printf("  收到 %d 字节: ", n);
            for (int i = 0; i < n && i < 16; i++) {
                printf("%02X ", raw[i]);
            }
            if (n > 16) printf("... (+%d)", n - 16);
            printf("\n");

            // 解码查找心跳响应
            for (int i = 0; i < n - 7; i++) {
                uint8_t decoded[8];
                for (int j = 0; j < 8 && i + j < n; j++) {
                    decoded[j] = raw[i + j] & 0x3F;
                }

                // 检查心跳响应特征: 3D 00 08 xx 20
                if (decoded[0] == 0x3D && decoded[1] == 0x00 &&
                    decoded[2] == 0x08 && decoded[4] == 0x20) {
                    uint16_t crc_r = decoded[5] | (decoded[6] << 8);
                    uint16_t crc_c = crc16_calc(decoded, 6);
                    if (crc_r == crc_c) {
                        printf("  ✓✓✓ 发现心跳响应! BMCU识别了我们的命令! ✓✓✓\n");
                        return;
                    }
                }
            }
        }
        usleep(10000);
    }

    if (got_any_response) {
        printf("  ⚠ 收到 %d 字节但没有心跳响应\n", total_bytes);
    } else {
        printf("  ✗ 没有收到任何响应\n");
    }
}

void test_mode(const char *mode_name, int use_parity) {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  测试: %-32s ║\n", mode_name);
    printf("╚════════════════════════════════════════╝\n\n");

    int fd = setup_serial("/dev/ttyUSB0", use_parity);
    if (fd < 0) {
        printf("✗ 打开串口失败\n");
        return;
    }

    // 准备心跳包
    uint8_t heartbeat[8] = {0x3D, 0xC0, 0x08, 0x00, 0x20, 0x00, 0x00, 0x00};
    heartbeat[3] = crc8_calc(heartbeat, 3);
    uint16_t crc = crc16_calc(heartbeat, 6);
    heartbeat[5] = crc & 0xFF;
    heartbeat[6] = (crc >> 8) & 0xFF;

    printf("→ 发送3个心跳包...\n");
    for (int i = 0; i < 3; i++) {
        // 清空缓冲区
        tcflush(fd, TCIOFLUSH);
        uint8_t dummy[1024];
        while (read(fd, dummy, sizeof(dummy)) > 0);

        // 发送心跳
        write(fd, heartbeat, sizeof(heartbeat));
        printf("  #%d 已发送: ", i + 1);
        for (int j = 0; j < 8; j++) printf("%02X ", heartbeat[j]);
        printf("\n");

        // 监听响应
        monitor_responses(fd, 2);

        sleep(1);
    }

    close(fd);
}

int main() {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  BMCU串口配置测试                      ║\n");
    printf("║  测试不同的奇偶校验配置                ║\n");
    printf("╚════════════════════════════════════════╝\n");

    printf("\n目标: 找到让BMCU识别我们心跳包的配置\n");
    printf("观察: LED是否变色\n\n");

    printf("按Enter开始测试...");
    getchar();

    // 测试1: 标准8N1模式（当前使用的）
    test_mode("8N1 (无校验) - 当前方案", 0);

    printf("\n\n请观察LED颜色，按Enter继续下一个测试...");
    getchar();

    // 测试2: 8E1模式（8位+偶校验）
    test_mode("8E1 (偶校验) - 匹配BMCU硬件", 1);

    printf("\n\n╔════════════════════════════════════════╗\n");
    printf("║  测试完成                              ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    printf("结果分析:\n");
    printf("  - 如果8E1模式有心跳响应 → 使用8E1!\n");
    printf("  - 如果两种都没响应 → 需要抓取A1 mini数据\n");
    printf("  - 如果LED变色 → 立即告诉我哪个模式!\n\n");

    return 0;
}
