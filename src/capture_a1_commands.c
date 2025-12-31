/*
 * A1 mini通信抓包工具
 * 捕获A1 mini发送给BMCU的所有命令，特别是心跳包和初始化序列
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
    if (fd < 0) return -1;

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

void analyze_packet(const uint8_t *decoded, int len, double timestamp) {
    if (len < 5) return;

    // 识别包类型
    const char *type = "未知";
    int is_short = (len <= 10);

    if (decoded[0] != 0x3D) return;

    // 短包（可能是命令）
    if (is_short) {
        if (decoded[2] == 0x08 && decoded[4] == 0x20) {
            type = "心跳包";
        } else if (decoded[2] == 0x11) {
            type = "长格式命令";
        } else if (decoded[2] == 0x04 || decoded[2] == 0x05) {
            type = "运动命令";
        } else {
            type = "短命令";
        }

        printf("[%8.3fs] ★ %s (长度=%d): ", timestamp, type, len);
        for (int i = 0; i < len && i < 20; i++) {
            printf("%02X ", decoded[i]);
        }
        printf("\n");
    }
    // 长包（BMCU广播）
    else {
        if (decoded[1] == 0xC5) {
            type = "BMCU状态广播";
        }
        // 只打印简要信息
        if (timestamp - (int)timestamp < 0.1) {  // 每秒只打印一次
            printf("[%8.3fs]   BMCU广播 (长度=%d)\n", timestamp, len);
        }
    }
}

int main(int argc, char *argv[]) {
    const char *port = (argc > 1) ? argv[1] : "/dev/ttyUSB0";

    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  抓取A1 mini命令序列                   ║\n");
    printf("║  关注: 心跳包和初始化命令              ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    printf("当前设置:\n");
    printf("  BMCU: 插在A1 mini上 (LED应该是绿色)\n");
    printf("  监听: %s 并联到RS485总线\n", port);
    printf("  目标: 抓取A1 mini发送的心跳包和初始化命令\n\n");

    int fd = setup_serial(port);
    if (fd < 0) {
        perror("打开串口");
        return 1;
    }

    printf("✓ 串口已打开，开始监听...\n");
    printf("════════════════════════════════════════\n\n");
    printf("提示: ★ 标记的是短包（可能是A1 mini发送的命令）\n\n");

    struct timespec start;
    clock_gettime(CLOCK_MONOTONIC, &start);

    uint8_t raw[4096];
    uint8_t decoded[40000];
    int dec_len = 0;

    int short_packet_count = 0;
    int broadcast_count = 0;

    while (1) {
        int n = read(fd, raw, sizeof(raw));
        if (n > 0) {
            // 解码数据
            for (int i = 0; i < n; i++) {
                if (dec_len < (int)sizeof(decoded) - 1) {
                    decoded[dec_len++] = raw[i] & 0x3F;
                }
            }

            // 查找并解析完整包
            int processed = 0;
            while (processed < dec_len - 5) {
                // 查找包头
                if (decoded[processed] != 0x3D) {
                    processed++;
                    continue;
                }

                // 检查是否是有效包
                int packet_len = decoded[processed + 2];
                if (packet_len < 4 || packet_len > 80) {
                    processed++;
                    continue;
                }

                // 等待完整包
                if (processed + packet_len > dec_len) {
                    break;  // 包还不完整
                }

                // 验证CRC16
                uint16_t crc_recv = decoded[processed + packet_len - 1];
                crc_recv = (crc_recv << 8) | decoded[processed + packet_len - 2];
                uint16_t crc_calc = crc16_calc(&decoded[processed], packet_len - 2);

                if (crc_recv == crc_calc) {
                    // 获取时间戳
                    struct timespec now;
                    clock_gettime(CLOCK_MONOTONIC, &now);
                    double t = (now.tv_sec - start.tv_sec) +
                              (now.tv_nsec - start.tv_nsec) / 1e9;

                    // 分析包
                    analyze_packet(&decoded[processed], packet_len, t);

                    // 统计
                    if (packet_len <= 10) {
                        short_packet_count++;
                    } else {
                        broadcast_count++;
                    }

                    processed += packet_len;
                } else {
                    processed++;
                }
            }

            // 移除已处理的数据
            if (processed > 0) {
                memmove(decoded, &decoded[processed], dec_len - processed);
                dec_len -= processed;
            }

            // 防止缓冲区溢出
            if (dec_len > 30000) {
                memmove(decoded, &decoded[20000], dec_len - 20000);
                dec_len -= 20000;
            }
        }

        usleep(1000);  // 1ms
    }

    close(fd);
    return 0;
}
