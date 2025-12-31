/*
 * BMCU Communication Library
 *
 * 成功的BMCU 9位通信方案:
 * - 串口配置: 1250000 baud, 8N1 (不使用奇偶校验)
 * - 数据解码: 所有接收字节 & 0x3F
 * - 必须先发送命令才能收到有效响应
 *
 * 编译: gcc -o bmcu_comm bmcu_comm.c
 * 运行: ./bmcu_comm /dev/ttyUSB0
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

// ==================== CRC计算 ====================

uint8_t crc8_calc(const uint8_t *data, size_t len) {
    static uint8_t table[256];
    static int initialized = 0;

    if (!initialized) {
        uint8_t poly = 0x39;
        for (int i = 0; i < 256; i++) {
            uint8_t crc = i;
            for (int j = 0; j < 8; j++) {
                crc = (crc & 0x80) ? ((crc << 1) ^ poly) & 0xFF : (crc << 1) & 0xFF;
            }
            table[i] = crc;
        }
        initialized = 1;
    }

    uint8_t crc = 0x66;  // 初始值
    for (size_t i = 0; i < len; i++) {
        crc = table[crc ^ data[i]];
    }
    return crc;
}

uint16_t crc16_calc(const uint8_t *data, size_t len) {
    static uint16_t table[256];
    static int initialized = 0;

    if (!initialized) {
        uint16_t poly = 0x1021;
        for (int i = 0; i < 256; i++) {
            uint16_t val = i << 8;
            for (int j = 0; j < 8; j++) {
                val = (val & 0x8000) ? ((val << 1) ^ poly) & 0xFFFF : (val << 1) & 0xFFFF;
            }
            table[i] = val;
        }
        initialized = 1;
    }

    uint16_t val = 0x913D;  // 初始值
    for (size_t i = 0; i < len; i++) {
        val = table[((val >> 8) ^ data[i]) & 0xFF] ^ ((val << 8) & 0xFFFF);
    }
    return val & 0xFFFF;
}

// ==================== 串口配置 ====================

int setup_bmcu_serial(const char *device) {
    int fd = open(device, O_RDWR | O_NOCTTY);
    if (fd < 0) {
        perror("无法打开串口");
        return -1;
    }

    // 配置8N1模式
    struct termios tty;
    memset(&tty, 0, sizeof(tty));

    tty.c_cflag = B38400 | CS8 | CREAD | CLOCAL;
    tty.c_iflag = 0;
    tty.c_oflag = 0;
    tty.c_lflag = 0;
    tty.c_cc[VMIN] = 0;
    tty.c_cc[VTIME] = 1;  // 0.1秒超时

    if (tcsetattr(fd, TCSANOW, &tty) != 0) {
        perror("tcsetattr");
        close(fd);
        return -1;
    }

    // 设置自定义波特率 1250000
    struct serial_struct serinfo;
    if (ioctl(fd, TIOCGSERIAL, &serinfo) == 0) {
        serinfo.custom_divisor = serinfo.baud_base / 1250000;
        serinfo.flags = (serinfo.flags & ~ASYNC_SPD_MASK) | ASYNC_SPD_CUST;

        if (ioctl(fd, TIOCSSERIAL, &serinfo) == 0) {
            printf("✓ 串口配置成功: %s @ 1250000 baud, 8N1\n", device);
        } else {
            printf("⚠ 警告: 无法设置1250000波特率，使用默认38400\n");
        }
    }

    return fd;
}

// ==================== BMCU命令发送 ====================

static uint8_t package_num = 0;  // 包序号 0-7循环

void send_heartbeat(int fd) {
    uint8_t packet[] = {0x3D, 0xC0, 0x08, 0x00, 0x20, 0x00, 0x00, 0x00};

    packet[3] = crc8_calc(packet, 3);
    uint16_t crc16 = crc16_calc(packet, 6);
    packet[5] = crc16 & 0xFF;
    packet[6] = (crc16 >> 8) & 0xFF;

    write(fd, packet, sizeof(packet));
    printf("→ 发送心跳包: ");
    for (size_t i = 0; i < sizeof(packet); i++) printf("%02X ", packet[i]);
    printf("\n");
}

void send_online_detect(int fd, uint8_t ams_num, int phase) {
    uint8_t packet[29];

    memset(packet, 0, sizeof(packet));
    packet[0] = 0x3D;  // 帧头
    packet[1] = 0xC5;  // 短包 + 序号5
    packet[2] = 0x1D;  // 长度29
    packet[3] = 0x00;  // CRC8 (待计算)
    packet[4] = 0x05;  // CMD_ONLINE_DETECT
    packet[5] = phase; // 0=查询, 1=注册
    packet[6] = ams_num;

    // 序列号(20字节)
    if (phase == 1) {
        memset(&packet[7], '0', 20);
    }

    packet[3] = crc8_calc(packet, 3);
    uint16_t crc16 = crc16_calc(packet, 27);
    packet[27] = crc16 & 0xFF;
    packet[28] = (crc16 >> 8) & 0xFF;

    write(fd, packet, sizeof(packet));
    printf("→ 发送上线检测(阶段%d): ", phase);
    for (size_t i = 0; i < sizeof(packet); i++) printf("%02X ", packet[i]);
    printf("\n");
}

void send_motion_control(int fd, uint8_t ams_num, uint8_t slot, const char *action) {
    /*
     * 发送运动控制命令(长包)
     * slot: 0-3 (料仓编号), 0xFF (退料时使用)
     * action: "load" (送料), "unload" (退料), "idle" (停止)
     */
    uint8_t packet[62];  // 60字节数据 + 2字节CRC16
    memset(packet, 0, sizeof(packet));

    uint8_t status_flag, motion_flag;
    uint8_t actual_slot = slot;

    if (strcmp(action, "load") == 0) {
        status_flag = 0x03;
        motion_flag = 0x00;
    } else if (strcmp(action, "unload") == 0) {
        status_flag = 0x03;
        motion_flag = 0x00;
        actual_slot = 0xFF;  // 退料使用0xFF
    } else {  // idle
        status_flag = 0x01;
        motion_flag = 0x00;
        actual_slot = 0xFF;
    }

    packet[0] = 0x3D;  // 帧头
    packet[1] = 0xC0 | (package_num << 3);  // 短包 + 序号
    packet[2] = 0x3C;  // 长度60
    packet[3] = 0x00;  // CRC8 (待计算)
    packet[4] = 0x04;  // CMD_MOTION_LONG
    packet[5] = ams_num;
    packet[6] = status_flag;
    packet[7] = motion_flag;
    packet[8] = 0x00;  // 保留
    packet[9] = actual_slot;
    // packet[10-59] 已经是0

    packet[3] = crc8_calc(packet, 3);
    uint16_t crc16 = crc16_calc(packet, 60);
    packet[60] = crc16 & 0xFF;
    packet[61] = (crc16 >> 8) & 0xFF;

    write(fd, packet, sizeof(packet));
    printf("→ 发送运动控制: AMS=%d, 料仓=%d, 动作=%s\n", ams_num, slot, action);
    printf("  数据前20字节: ");
    for (int i = 0; i < 20; i++) printf("%02X ", packet[i]);
    printf("...\n");

    package_num = (package_num + 1) % 8;
}

void send_query_version(int fd, uint8_t ams_num) {
    /*
     * 查询固件版本(长包)
     */
    uint8_t packet[17];
    memset(packet, 0, sizeof(packet));

    packet[0] = 0x3D;  // 帧头
    packet[1] = 0x00;  // 长包标志
    packet[2] = 0x11;  // 长度低字节
    packet[3] = 0x00;  // 长度高字节
    packet[4] = 0x00;  // 包序号
    packet[5] = 0x00;  // 包序号
    packet[6] = 0x00;  // CRC8 (待计算)
    packet[7] = 0x00;  // 目标地址低
    packet[8] = 0x07;  // 目标地址高 (0x0700 = AMS)
    packet[9] = 0x00;  // 源地址低
    packet[10] = 0x00; // 源地址高
    packet[11] = 0x03; // 命令类型低 (0x0103 = VERSION)
    packet[12] = 0x01; // 命令类型高
    packet[13] = ams_num;

    packet[6] = crc8_calc(packet, 6);
    uint16_t crc16 = crc16_calc(packet, 15);
    packet[15] = crc16 & 0xFF;
    packet[16] = (crc16 >> 8) & 0xFF;

    write(fd, packet, sizeof(packet));
    printf("→ 查询固件版本: AMS=%d\n", ams_num);
    printf("  数据: ");
    for (size_t i = 0; i < sizeof(packet); i++) printf("%02X ", packet[i]);
    printf("\n");
}

// ==================== 数据接收和解析 ====================

void parse_packet_details(const uint8_t *packet, int len) {
    /*
     * 详细解析数据包内容
     */
    if (len < 6) return;

    uint8_t cmd = packet[4];

    if (cmd == 0x20) {
        printf("   [心跳应答]\n");
    } else if (cmd == 0x05) {
        printf("   [上线检测应答]\n");
        if (len >= 7) {
            printf("   AMS编号: %d\n", packet[6]);
        }
    } else if (cmd == 0x03) {
        printf("   [运动控制应答-短包]\n");
        if (len >= 29) {
            uint8_t ams = packet[5];
            uint8_t slot = packet[8];

            // 料丝长度(float, 4字节)
            float meters = 0;
            if (len >= 13) {
                memcpy(&meters, &packet[9], 4);
            }

            printf("   AMS: %d, 料仓: %d, 料丝: %.2f米\n", ams, slot, meters);
        }
    } else if (cmd == 0x04) {
        printf("   [运动控制应答-长包]\n");
        if (len >= 45) {
            uint8_t ams = packet[5];
            uint8_t humidity = packet[8];
            uint8_t online_flags = packet[9];
            uint8_t slot = packet[16];

            float meters = 0;
            if (len >= 25) {
                memcpy(&meters, &packet[21], 4);
            }

            printf("   AMS: %d, 湿度: %d%%\n", ams, humidity);
            printf("   料仓: %d, 料丝: %.2f米\n", slot, meters);
            printf("   在线标志: 0x%02X (", online_flags);
            for (int i = 0; i < 4; i++) {
                if (online_flags & (1 << i)) {
                    printf("仓%d在线 ", i);
                }
            }
            printf(")\n");
        }
    } else {
        // 尝试解析长包
        if (len >= 13 && packet[1] == 0x00) {
            uint16_t cmd_type = packet[11] | (packet[12] << 8);

            if (cmd_type == 0x0103) {
                printf("   [版本信息应答]\n");
                if (len >= 17) {
                    printf("   版本: %d.%d.%d.%d\n",
                           packet[16], packet[15], packet[14], packet[13]);
                }
            } else if (cmd_type == 0x0402) {
                printf("   [序列号应答]\n");
                if (len >= 20) {
                    uint8_t sn_len = packet[13];
                    if (sn_len > 0 && 14 + sn_len <= len) {
                        printf("   序列号: ");
                        for (int i = 0; i < sn_len; i++) {
                            printf("%c", packet[14 + i]);
                        }
                        printf("\n");
                    }
                }
            } else {
                printf("   [长包命令: 0x%04X]\n", cmd_type);
            }
        } else {
            printf("   [未知命令: 0x%02X]\n", cmd);
        }
    }
}

int receive_and_parse(int fd, int duration, int show_details) {
    uint8_t raw_buffer[1024];
    uint8_t decoded[20000];
    int decoded_len = 0;
    int total_bytes = 0;
    int valid_packets = 0;

    if (duration > 0) {
        printf("\n接收BMCU响应 (%d秒)...\n", duration);
    }

    time_t start_time = time(NULL);
    while (time(NULL) - start_time < duration) {
        int n = read(fd, raw_buffer, sizeof(raw_buffer));
        if (n > 0) {
            total_bytes += n;

            // 解码: 所有字节 & 0x3F
            for (int i = 0; i < n && decoded_len < (int)sizeof(decoded) - 1; i++) {
                decoded[decoded_len++] = raw_buffer[i] & 0x3F;
            }

            // 查找完整数据包
            for (int i = 0; i < decoded_len - 8; i++) {
                if (decoded[i] != 0x3D) continue;

                // 尝试不同的包长度
                for (int pkt_len = 8; pkt_len <= 63 && i + pkt_len <= decoded_len; pkt_len++) {
                    uint16_t crc_recv = decoded[i + pkt_len - 2] | (decoded[i + pkt_len - 1] << 8);
                    uint16_t crc_calc = crc16_calc(&decoded[i], pkt_len - 2);

                    if (crc_recv == crc_calc) {
                        valid_packets++;

                        if (show_details) {
                            printf("\n← 收到包#%d: 长度=%d字节, CRC16=%04X ✓\n",
                                   valid_packets, pkt_len, crc_recv);

                            // 显示原始数据
                            printf("   数据: ");
                            for (int k = 0; k < pkt_len && k < 40; k++) {
                                printf("%02X ", decoded[i + k]);
                            }
                            if (pkt_len > 40) printf("...");
                            printf("\n");

                            // 解析包内容
                            parse_packet_details(&decoded[i], pkt_len);
                        }

                        // 移除已处理的数据
                        memmove(decoded, &decoded[i + pkt_len], decoded_len - i - pkt_len);
                        decoded_len -= (i + pkt_len);
                        break;
                    }
                }
            }

            // 防止buffer溢出
            if (decoded_len > 15000) {
                memmove(decoded, &decoded[5000], decoded_len - 5000);
                decoded_len -= 5000;
            }
        }

        usleep(10000);  // 10ms
    }

    if (duration > 0 && show_details) {
        printf("\n========================================\n");
        printf("总接收: %d字节\n", total_bytes);
        printf("有效包: %d个\n", valid_packets);

        if (valid_packets > 0) {
            printf("✓ 通信成功\n");
        }
    }

    return valid_packets;
}

// ==================== 交互式菜单 ====================

void interactive_menu(int fd) {
    char input[128];
    int ams_num = 0;

    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║       BMCU 交互式测试菜单              ║\n");
    printf("╚════════════════════════════════════════╝\n");

    while (1) {
        printf("\n");
        printf("══════════════════════════════════════\n");
        printf("  1. 发送心跳包\n");
        printf("  2. 设备上线检测\n");
        printf("  3. 查询固件版本\n");
        printf("  4. 料仓0送料\n");
        printf("  5. 料仓1送料\n");
        printf("  6. 料仓2送料\n");
        printf("  7. 料仓3送料\n");
        printf("  8. 退料\n");
        printf("  9. 停止运动\n");
        printf("  0. 退出\n");
        printf("══════════════════════════════════════\n");
        printf("当前AMS编号: %d\n", ams_num);
        printf("══════════════════════════════════════\n");
        printf("请选择 (0-9, 或输入'a'更改AMS编号): ");

        if (fgets(input, sizeof(input), stdin) == NULL) {
            break;
        }

        input[strcspn(input, "\n")] = 0;  // 移除换行符

        if (strlen(input) == 0) continue;

        char choice = input[0];

        if (choice == '0') {
            printf("\n退出程序\n");
            break;
        } else if (choice == 'a' || choice == 'A') {
            printf("输入AMS编号 (0-3): ");
            if (fgets(input, sizeof(input), stdin)) {
                int new_ams = atoi(input);
                if (new_ams >= 0 && new_ams <= 3) {
                    ams_num = new_ams;
                    printf("✓ AMS编号已设置为: %d\n", ams_num);
                } else {
                    printf("✗ 无效的AMS编号\n");
                }
            }
            continue;
        }

        printf("\n");

        switch (choice) {
            case '1':
                send_heartbeat(fd);
                receive_and_parse(fd, 2, 1);
                break;

            case '2':
                send_online_detect(fd, ams_num, 0);
                usleep(500000);
                send_online_detect(fd, ams_num, 1);
                receive_and_parse(fd, 3, 1);
                break;

            case '3':
                send_query_version(fd, ams_num);
                receive_and_parse(fd, 3, 1);
                break;

            case '4':
            case '5':
            case '6':
            case '7': {
                int slot = choice - '4';
                send_motion_control(fd, ams_num, slot, "load");
                printf("\n⏱ 正在送料，请观察BMCU电机动作...\n");
                receive_and_parse(fd, 5, 1);
                break;
            }

            case '8':
                send_motion_control(fd, ams_num, 0, "unload");
                printf("\n⏱ 正在退料，请观察BMCU电机动作...\n");
                receive_and_parse(fd, 5, 1);
                break;

            case '9':
                send_motion_control(fd, ams_num, 0, "idle");
                printf("\n⏹ 停止运动命令已发送\n");
                receive_and_parse(fd, 2, 1);
                break;

            default:
                printf("✗ 无效选择\n");
        }
    }
}

// ==================== 主程序 ====================

int main(int argc, char *argv[]) {
    const char *device = argc > 1 ? argv[1] : "/dev/ttyUSB0";
    int interactive = (argc <= 2 || strcmp(argv[2], "-i") == 0);

    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║   BMCU 通信工具 v1.0                  ║\n");
    printf("║   9位RS485通信成功方案                 ║\n");
    printf("╚════════════════════════════════════════╝\n");
    printf("\n");
    printf("串口设备: %s\n", device);
    printf("模式: %s\n", interactive ? "交互式" : "测试");
    printf("\n");

    // 1. 打开串口
    int fd = setup_bmcu_serial(device);
    if (fd < 0) {
        return 1;
    }

    printf("\n");

    if (interactive) {
        // 交互式模式
        printf("初始化...\n");
        printf("  1. 发送心跳包\n");
        send_heartbeat(fd);
        usleep(300000);

        printf("  2. 设置设备类型 (AMS 0x0700)\n");
        printf("     ⚠ 关键: 必须发送长格式命令来设置设备类型，否则电机不会动!\n");
        send_query_version(fd, 0);
        usleep(500000);

        printf("  3. 清空缓冲区\n");
        tcflush(fd, TCIFLUSH);
        printf("\n✓ 初始化完成, 设备类型已设置为AMS\n\n");

        interactive_menu(fd);
    } else {
        // 自动测试模式
        printf("初始化设备类型...\n");
        send_query_version(fd, 0);
        usleep(500000);

        send_heartbeat(fd);
        usleep(500000);

        send_online_detect(fd, 0, 0);
        usleep(500000);
        send_online_detect(fd, 0, 1);

        receive_and_parse(fd, 10, 1);

        printf("\n✓✓✓ 自动测试完成\n");
    }

    // 关闭串口
    close(fd);

    printf("\n程序结束\n\n");
    return 0;
}
