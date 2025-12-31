/*
 * BMCU最终解决方案 - 持续心跳
 * 关键: 必须每秒发送心跳包，否则BMCU认为离线(LED红色)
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
void sigint_handler(int sig) { keep_running = 0; }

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
    printf("║  BMCU最终解决方案                      ║\n");
    printf("║  持续心跳 - 让LED变绿！                ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    signal(SIGINT, sigint_handler);

    int fd = setup_serial("/dev/ttyUSB0");
    if (fd < 0) { perror("打开串口"); return 1; }

    printf("✓ 串口已打开\n\n");

    // 准备心跳包
    uint8_t heartbeat[8] = {0x3D, 0xC0, 0x08, 0x00, 0x20, 0x00, 0x00, 0x00};
    heartbeat[3] = crc8_calc(heartbeat, 3);
    uint16_t crc = crc16_calc(heartbeat, 6);
    heartbeat[5] = crc & 0xFF;
    heartbeat[6] = (crc >> 8) & 0xFF;

    // 准备运动控制命令
    uint8_t motion[62] = {0};
    motion[0] = 0x3D;
    motion[1] = 0xC0;
    motion[2] = 0x3C;
    motion[4] = 0x04;
    motion[5] = 0x00;  // AMS编号
    motion[6] = 0x03;  // 状态: 送料
    motion[7] = 0x00;
    motion[9] = 0x00;  // 料仓0
    motion[3] = crc8_calc(motion, 3);
    crc = crc16_calc(motion, 60);
    motion[60] = crc & 0xFF;
    motion[61] = (crc >> 8) & 0xFF;

    printf("关键发现:\n");
    printf("  BMCU需要每秒收到心跳包，否则认为离线(红LED)\n");
    printf("  现在开始持续发送心跳包...\n\n");

    printf("观察LED颜色:\n");
    printf("  - 应该从红色变为白色/绿色\n");
    printf("  - 然后发送送料命令测试电机\n");
    printf("  - 按Ctrl+C停止\n\n");

    int cycle = 0;
    int send_motion_at = 10;  // 第10秒发送运动命令

    while (keep_running) {
        cycle++;

        // 每秒发送心跳包 (关键!)
        write(fd, heartbeat, sizeof(heartbeat));
        printf("\r[%3ds] 发送心跳包... ", cycle);
        fflush(stdout);

        // 第10秒发送运动控制命令
        if (cycle == send_motion_at) {
            printf("\n\n>>> 现在发送送料命令 (料仓0) <<<\n");
            printf(">>> 观察电机是否转动! <<<\n\n");
            write(fd, motion, sizeof(motion));
        }

        // 第15秒停止运动
        if (cycle == send_motion_at + 5) {
            printf("\n\n>>> 发送停止命令 <<<\n\n");
            motion[6] = 0x01;  // idle
            motion[9] = 0xFF;
            motion[3] = crc8_calc(motion, 3);
            crc = crc16_calc(motion, 60);
            motion[60] = crc & 0xFF;
            motion[61] = (crc >> 8) & 0xFF;
            write(fd, motion, sizeof(motion));
        }

        sleep(1);  // 每秒一次
    }

    close(fd);

    printf("\n\n╔════════════════════════════════════════╗\n");
    printf("║  停止                                  ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    printf("请告诉我:\n");
    printf("  1. LED有没有变绿/白色？\n");
    printf("  2. 电机有没有转动？\n");
    printf("  3. 什么时候变色的？(几秒后)\n\n");

    return 0;
}
