/*
 * 测试发送A1 mini捕获的命令
 * 尝试复制A1 mini的初始化序列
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

int main() {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  测试A1 mini捕获的命令                 ║\n");
    printf("║  尝试让BMCU LED变绿                    ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    int fd = setup_serial("/dev/ttyUSB0");
    if (fd < 0) {
        perror("打开串口");
        return 1;
    }

    printf("✓ 串口已打开\n");
    printf("✓ 确保BMCU已连接\n\n");

    // 从抓包中提取的命令（解码后的值）
    // 这是A1 mini最常发送的命令
    uint8_t cmd1_decoded[] = {0x3D, 0x05, 0x01, 0x02, 0x28, 0x3C, 0x00, 0x1C, 0x01};
    uint8_t cmd2_decoded[] = {0x3D, 0x05, 0x01, 0x02, 0x28, 0x31, 0x00, 0x1C, 0x01};

    printf("发现的A1 mini命令:\n");
    printf("命令1: ");
    for (int i = 0; i < sizeof(cmd1_decoded); i++) {
        printf("%02X ", cmd1_decoded[i]);
    }
    printf("\n");

    printf("命令2: ");
    for (int i = 0; i < sizeof(cmd2_decoded); i++) {
        printf("%02X ", cmd2_decoded[i]);
    }
    printf("\n\n");

    // 尝试发送这些命令
    printf("开始测试...\n");
    printf("════════════════════════════════════════\n\n");

    for (int cycle = 0; cycle < 30; cycle++) {
        printf("[%2d秒] 发送命令1... ", cycle);
        fflush(stdout);

        write(fd, cmd1_decoded, sizeof(cmd1_decoded));

        printf("发送命令2... ");
        fflush(stdout);

        write(fd, cmd2_decoded, sizeof(cmd2_decoded));

        printf("完成\n");

        // 检查LED
        if (cycle % 5 == 4) {
            printf("\n      → 请观察BMCU的LED颜色 ←\n");
            printf("      绿色/白色 = 成功! ✓\n");
            printf("      红色 = 继续等待...\n\n");
        }

        sleep(1);
    }

    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  测试完成                              ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    printf("结果:\n");
    printf("  如果LED变绿 → 我们找到正确的命令格式了!\n");
    printf("  如果LED还是红 → 需要进一步分析\n\n");

    close(fd);
    return 0;
}
