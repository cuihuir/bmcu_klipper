/*
 * 保存连续原始数据流到文件
 * 不做任何解析，只保存RAW字节
 */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <stdint.h>
#include <time.h>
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

int main(int argc, char *argv[]) {
    const char *port = (argc > 1) ? argv[1] : "/dev/ttyUSB0";
    int duration = (argc > 2) ? atoi(argv[2]) : 10;

    printf("保存原始数据流到文件...\n");
    printf("串口: %s\n", port);
    printf("时长: %d 秒\n\n", duration);

    int fd = setup_serial(port);
    if (fd < 0) {
        perror("打开串口");
        return 1;
    }

    // 打开输出文件
    FILE *f = fopen("bmcu_raw.bin", "wb");
    if (!f) {
        perror("创建文件");
        return 1;
    }

    printf("✓ 开始录制...\n");
    setbuf(stdout, NULL);

    uint8_t buf[4096];
    time_t start = time(NULL);
    unsigned long total = 0;

    while (time(NULL) - start < duration) {
        int n = read(fd, buf, sizeof(buf));
        if (n > 0) {
            fwrite(buf, 1, n, f);
            total += n;
            printf("\r已保存: %lu 字节", total);
        }
    }

    printf("\n\n✓ 完成! 保存到 bmcu_raw.bin\n");
    printf("总字节数: %lu\n", total);

    fclose(f);
    close(fd);
    return 0;
}
