/*
 * BMCU最终测试 - 简化版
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

uint16_t crc16_calc(const uint8_t *data, size_t len) {
    static uint16_t table[256];
    static int init = 0;
    
    if (!init) {
        uint16_t poly = 0x1021;
        for (int i = 0; i < 256; i++) {
            uint16_t val = i << 8;
            for (int j = 0; j < 8; j++) {
                val = (val & 0x8000) ? ((val << 1) ^ poly) & 0xFFFF : (val << 1) & 0xFFFF;
            }
            table[i] = val;
        }
        init = 1;
    }
    
    uint16_t val = 0x913D;
    for (size_t i = 0; i < len; i++) {
        val = table[((val >> 8) ^ data[i]) & 0xFF] ^ ((val << 8) & 0xFFFF);
    }
    return val & 0xFFFF;
}

int main() {
    // 打开串口
    int fd = open("/dev/ttyUSB0", O_RDWR | O_NOCTTY);
    if (fd < 0) { perror("open"); return 1; }
    
    struct termios tty;
    tcgetattr(fd, &tty);
    cfsetospeed(&tty, B38400);
    cfsetispeed(&tty, B38400);
    tty.c_cflag = CS8 | CREAD | CLOCAL | PARENB;
    tty.c_iflag = INPCK | PARMRK;
    tty.c_oflag = 0;
    tty.c_lflag = 0;
    tty.c_cc[VMIN] = 0;
    tty.c_cc[VTIME] = 1;
    tcsetattr(fd, TCSANOW, &tty);
    
    struct serial_struct serinfo;
    if (ioctl(fd, TIOCGSERIAL, &serinfo) == 0) {
        serinfo.custom_divisor = serinfo.baud_base / 1250000;
        serinfo.flags = (serinfo.flags & ~ASYNC_SPD_MASK) | ASYNC_SPD_CUST;
        ioctl(fd, TIOCSSERIAL, &serinfo);
    }
    
    printf("收集数据3秒...\n");
    
    uint8_t decoded[10000];
    int dec_len = 0;
    uint8_t buf[1024];
    
    time_t start = time(NULL);
    while (time(NULL) - start < 3 && dec_len < 9000) {
        int n = read(fd, buf, sizeof(buf));
        for (int i = 0; i < n && dec_len < 9900; i++) {
            if (buf[i] == 0xFF && i + 2 < n && buf[i+1] == 0x00) {
                decoded[dec_len++] = buf[i+2] & 0x3F;  // 地址字节
                i += 2;
            } else if (buf[i] == 0xFF && i + 1 < n && buf[i+1] == 0xFF) {
                decoded[dec_len++] = 0xFF;
                i++;
            } else {
                decoded[dec_len++] = buf[i];  // 数据字节
            }
        }
    }
    close(fd);
    
    printf("解码%d字节\n", dec_len);
    printf("前80字节: ");
    for (int i = 0; i < 80 && i < dec_len; i++) {
        printf("%02X ", decoded[i]);
        if ((i+1) % 20 == 0) printf("\n           ");
    }
    printf("\n\n查找有效包...\n");
    
    int found = 0;
    for (int i = 0; i < dec_len - 30; i++) {
        if (decoded[i] == 0x3D) {
            for (int len = 29; len <= 63 && i + len <= dec_len; len++) {
                uint16_t crc_r = decoded[i + len - 2] | (decoded[i + len - 1] << 8);
                uint16_t crc_c = crc16_calc(&decoded[i], len - 2);
                if (crc_r == crc_c) {
                    printf("✓ 有效包#%d: 偏移=%d, 长度=%d, CRC=%04X\n", ++found, i, len, crc_r);
                    if (found == 1) {
                        printf("  数据: ");
                        for (int k = 0; k < 30; k++) printf("%02X ", decoded[i+k]);
                        printf("\n");
                    }
                    break;
                }
            }
        }
    }
    
    printf("\n总计找到%d个有效包\n", found);
    return 0;
}
