/*
 * BMCU运动控制 - 修复版本
 * 关键修复: 发送长格式命令来设置设备类型(AMS 0x0700)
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
    if (fd < 0) { perror("打开串口"); return -1; }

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

void send_version_query_long(int fd, uint8_t ams_num) {
    /*
     * 发送长格式版本查询 - 这会设置BMCU的设备类型为AMS (0x0700)
     * 格式: 3D 00 长度L 长度H 包序L 包序H CRC8 目标L 目标H 源L 源H 命令L 命令H 数据... CRC16L CRC16H
     */
    uint8_t packet[17];
    memset(packet, 0, sizeof(packet));

    packet[0] = 0x3D;  // 帧头
    packet[1] = 0x00;  // 长包标志
    packet[2] = 0x11;  // 长度低字节 (17字节)
    packet[3] = 0x00;  // 长度高字节
    packet[4] = 0x00;  // 包序号低
    packet[5] = 0x00;  // 包序号高
    packet[6] = 0x00;  // CRC8 (待计算)
    packet[7] = 0x00;  // 目标地址低
    packet[8] = 0x07;  // 目标地址高 (0x0700 = AMS) ← 关键!这会设置device type
    packet[9] = 0x00;  // 源地址低
    packet[10] = 0x00; // 源地址高
    packet[11] = 0x03; // 命令类型低 (0x0103 = VERSION)
    packet[12] = 0x01; // 命令类型高
    packet[13] = ams_num; // AMS编号

    packet[6] = crc8_calc(packet, 6);
    uint16_t crc16 = crc16_calc(packet, 15);
    packet[15] = crc16 & 0xFF;
    packet[16] = (crc16 >> 8) & 0xFF;

    write(fd, packet, sizeof(packet));
    printf("→ 发送长格式版本查询 (设置设备类型为AMS 0x0700)\n");
    printf("  数据: ");
    for (size_t i = 0; i < sizeof(packet); i++) printf("%02X ", packet[i]);
    printf("\n");
}

void send_motion_control(int fd, uint8_t ams_num, uint8_t slot, const char *action) {
    uint8_t packet[62] = {0};
    uint8_t status_flag, motion_flag;
    uint8_t actual_slot = slot;

    if (strcmp(action, "load") == 0) {
        status_flag = 0x03;
        motion_flag = 0x00;
    } else if (strcmp(action, "unload") == 0) {
        status_flag = 0x03;
        motion_flag = 0x00;
        actual_slot = 0xFF;
    } else {  // idle
        status_flag = 0x01;
        motion_flag = 0x00;
        actual_slot = 0xFF;
    }

    packet[0] = 0x3D;
    packet[1] = 0xC0;  // 短包, 序号0
    packet[2] = 0x3C;  // 长度60
    packet[4] = 0x04;  // CMD_MOTION_LONG
    packet[5] = ams_num;
    packet[6] = status_flag;
    packet[7] = motion_flag;
    packet[8] = 0x00;
    packet[9] = actual_slot;

    packet[3] = crc8_calc(packet, 3);
    uint16_t crc = crc16_calc(packet, 60);
    packet[60] = crc & 0xFF;
    packet[61] = (crc >> 8) & 0xFF;

    write(fd, packet, sizeof(packet));
    printf("→ 发送运动控制: %s (料仓%d)\n", action, slot);
}

int main() {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  BMCU运动控制 - 修复版本              ║\n");
    printf("║  修复: 正确设置设备类型               ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    int fd = setup_serial("/dev/ttyUSB0");
    if (fd < 0) return 1;

    printf("✓ 串口已打开: 1250000 baud, 8N1\n\n");

    uint8_t ams_num = 0;

    // 关键步骤: 发送长格式命令来设置设备类型
    printf("【步骤1】设置设备类型 (AMS 0x0700)\n");
    printf("════════════════════════════════════════\n");
    send_version_query_long(fd, ams_num);
    sleep(1);

    // 测试运动控制
    printf("\n【步骤2】运动控制 - 料仓0送料\n");
    printf("════════════════════════════════════════\n");
    send_motion_control(fd, ams_num, 0, "load");
    printf("\n⏱ 正在送料，请观察BMCU电机动作...请等待5秒\n");
    sleep(5);

    // 停止
    printf("\n【步骤3】停止运动\n");
    printf("════════════════════════════════════════\n");
    send_motion_control(fd, ams_num, 0, "idle");
    printf("\n⏹ 停止命令已发送\n");
    sleep(1);

    close(fd);

    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  测试完成                              ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    printf("如果电机仍然不动，可能的原因:\n");
    printf("  1. BMCU需要检测到料丝才会运行\n");
    printf("  2. BMCU电源未连接\n");
    printf("  3. 硬件连接问题 (TX/RX/GND)\n");
    printf("  4. 需要先发送上线检测命令\n\n");

    return 0;
}
