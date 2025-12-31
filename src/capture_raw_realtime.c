/*
 * 实时原始数据抓包 - 简单直接
 * 显示所有收到的数据，不做复杂解析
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

int main(int argc, char *argv[]) {
    const char *port = (argc > 1) ? argv[1] : "/dev/ttyUSB0";

    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  实时原始数据监听                      ║\n");
    printf("║  显示所有收到的字节                    ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    int fd = setup_serial(port);
    if (fd < 0) {
        perror("打开串口");
        return 1;
    }

    printf("✓ 串口已打开: %s\n", port);
    printf("✓ 开始监听...\n\n");
    printf("格式: [时间] 原始字节 | 解码字节\n");
    printf("════════════════════════════════════════\n\n");

    // 禁用stdout缓冲，确保实时输出
    setbuf(stdout, NULL);

    struct timespec start;
    clock_gettime(CLOCK_MONOTONIC, &start);

    uint8_t raw[1024];
    unsigned long long total_bytes = 0;
    int chunk_count = 0;

    while (1) {
        int n = read(fd, raw, sizeof(raw));
        if (n > 0) {
            chunk_count++;
            total_bytes += n;

            // 获取时间戳
            struct timespec now;
            clock_gettime(CLOCK_MONOTONIC, &now);
            double t = (now.tv_sec - start.tv_sec) +
                      (now.tv_nsec - start.tv_nsec) / 1e9;

            // 打印原始数据
            printf("[%7.2fs] RAW(%4d字节): ", t, n);
            for (int i = 0; i < n && i < 32; i++) {
                printf("%02X ", raw[i]);
            }
            if (n > 32) printf("... (+%d)", n - 32);
            printf("\n");

            // 打印解码数据
            printf("           DEC(%4d字节): ", n);
            for (int i = 0; i < n && i < 32; i++) {
                uint8_t decoded = raw[i] & 0x3F;
                printf("%02X ", decoded);
            }
            if (n > 32) printf("... (+%d)", n - 32);
            printf("\n");

            // 查找包头标记
            int found_header = 0;
            for (int i = 0; i < n; i++) {
                if ((raw[i] & 0x3F) == 0x3D) {
                    found_header++;
                }
            }
            if (found_header > 0) {
                printf("           → 包含 %d 个包头(0x3D)\n", found_header);
            }

            // 统计信息
            if (chunk_count % 20 == 0) {
                printf("\n[统计] 已接收: %llu 字节, %d 批次\n\n", total_bytes, chunk_count);
            }

            printf("\n");
        }

        usleep(1000);  // 1ms
    }

    close(fd);
    return 0;
}
