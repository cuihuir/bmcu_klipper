#!/bin/bash
# BMCU运动控制快速测试脚本

PORT=${1:-/dev/ttyUSB0}
AMS_NUM=${2:-0}

echo "╔════════════════════════════════════════╗"
echo "║    BMCU 运动控制快速测试               ║"
echo "╚════════════════════════════════════════╝"
echo ""
echo "串口: $PORT"
echo "AMS编号: $AMS_NUM"
echo ""
echo "⚠ 警告: 此脚本将控制BMCU电机运动!"
echo "        请确保BMCU已正确连接并上电"
echo ""
read -p "按Enter继续，Ctrl+C取消..."

# 创建测试程序
cat > bmcu_motion_test.c << 'ENDOFFILE'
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

// CRC计算函数（简化版，完整代码见bmcu_comm.c）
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
    tty.c_cc[VMIN] = 0; tty.c_cc[VTIME] = 1;
    tcsetattr(fd, TCSANOW, &tty);
    struct serial_struct serinfo;
    if (ioctl(fd, TIOCGSERIAL, &serinfo) == 0) {
        serinfo.custom_divisor = serinfo.baud_base / 1250000;
        serinfo.flags = (serinfo.flags & ~ASYNC_SPD_MASK) | ASYNC_SPD_CUST;
        ioctl(fd, TIOCSSERIAL, &serinfo);
    }
    return fd;
}

void send_motion(int fd, uint8_t ams, uint8_t slot, const char *action) {
    uint8_t pkt[62] = {0};
    uint8_t stat = 0x03, mot = 0x00, s = slot;

    if (strcmp(action, "unload") == 0) s = 0xFF;
    else if (strcmp(action, "idle") == 0) { stat = 0x01; s = 0xFF; }

    pkt[0] = 0x3D; pkt[1] = 0xC0; pkt[2] = 0x3C; pkt[4] = 0x04;
    pkt[5] = ams; pkt[6] = stat; pkt[7] = mot; pkt[9] = s;
    pkt[3] = crc8_calc(pkt, 3);
    uint16_t crc = crc16_calc(pkt, 60);
    pkt[60] = crc & 0xFF; pkt[61] = (crc >> 8) & 0xFF;

    write(fd, pkt, 62);
    printf("✓ 发送运动命令: %s (料仓%d)\n", action, slot);
}

int main(int argc, char *argv[]) {
    if (argc < 4) {
        printf("用法: %s <串口> <AMS编号> <测试动作>\n", argv[0]);
        printf("测试动作: load0, load1, load2, load3, unload, idle\n");
        return 1;
    }

    int fd = setup_serial(argv[1]);
    if (fd < 0) { perror("打开串口失败"); return 1; }

    uint8_t ams = atoi(argv[2]);
    const char *action = argv[3];

    if (strncmp(action, "load", 4) == 0) {
        int slot = action[4] - '0';
        send_motion(fd, ams, slot, "load");
    } else if (strcmp(action, "unload") == 0) {
        send_motion(fd, ams, 0, "unload");
    } else if (strcmp(action, "idle") == 0) {
        send_motion(fd, ams, 0, "idle");
    }

    // 读取响应（3秒）
    printf("等待响应...\n");
    uint8_t buf[1024];
    time_t start = time(NULL);
    int got_response = 0;

    while (time(NULL) - start < 3) {
        int n = read(fd, buf, sizeof(buf));
        if (n > 0) {
            got_response = 1;
            printf("  收到%d字节响应\n", n);
        }
        usleep(10000);
    }

    if (!got_response) printf("  未收到响应（这是正常的）\n");

    close(fd);
    return 0;
}
ENDOFFILE

# 编译测试程序
gcc -o bmcu_motion_test bmcu_motion_test.c -Wall
if [ $? -ne 0 ]; then
    echo "✗ 编译失败"
    exit 1
fi

echo ""
echo "开始测试序列..."
echo ""

# 测试1: 料仓0送料
echo "════════════════════════════════════════"
echo "测试1: 料仓0送料 (3秒)"
echo "════════════════════════════════════════"
./bmcu_motion_test $PORT $AMS_NUM load0
sleep 1

# 测试2: 停止
echo ""
echo "════════════════════════════════════════"
echo "测试2: 停止运动"
echo "════════════════════════════════════════"
./bmcu_motion_test $PORT $AMS_NUM idle
sleep 1

# 测试3: 料仓1送料
echo ""
echo "════════════════════════════════════════"
echo "测试3: 料仓1送料 (3秒)"
echo "════════════════════════════════════════"
./bmcu_motion_test $PORT $AMS_NUM load1
sleep 1

# 测试4: 停止
echo ""
echo "════════════════════════════════════════"
echo "测试4: 停止运动"
echo "════════════════════════════════════════"
./bmcu_motion_test $PORT $AMS_NUM idle
sleep 1

# 清理
rm -f bmcu_motion_test bmcu_motion_test.c

echo ""
echo "╔════════════════════════════════════════╗"
echo "║  测试完成！                            ║"
echo "╚════════════════════════════════════════╝"
echo ""
echo "如果BMCU电机有动作，说明控制成功！"
echo ""
echo "下一步："
echo "  1. 使用 ./bmcu_comm 进入交互式菜单进行更多测试"
echo "  2. 阅读 BMCU_CONTROL_GUIDE.md 了解详细用法"
echo ""
