/*
 * 发送AMS Lite设备类型初始化
 * 根据BMCU370源码要求构造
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

void send_ams_lite_init(int fd) {
    // 构造AMS Lite设备类型设置包
    // 参考BMCU370: 长格式，目标地址0x1200，命令0x03（版本查询）
    uint8_t packet[17] = {
        0x3D,        // [0] 包头
        0x00,        // [1] 主机命令标识
        0x11,        // [2] 长度（17字节）
        0x00,        // [3] CRC8（稍后计算）
        0x00,        // [4] 源地址高字节
        0x00,        // [5] 源地址低字节
        0x12,        // [6] 目标地址高字节 ← AMS Lite!
        0x00,        // [7] 目标地址低字节
        0x03,        // [8] 命令：版本查询
        0x01,        // [9] 参数
        0x00,        // [10-14] 其他参数
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,        // [15] CRC16低字节（稍后计算）
        0x00         // [16] CRC16高字节
    };

    // 计算CRC8
    packet[3] = crc8_calc(packet, 3);

    // 计算CRC16
    uint16_t crc = crc16_calc(packet, 15);
    packet[15] = crc & 0xFF;
    packet[16] = (crc >> 8) & 0xFF;

    printf("  发送AMS Lite设备类型初始化包:\n");
    printf("  ");
    for (int i = 0; i < sizeof(packet); i++) {
        printf("%02X ", packet[i]);
    }
    printf("\n");
    printf("  目标地址: 0x1200 (AMS Lite)\n");

    write(fd, packet, sizeof(packet));
}

void send_heartbeat(int fd) {
    // 主机心跳包：第2字节应该是0x00（主机命令）
    uint8_t hb[8] = {0x3D, 0x00, 0x08, 0x00, 0x20, 0x00, 0x00, 0x00};
    hb[3] = crc8_calc(hb, 3);
    uint16_t crc = crc16_calc(hb, 6);
    hb[5] = crc & 0xFF;
    hb[6] = (crc >> 8) & 0xFF;
    write(fd, hb, sizeof(hb));
}

int main() {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  AMS Lite设备类型初始化                ║\n");
    printf("║  设置BMCU为AMS Lite模式(0x1200)       ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    int fd = setup_serial("/dev/ttyUSB0");
    if (fd < 0) {
        perror("打开串口");
        return 1;
    }

    printf("✓ 串口已打开\n\n");

    printf("[阶段1] 发送AMS Lite设备类型初始化\n");
    send_ams_lite_init(fd);
    sleep(1);

    printf("\n[阶段2] 发送心跳包（60秒）\n");
    printf("🔴 观察LED颜色! 🔴\n\n");

    for (int i = 0; i < 60; i++) {
        printf("[%2d秒] 发送心跳... ", i);
        fflush(stdout);

        send_heartbeat(fd);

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
    printf("  ✓ 成功！BMCU识别为AMS Lite!\n");
    printf("  ✓ 可以继续发送运动命令\n\n");

    close(fd);
    return 0;
}
