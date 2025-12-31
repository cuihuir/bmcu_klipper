/*
 * 发送A1 mini的真实命令（从抓包中提取）
 * 完整复制A1 mini发送的原始字节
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
    printf("║  发送A1 mini真实命令                  ║\n");
    printf("║  从A1 mini抓包提取的实际字节          ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    int fd = setup_serial("/dev/ttyUSB0");
    if (fd < 0) {
        perror("打开串口");
        return 1;
    }

    // A1 mini最常发送的命令（从抓包提取，出现26次）
    uint8_t cmd_main[] = {
        0x3D, 0x05, 0x01, 0x02, 0x68, 0xFC, 0x00, 0x1C, 0x01,
        0x24, 0x08, 0xE0, 0x03, 0x69, 0x13, 0x0C, 0x20, 0xC0, 0x00, 0x00
    };

    // 第二常见的命令（出现4次）
    uint8_t cmd_alt[] = {
        0x3D, 0x05, 0x01, 0x02, 0x68, 0xF1, 0x00, 0x1C, 0x01,
        0x24, 0x08, 0xE0, 0x03, 0x69, 0x13, 0x0C, 0x30, 0xC0, 0x00, 0x00
    };

    printf("命令1 (最常见):\n");
    printf("RAW: ");
    for (int i = 0; i < sizeof(cmd_main); i++) {
        printf("%02X ", cmd_main[i]);
    }
    printf("\n");

    printf("DEC: ");
    for (int i = 0; i < sizeof(cmd_main); i++) {
        printf("%02X ", cmd_main[i] & 0x3F);
    }
    printf("\n\n");

    printf("命令2 (第二常见):\n");
    printf("RAW: ");
    for (int i = 0; i < sizeof(cmd_alt); i++) {
        printf("%02X ", cmd_alt[i]);
    }
    printf("\n\n");

    printf("✓ 串口已打开 (8N1, 1250000 baud)\n");
    printf("✓ 开始发送真实A1命令...\n");
    printf("════════════════════════════════════════\n\n");

    printf("🔴 请观察BMCU的LED! 🔴\n");
    printf("   如果变绿/白 = 成功!\n");
    printf("   如果还是红 = 需要其他方法\n\n");

    for (int cycle = 0; cycle < 60; cycle++) {
        printf("[%2d秒] 发送命令... ", cycle);
        fflush(stdout);

        // 交替发送两个命令
        if (cycle % 2 == 0) {
            write(fd, cmd_main, sizeof(cmd_main));
        } else {
            write(fd, cmd_alt, sizeof(cmd_alt));
        }

        printf("完成");

        if (cycle % 5 == 0) {
            printf("  ← 检查LED!");
        }
        printf("\n");

        sleep(1);
    }

    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  测试完成                              ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    printf("结果:\n");
    printf("  ✓ LED变绿 → 成功复制A1 mini通信!\n");
    printf("  ✗ LED还红 → 9位UART硬件限制，需要特殊硬件\n\n");

    close(fd);
    return 0;
}
