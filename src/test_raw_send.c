/*
 * 测试发送原始RAW数据（不解码）
 * 完全复制A1 mini发送的原始字节
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <stdint.h>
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

int main() {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  测试发送原始RAW数据                  ║\n");
    printf("║  完全复制A1 mini的字节                ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    int fd = setup_serial("/dev/ttyUSB0");
    if (fd < 0) {
        perror("打开串口");
        return 1;
    }

    // A1 mini发送的原始RAW字节（从抓包中提取）
    // 这是最常见的两个命令
    uint8_t cmd1_raw[] = {0x3D, 0x05, 0x01, 0x02, 0x68, 0xFC, 0x00, 0x1C, 0x01};
    uint8_t cmd2_raw[] = {0x3D, 0x05, 0x01, 0x02, 0x68, 0xF1, 0x00, 0x1C, 0x01};

    printf("A1 mini原始命令（RAW）:\n");
    printf("命令1: ");
    for (int i = 0; i < sizeof(cmd1_raw); i++) {
        printf("%02X ", cmd1_raw[i]);
    }
    printf(" → 解码: ");
    for (int i = 0; i < sizeof(cmd1_raw); i++) {
        printf("%02X ", cmd1_raw[i] & 0x3F);
    }
    printf("\n");

    printf("命令2: ");
    for (int i = 0; i < sizeof(cmd2_raw); i++) {
        printf("%02X ", cmd2_raw[i]);
    }
    printf(" → 解码: ");
    for (int i = 0; i < sizeof(cmd2_raw); i++) {
        printf("%02X ", cmd2_raw[i] & 0x3F);
    }
    printf("\n\n");

    printf("✓ 串口已打开\n");
    printf("✓ 开始发送原始RAW数据...\n");
    printf("════════════════════════════════════════\n\n");

    for (int cycle = 0; cycle < 30; cycle++) {
        printf("[%2d秒] 发送RAW命令... ", cycle);
        fflush(stdout);

        // 交替发送两个命令
        if (cycle % 2 == 0) {
            write(fd, cmd1_raw, sizeof(cmd1_raw));
        } else {
            write(fd, cmd2_raw, sizeof(cmd2_raw));
        }

        printf("完成\n");

        if (cycle % 5 == 4) {
            printf("\n      → 观察LED颜色! ←\n");
            printf("      绿色 = 成功!\n");
            printf("      红色 = 继续...\n\n");
        }

        sleep(1);
    }

    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  测试完成                              ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    printf("如果LED还是红色，说明:\n");
    printf("  1. 包可能不完整（需要更多字节）\n");
    printf("  2. 需要8E1模式（带奇偶校验）\n");
    printf("  3. 需要特殊的初始化序列\n\n");

    close(fd);
    return 0;
}
