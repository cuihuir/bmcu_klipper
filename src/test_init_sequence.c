/*
 * 发送A1 mini的完整初始化序列
 * 按抓包中的时间顺序发送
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

void print_packet(const char *label, const uint8_t *data, int len) {
    printf("%s: ", label);
    for (int i = 0; i < len; i++) {
        printf("%02X ", data[i]);
    }
    printf("\n");
}

int main() {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  A1 mini完整初始化序列                ║\n");
    printf("║  按抓包时间顺序发送                    ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    int fd = setup_serial("/dev/ttyUSB0");
    if (fd < 0) {
        perror("打开串口");
        return 1;
    }

    // 初始化序列（从抓包开始处提取）
    uint8_t init1[] = {0x3D, 0x05, 0x00, 0x00, 0x13, 0x00, 0x8E, 0x00, 0x12, 0x00, 0x03, 0x1A};
    uint8_t init2[] = {0x3D, 0x00, 0x00, 0x00, 0x15, 0x00, 0xF4, 0x00, 0x03, 0x00, 0x12, 0x1A};  // 特殊！
    uint8_t init3[] = {0x3D, 0x05, 0x00, 0x00, 0x13, 0x00, 0x8E, 0x00, 0x12, 0x00, 0x03, 0x1A};
    uint8_t init4[] = {0x3D, 0x05, 0x00, 0x00, 0x13, 0x00, 0x8E, 0x00, 0x0F, 0x00, 0x03, 0x1A};

    // 运行时命令（后期出现的）
    uint8_t runtime1[] = {0x3D, 0x05, 0x01, 0x02, 0x68, 0xFC, 0x00, 0x1C, 0x01, 0x24, 0x08, 0xE0, 0x03, 0x69, 0x13, 0x0C, 0x20, 0xC0, 0x00, 0x00};
    uint8_t runtime2[] = {0x3D, 0x05, 0x01, 0x02, 0x68, 0xF1, 0x00, 0x1C, 0x01, 0x24, 0x08, 0xE0, 0x03, 0x69, 0x13, 0x0C, 0x30, 0xC0, 0x00, 0x00};

    printf("初始化序列:\n");
    print_packet("  初始化1", init1, sizeof(init1));
    print_packet("  初始化2", init2, sizeof(init2));
    printf("           ↑ 特殊命令(3D 00)!\n");
    print_packet("  初始化3", init3, sizeof(init3));
    print_packet("  初始化4", init4, sizeof(init4));
    printf("\n运行时命令:\n");
    print_packet("  运行时1", runtime1, sizeof(runtime1));
    print_packet("  运行时2", runtime2, sizeof(runtime2));

    printf("\n✓ 串口已打开\n");
    printf("════════════════════════════════════════\n\n");

    printf("🔴 观察LED! 如果按流程发送会变绿! 🔴\n\n");

    // 阶段1：初始化（只发一次）
    printf("[阶段1] 发送初始化序列...\n");

    printf("  → 发送初始化命令1\n");
    write(fd, init1, sizeof(init1));
    usleep(100000);  // 100ms

    printf("  → 发送初始化命令2 (特殊握手)\n");
    write(fd, init2, sizeof(init2));
    usleep(100000);

    printf("  → 发送初始化命令3\n");
    write(fd, init3, sizeof(init3));
    usleep(100000);

    printf("  → 发送初始化命令4\n");
    write(fd, init4, sizeof(init4));
    sleep(1);

    printf("\n[阶段2] 进入运行模式（每秒心跳）...\n\n");

    // 阶段2：运行时心跳
    for (int i = 0; i < 60; i++) {
        printf("[%2d秒] 发送运行时命令... ", i);
        fflush(stdout);

        if (i % 2 == 0) {
            write(fd, runtime1, sizeof(runtime1));
        } else {
            write(fd, runtime2, sizeof(runtime2));
        }

        printf("完成");
        if (i % 5 == 0) {
            printf("  ← 检查LED!");
        }
        printf("\n");

        sleep(1);
    }

    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  测试完成                              ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    printf("如果LED变绿:\n");
    printf("  ✓ 成功！找到了正确的初始化流程！\n");
    printf("  ✓ 特别是那个 3D 00 命令很关键\n\n");

    printf("如果LED还是红:\n");
    printf("  可能需要尝试其他初始化序列组合\n");
    printf("  或者确实需要9位UART硬件支持\n\n");

    close(fd);
    return 0;
}
