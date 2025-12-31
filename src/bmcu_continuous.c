/*
 * BMCU持续通信测试 - 模拟真实打印机行为
 * 持续发送命令，看LED是否会变绿
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <stdint.h>
#include <signal.h>
#include <linux/serial.h>

volatile int keep_running = 1;

void sigint_handler(int sig) {
    keep_running = 0;
}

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
    printf("║  BMCU持续通信 - 模拟打印机             ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    signal(SIGINT, sigint_handler);

    int fd = setup_serial("/dev/ttyUSB0");
    if (fd < 0) { perror("打开串口"); return 1; }

    printf("✓ 串口已打开\n\n");

    // 准备命令包
    uint8_t heartbeat[8] = {0x3D, 0xC0, 0x08, 0x00, 0x20, 0x00, 0x00, 0x00};
    heartbeat[3] = crc8_calc(heartbeat, 3);
    uint16_t crc = crc16_calc(heartbeat, 6);
    heartbeat[5] = crc & 0xFF;
    heartbeat[6] = (crc >> 8) & 0xFF;

    uint8_t version[17] = {0x3D, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00,
                           0x00, 0x07, 0x00, 0x00, 0x03, 0x01, 0x00, 0x00};
    version[6] = crc8_calc(version, 6);
    crc = crc16_calc(version, 15);
    version[15] = crc & 0xFF;
    version[16] = (crc >> 8) & 0xFF;

    uint8_t motion_query[62] = {0};
    motion_query[0] = 0x3D;
    motion_query[1] = 0xC0;
    motion_query[2] = 0x3C;
    motion_query[4] = 0x04;
    motion_query[5] = 0x00;
    motion_query[6] = 0x01;  // idle状态
    motion_query[9] = 0xFF;
    motion_query[3] = crc8_calc(motion_query, 3);
    crc = crc16_calc(motion_query, 60);
    motion_query[60] = crc & 0xFF;
    motion_query[61] = (crc >> 8) & 0xFF;

    printf("模拟打印机持续通信...\n");
    printf("观察BMCU的LED颜色:\n");
    printf("  - 如果变绿/蓝，说明初始化成功!\n");
    printf("  - 如果一直红色，说明还缺少某些步骤\n");
    printf("  - 按Ctrl+C停止\n\n");

    int cycle = 0;
    while (keep_running) {
        cycle++;
        printf("\r[循环 %d] ", cycle);
        fflush(stdout);

        // 每5秒一个周期，模拟打印机的查询节奏
        write(fd, heartbeat, sizeof(heartbeat));
        printf("心跳 ");
        fflush(stdout);
        sleep(1);

        if (cycle % 3 == 1) {
            write(fd, version, sizeof(version));
            printf("版本查询 ");
            fflush(stdout);
        }

        sleep(1);

        write(fd, motion_query, sizeof(motion_query));
        printf("状态查询 ");
        fflush(stdout);

        sleep(3);
    }

    close(fd);

    printf("\n\n╔════════════════════════════════════════╗\n");
    printf("║  停止                                  ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    printf("LED最终是什么颜色？\n");
    printf("  - 如果是绿色/蓝色: 成功! 记下这个序列\n");
    printf("  - 如果还是红色: 需要其他初始化步骤\n\n");

    return 0;
}
