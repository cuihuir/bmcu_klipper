/*
 * 测试8E1模式（8位+偶校验）
 * BMCU硬件配置是USART_WordLength_9b + USART_Parity_Even
 * 在Linux上对应8E1模式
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

int setup_serial_8e1(const char *dev) {
    int fd = open(dev, O_RDWR | O_NOCTTY);
    if (fd < 0) return -1;

    struct termios tty;
    memset(&tty, 0, sizeof(tty));

    // 8E1: 8位数据 + 偶校验 + 1停止位
    tty.c_cflag = B38400 | CS8 | PARENB | CREAD | CLOCAL;  // PARENB = 偶校验
    tty.c_iflag = 0;  // 不忽略校验错误
    tty.c_oflag = 0;
    tty.c_lflag = 0;
    tty.c_cc[VMIN] = 0;
    tty.c_cc[VTIME] = 1;
    tcsetattr(fd, TCSANOW, &tty);

    // 设置1250000波特率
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
    printf("║  测试8E1模式（8位+偶校验）            ║\n");
    printf("║  匹配BMCU硬件配置                     ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    int fd = setup_serial_8e1("/dev/ttyUSB0");
    if (fd < 0) {
        perror("打开串口");
        return 1;
    }

    printf("✓ 串口已打开（8E1模式）\n");
    printf("✓ 8位数据 + 偶校验 + 1停止位\n\n");

    // 使用解码后的数据（因为8E1会自动添加校验位）
    uint8_t cmd1[] = {0x3D, 0x05, 0x01, 0x02, 0x28, 0x3C, 0x00, 0x1C, 0x01};
    uint8_t cmd2[] = {0x3D, 0x05, 0x01, 0x02, 0x28, 0x31, 0x00, 0x1C, 0x01};

    printf("发送数据（硬件会自动添加偶校验位）:\n");
    printf("命令1: ");
    for (int i = 0; i < sizeof(cmd1); i++) {
        printf("%02X ", cmd1[i]);
    }
    printf("\n");

    printf("命令2: ");
    for (int i = 0; i < sizeof(cmd2); i++) {
        printf("%02X ", cmd2[i]);
    }
    printf("\n\n");

    printf("开始测试...\n");
    printf("════════════════════════════════════════\n\n");

    for (int cycle = 0; cycle < 30; cycle++) {
        printf("[%2d秒] 发送（8E1）... ", cycle);
        fflush(stdout);

        if (cycle % 2 == 0) {
            write(fd, cmd1, sizeof(cmd1));
        } else {
            write(fd, cmd2, sizeof(cmd2));
        }

        printf("完成\n");

        if (cycle % 5 == 4) {
            printf("\n      → 观察LED! ←\n\n");
        }

        sleep(1);
    }

    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  测试完成                              ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    close(fd);
    return 0;
}
