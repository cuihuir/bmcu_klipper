/*
 * BMCU运动控制调试工具
 * 详细显示发送/接收的每个包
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

void print_packet_analysis(const uint8_t *pkt, int len) {
    printf("\n包分析:\n");
    printf("  帧头: 0x%02X %s\n", pkt[0], pkt[0] == 0x3D ? "✓" : "✗");
    printf("  类型: 0x%02X ", pkt[1]);
    if (pkt[1] & 0x80) {
        printf("(短包, 序号=%d)\n", (pkt[1] >> 3) & 0x07);
    } else {
        printf("(长包)\n");
    }
    printf("  长度: %d字节\n", pkt[2]);
    printf("  CRC8: 0x%02X (位置3)\n", pkt[3]);
    printf("  命令: 0x%02X ", pkt[4]);
    switch(pkt[4]) {
        case 0x03: printf("(运动控制-短)\n"); break;
        case 0x04: printf("(运动控制-长)\n"); break;
        case 0x05: printf("(上线检测)\n"); break;
        case 0x20: printf("(心跳)\n"); break;
        default: printf("(未知)\n");
    }
    
    if (pkt[4] == 0x04 && len >= 10) {
        printf("  AMS编号: %d\n", pkt[5]);
        printf("  状态标志: 0x%02X\n", pkt[6]);
        printf("  运动标志: 0x%02X\n", pkt[7]);
        printf("  料仓: %d ", pkt[9]);
        if (pkt[9] == 0xFF) printf("(退料)\n");
        else printf("\n");
    }
    
    uint16_t crc = pkt[len-2] | (pkt[len-1] << 8);
    printf("  CRC16: 0x%04X\n", crc);
}

void send_and_show(int fd, uint8_t *pkt, int len, const char *desc) {
    printf("\n════════════════════════════════════════\n");
    printf("→ 发送: %s\n", desc);
    printf("════════════════════════════════════════\n");
    
    printf("原始数据 (%d字节):\n  ", len);
    for (int i = 0; i < len; i++) {
        printf("%02X ", pkt[i]);
        if ((i + 1) % 16 == 0 && i < len - 1) printf("\n  ");
    }
    printf("\n");
    
    print_packet_analysis(pkt, len);
    
    int n = write(fd, pkt, len);
    printf("\n✓ 已发送 %d 字节\n", n);
    
    // 清空接收缓冲区（发送前可能有残留数据）
    tcflush(fd, TCIFLUSH);
}

void receive_and_analyze(int fd, int duration) {
    printf("\n════════════════════════════════════════\n");
    printf("← 接收响应 (%d秒)...\n", duration);
    printf("════════════════════════════════════════\n");

    uint8_t raw[1024];
    uint8_t decoded[10000];
    int dec_len = 0;
    int raw_total = 0;
    int packet_count = 0;

    time_t start = time(NULL);
    while (time(NULL) - start < duration) {
        int n = read(fd, raw, sizeof(raw));
        if (n > 0) {
            raw_total += n;
            printf("\n收到原始数据: %d字节 (累计%d)\n  ", n, raw_total);
            for (int i = 0; i < n && i < 32; i++) {
                printf("%02X ", raw[i]);
            }
            if (n > 32) printf("...");
            printf("\n");

            // 解码 - ADD BOUNDS CHECK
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
                        packet_count++;
                        printf("\n✓ 找到有效包 #%d (长度=%d, CRC16=%04X)\n", packet_count, len, crc_r);
                        printf("  数据: ");
                        for (int k = 0; k < len && k < 40; k++) {
                            printf("%02X ", decoded[i + k]);
                        }
                        if (len > 40) printf("...");
                        printf("\n");
                        
                        // 详细解析
                        if (decoded[i + 4] == 0x04 || decoded[i + 4] == 0x03) {
                            printf("  >>> 这是运动控制响应！\n");
                            if (len >= 10) {
                                printf("      AMS=%d, 状态=0x%02X, 料仓=%d\n",
                                       decoded[i + 5], decoded[i + 6], 
                                       len >= 17 ? decoded[i + 16] : 0);
                            }
                        }
                        
                        memmove(decoded, &decoded[i + len], dec_len - i - len);
                        dec_len -= (i + len);
                        break;
                    }
                }
            }

            // 防止buffer溢出 - 如果积累太多数据就清理一些
            if (dec_len > 8000) {
                memmove(decoded, &decoded[5000], dec_len - 5000);
                dec_len -= 5000;
            }
        }
        usleep(10000);
    }
    
    printf("\n总结:\n");
    printf("  原始接收: %d字节\n", raw_total);
    printf("  有效包数: %d\n", packet_count);
    
    if (packet_count == 0) {
        printf("\n⚠ 未收到有效响应包！\n");
        printf("可能原因:\n");
        printf("  1. BMCU未上线/未注册\n");
        printf("  2. 命令格式不正确\n");
        printf("  3. AMS编号不匹配\n");
    }
}

int main() {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  BMCU运动控制调试工具                 ║\n");
    printf("╚════════════════════════════════════════╝\n\n");
    
    int fd = setup_serial("/dev/ttyUSB0");
    if (fd < 0) return 1;
    
    printf("✓ 串口已打开: 1250000 baud, 8N1\n");
    
    uint8_t ams_num = 0;
    
    // 步骤1: 上线检测阶段0
    printf("\n\n【步骤1】上线检测 - 阶段0 (广播查询)\n");
    printf("════════════════════════════════════════════════════════\n");
    uint8_t online0[29] = {0};
    online0[0] = 0x3D;
    online0[1] = 0xC5;
    online0[2] = 0x1D;
    online0[4] = 0x05;
    online0[5] = 0x00;  // phase 0
    online0[6] = ams_num;
    online0[3] = crc8_calc(online0, 3);
    uint16_t crc = crc16_calc(online0, 27);
    online0[27] = crc & 0xFF;
    online0[28] = (crc >> 8) & 0xFF;
    
    send_and_show(fd, online0, 29, "上线检测阶段0");
    receive_and_analyze(fd, 3);
    
    // 步骤2: 上线检测阶段1
    printf("\n\n【步骤2】上线检测 - 阶段1 (注册)\n");
    printf("════════════════════════════════════════════════════════\n");
    uint8_t online1[29] = {0};
    online1[0] = 0x3D;
    online1[1] = 0xC5;
    online1[2] = 0x1D;
    online1[4] = 0x05;
    online1[5] = 0x01;  // phase 1
    online1[6] = ams_num;
    memset(&online1[7], '0', 20);  // 序列号
    online1[3] = crc8_calc(online1, 3);
    crc = crc16_calc(online1, 27);
    online1[27] = crc & 0xFF;
    online1[28] = (crc >> 8) & 0xFF;
    
    send_and_show(fd, online1, 29, "上线检测阶段1");
    receive_and_analyze(fd, 3);
    
    // 步骤3: 运动控制（料仓0送料）
    printf("\n\n【步骤3】运动控制 - 料仓0送料\n");
    printf("════════════════════════════════════════════════════════\n");
    uint8_t motion[62] = {0};
    motion[0] = 0x3D;
    motion[1] = 0xC0;  // 短包, 序号0
    motion[2] = 0x3C;  // 长度60
    motion[4] = 0x04;  // CMD_MOTION_LONG
    motion[5] = ams_num;
    motion[6] = 0x03;  // status_flag (送料)
    motion[7] = 0x00;  // motion_flag
    motion[8] = 0x00;  // 保留
    motion[9] = 0x00;  // 料仓0
    motion[3] = crc8_calc(motion, 3);
    crc = crc16_calc(motion, 60);
    motion[60] = crc & 0xFF;
    motion[61] = (crc >> 8) & 0xFF;
    
    send_and_show(fd, motion, 62, "运动控制-料仓0送料");
    
    printf("\n⏱ 观察BMCU电机...\n");
    receive_and_analyze(fd, 5);
    
    // 步骤4: 停止
    printf("\n\n【步骤4】停止运动\n");
    printf("════════════════════════════════════════════════════════\n");
    motion[1] = 0xC8;  // 序号1
    motion[6] = 0x01;  // idle
    motion[9] = 0xFF;
    motion[3] = crc8_calc(motion, 3);
    crc = crc16_calc(motion, 60);
    motion[60] = crc & 0xFF;
    motion[61] = (crc >> 8) & 0xFF;
    
    send_and_show(fd, motion, 62, "停止运动");
    receive_and_analyze(fd, 2);
    
    close(fd);
    
    printf("\n\n╔════════════════════════════════════════╗\n");
    printf("║  调试完成                              ║\n");
    printf("╚════════════════════════════════════════╝\n\n");
    
    return 0;
}
