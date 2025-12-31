/*
 * BMCU初始化测试 - 尝试不同的命令序列
 * 目标: 找到让LED从红色变绿的正确序列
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

void clear_buffer(int fd) {
    tcflush(fd, TCIOFLUSH);
    uint8_t buf[1024];
    while (read(fd, buf, sizeof(buf)) > 0);
}

void send_packet(int fd, const char *name, uint8_t *pkt, int len) {
    printf("→ %s\n", name);
    write(fd, pkt, len);
    usleep(100000);  // 100ms
}

int main() {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  BMCU初始化序列测试                    ║\n");
    printf("║  尝试找到让LED变绿的命令               ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    int fd = setup_serial("/dev/ttyUSB0");
    if (fd < 0) { perror("打开串口"); return 1; }

    printf("✓ 串口已打开\n\n");
    printf("请在每个测试后观察LED颜色:\n");
    printf("  - 如果变绿/蓝/其他颜色，立即告诉我!\n");
    printf("  - 按Enter继续下一个测试\n");
    printf("  - 按Ctrl+C退出\n\n");

    // 测试1: AMS Lite模式初始化
    printf("【测试1】尝试AMS Lite模式 (目标0x1200)\n");
    printf("════════════════════════════════════════\n");
    clear_buffer(fd);

    uint8_t ver_lite[17] = {0x3D, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00,
                            0x00, 0x12, 0x00, 0x00, 0x03, 0x01, 0x00, 0x00};
    ver_lite[6] = crc8_calc(ver_lite, 6);
    uint16_t crc = crc16_calc(ver_lite, 15);
    ver_lite[15] = crc & 0xFF;
    ver_lite[16] = (crc >> 8) & 0xFF;

    send_packet(fd, "版本查询 (AMS Lite 0x1200)", ver_lite, 17);
    printf("\n观察LED颜色，然后按Enter继续...\n");
    getchar();

    // 测试2: AMS模式初始化
    printf("\n【测试2】尝试AMS模式 (目标0x0700)\n");
    printf("════════════════════════════════════════\n");
    clear_buffer(fd);

    uint8_t ver_ams[17] = {0x3D, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00,
                           0x00, 0x07, 0x00, 0x00, 0x03, 0x01, 0x00, 0x00};
    ver_ams[6] = crc8_calc(ver_ams, 6);
    crc = crc16_calc(ver_ams, 15);
    ver_ams[15] = crc & 0xFF;
    ver_ams[16] = (crc >> 8) & 0xFF;

    send_packet(fd, "版本查询 (AMS 0x0700)", ver_ams, 17);
    printf("\n观察LED颜色，然后按Enter继续...\n");
    getchar();

    // 测试3: MC_online命令 (0x021A)
    printf("\n【测试3】尝试MC在线命令 (0x021A)\n");
    printf("════════════════════════════════════════\n");
    clear_buffer(fd);

    uint8_t mc_online[17] = {0x3D, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00,
                             0x00, 0x07, 0x00, 0x00, 0x1A, 0x02, 0x00, 0x00};
    mc_online[6] = crc8_calc(mc_online, 6);
    crc = crc16_calc(mc_online, 15);
    mc_online[15] = crc & 0xFF;
    mc_online[16] = (crc >> 8) & 0xFF;

    send_packet(fd, "MC在线 (0x021A)", mc_online, 17);
    printf("\n观察LED颜色，然后按Enter继续...\n");
    getchar();

    // 测试4: 短包上线检测 + AMS初始化
    printf("\n【测试4】组合: 上线检测 + AMS初始化\n");
    printf("════════════════════════════════════════\n");
    clear_buffer(fd);

    // 上线检测阶段0
    uint8_t online0[29] = {0x3D, 0xC5, 0x1D, 0x00, 0x05, 0x00, 0x00};
    online0[3] = crc8_calc(online0, 3);
    crc = crc16_calc(online0, 27);
    online0[27] = crc & 0xFF;
    online0[28] = (crc >> 8) & 0xFF;
    send_packet(fd, "上线检测-阶段0", online0, 29);

    sleep(1);

    // 上线检测阶段1
    uint8_t online1[29] = {0x3D, 0xC5, 0x1D, 0x00, 0x05, 0x01, 0x00};
    memset(&online1[7], '0', 20);
    online1[3] = crc8_calc(online1, 3);
    crc = crc16_calc(online1, 27);
    online1[27] = crc & 0xFF;
    online1[28] = (crc >> 8) & 0xFF;
    send_packet(fd, "上线检测-阶段1", online1, 29);

    sleep(1);

    // AMS版本查询
    send_packet(fd, "版本查询 (AMS)", ver_ams, 17);

    printf("\n观察LED颜色，然后按Enter继续...\n");
    getchar();

    // 测试5: 发送"空闲"运动命令
    printf("\n【测试5】发送空闲/停止命令\n");
    printf("════════════════════════════════════════\n");
    clear_buffer(fd);

    uint8_t idle[62] = {0};
    idle[0] = 0x3D;
    idle[1] = 0xC0;
    idle[2] = 0x3C;
    idle[4] = 0x04;
    idle[5] = 0x00;  // AMS编号
    idle[6] = 0x01;  // 状态: idle
    idle[7] = 0x00;
    idle[9] = 0xFF;

    idle[3] = crc8_calc(idle, 3);
    crc = crc16_calc(idle, 60);
    idle[60] = crc & 0xFF;
    idle[61] = (crc >> 8) & 0xFF;

    send_packet(fd, "运动控制-空闲", idle, 62);

    printf("\n观察LED颜色，然后按Enter继续...\n");
    getchar();

    // 测试6: 尝试AMS Lite的运动命令 (不同的status_flag)
    printf("\n【测试6】AMS Lite风格的运动命令\n");
    printf("════════════════════════════════════════\n");
    clear_buffer(fd);

    // 先设置为AMS Lite
    send_packet(fd, "设置AMS Lite", ver_lite, 17);
    sleep(1);

    // AMS Lite的送料命令 (statu_flags=0x03, motion=0xBF)
    uint8_t lite_load[62] = {0};
    lite_load[0] = 0x3D;
    lite_load[1] = 0xC0;
    lite_load[2] = 0x3C;
    lite_load[4] = 0x04;
    lite_load[5] = 0x00;
    lite_load[6] = 0x03;   // statu_flags
    lite_load[7] = 0xBF;   // motion_flag (AMS Lite送料)
    lite_load[9] = 0x00;   // 料仓0

    lite_load[3] = crc8_calc(lite_load, 3);
    crc = crc16_calc(lite_load, 60);
    lite_load[60] = crc & 0xFF;
    lite_load[61] = (crc >> 8) & 0xFF;

    send_packet(fd, "AMS Lite送料 (0x03, 0xBF)", lite_load, 62);

    printf("\n观察LED和电机，然后按Enter继续...\n");
    getchar();

    close(fd);

    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  测试完成                              ║\n");
    printf("╚════════════════════════════════════════╝\n\n");

    printf("请告诉我:\n");
    printf("  1. 哪个测试让LED变色了?\n");
    printf("  2. LED变成什么颜色?\n");
    printf("  3. 电机有没有动作?\n\n");

    return 0;
}
