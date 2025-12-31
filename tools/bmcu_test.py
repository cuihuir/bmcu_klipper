#!/usr/bin/env python3
"""
BMCU通信测试脚本
基于BambuBus协议实现与BMCU的串口通信测试

硬件连接：
USB-TTL ←→ BMCU
  TX    ←→  RX (UART1 PA10)
  RX    ←→  TX (UART1 PA9)
  GND   ←→  GND

注意：BMCU使用半双工RS485，需要DE控制。如果使用普通USB-TTL，
可能需要修改BMCU固件或使用带DE控制的RS485转USB模块。
"""

import serial
import struct
import time
import sys
from threading import Thread, Event

class CRC8:
    """CRC8校验 - 多项式0x39, 初值0x66"""
    def __init__(self):
        self.poly = 0x39
        self.init = 0x66
        self.table = self._generate_table()

    def _generate_table(self):
        table = []
        for i in range(256):
            crc = i
            for _ in range(8):
                if crc & 0x80:
                    crc = ((crc << 1) ^ self.poly) & 0xFF
                else:
                    crc = (crc << 1) & 0xFF
            table.append(crc)
        return table

    def calc(self, data):
        crc = self.init
        for byte in data:
            crc = self.table[crc ^ byte]
        return crc

class CRC16:
    """CRC16校验 - 多项式0x1021, 初值0x913D"""
    def __init__(self):
        self.poly = 0x1021
        self.init = 0x913D
        self.table = self._generate_table()

    def _generate_table(self):
        table = []
        for i in range(256):
            crc = i << 8
            for _ in range(8):
                if crc & 0x8000:
                    crc = ((crc << 1) ^ self.poly) & 0xFFFF
                else:
                    crc = (crc << 1) & 0xFFFF
            table.append(crc)
        return table

    def calc(self, data):
        crc = self.init
        for byte in data:
            crc = self.table[((crc >> 8) ^ byte) & 0xFF] ^ ((crc << 8) & 0xFFFF)
        return crc & 0xFFFF

class BMCUTester:
    # 设备类型
    DEVICE_AMS = 0x0700
    DEVICE_AMS_LITE = 0x1200

    # 命令类型
    CMD_MOTION_SHORT = 0x03
    CMD_MOTION_LONG = 0x04
    CMD_ONLINE_DETECT = 0x05
    CMD_REQ_06 = 0x06
    CMD_NFC_DETECT = 0x07
    CMD_SET_FILAMENT = 0x08
    CMD_HEARTBEAT = 0x20

    # 长包命令类型
    CMD_LONG_MC_ONLINE = 0x021A
    CMD_LONG_READ_FILAMENT = 0x0211
    CMD_LONG_SET_FILAMENT_V2 = 0x0218
    CMD_LONG_VERSION = 0x0103
    CMD_LONG_SERIAL = 0x0402

    def __init__(self, port='/dev/ttyUSB0', ams_num=0):
        """
        初始化BMCU测试器

        Args:
            port: 串口设备路径
            ams_num: AMS编号 0-3 对应 A/B/C/D
        """
        self.port = port
        self.ams_num = ams_num
        self.ser = None
        self.crc8 = CRC8()
        self.crc16 = CRC16()
        self.package_num = 0  # 包序号 0-7循环
        self.running = False
        self.rx_thread = None
        self.stop_event = Event()

        # 状态变量
        self.device_type = None
        self.filament_status = [False, False, False, False]  # 4个料仓在线状态
        self.current_slot = None
        self.received_count = 0  # 接收到的包计数

    def open(self):
        """打开串口"""
        try:
            # 注意：pyserial不直接支持9位数据位
            # 这里使用8N1作为测试，实际可能需要特殊处理
            self.ser = serial.Serial(
                port=self.port,
                baudrate=1250000,
                bytesize=serial.EIGHTBITS,  # BMCU实际是9位+偶校验
                parity=serial.PARITY_EVEN,
                stopbits=serial.STOPBITS_ONE,
                timeout=0.1
            )
            print(f"✓ 串口已打开: {self.port}")
            print(f"  配置: 1250000 8E1")
            print(f"  AMS编号: {self.ams_num}")
            print(f"\n⚠ 注意: BMCU使用9位数据位，如果通信失败请使用RS485转换器\n")

            # 启动接收线程
            self.running = True
            self.rx_thread = Thread(target=self._receive_loop, daemon=True)
            self.rx_thread.start()

            return True
        except Exception as e:
            print(f"✗ 串口打开失败: {e}")
            return False

    def close(self):
        """关闭串口"""
        self.running = False
        self.stop_event.set()
        if self.rx_thread:
            self.rx_thread.join(timeout=1)
        if self.ser and self.ser.is_open:
            self.ser.close()
            print("串口已关闭")

    def _add_crc(self, data, is_short=True):
        """添加CRC8和CRC16校验"""
        data = bytearray(data)

        # 计算CRC8位置
        if is_short:
            crc8_pos = 3
            crc8_data = data[0:3]
        else:
            crc8_pos = 6
            crc8_data = data[0:6]

        # 添加CRC8
        if len(data) > crc8_pos:
            data[crc8_pos] = self.crc8.calc(crc8_data)

        # 计算并添加CRC16
        crc16_data = data[0:-2]
        crc16_val = self.crc16.calc(crc16_data)
        data[-2] = crc16_val & 0xFF
        data[-1] = (crc16_val >> 8) & 0xFF

        return bytes(data)

    def _send_packet(self, data):
        """发送数据包"""
        if not self.ser or not self.ser.is_open:
            return False

        try:
            self.ser.write(data)
            print(f"→ 发送: {data.hex(' ')}")
            return True
        except Exception as e:
            print(f"✗ 发送失败: {e}")
            return False

    def _receive_loop(self):
        """接收数据循环"""
        buffer = bytearray()
        raw_buffer = bytearray()  # 保存原始数据用于调试
        raw_bytes_count = 0  # 原始字节计数

        while self.running and not self.stop_event.is_set():
            try:
                if self.ser.in_waiting > 0:
                    data = self.ser.read(self.ser.in_waiting)
                    raw_bytes_count += len(data)

                    # ✨ 9位数据解码：清除bit7和bit6
                    decoded_data = bytearray([b & 0x3F for b in data])

                    # 保存原始数据和解码数据
                    raw_buffer.extend(data)
                    buffer.extend(decoded_data)

                    # 查找完整数据包
                    while len(buffer) > 0 and len(raw_buffer) > 0:
                        # 查找帧头
                        if buffer[0] != 0x3D:
                            buffer.pop(0)
                            raw_buffer.pop(0)
                            continue

                        # 至少需要6字节才能确定长度
                        if len(buffer) < 6 or len(raw_buffer) < 6:
                            break

                        # 确定包长度 - 使用原始数据的bit7判断包类型
                        is_short_packet = (raw_buffer[1] & 0x80) != 0

                        if is_short_packet:  # 短包
                            packet_len = buffer[2]
                        else:  # 长包
                            if len(buffer) < 4:
                                break
                            packet_len = struct.unpack('<H', buffer[2:4])[0]

                        # 包长度合理性检查(BMCU包一般不超过200字节)
                        if packet_len > 200 or packet_len < 6:
                            # 包长度异常，丢弃第一个字节重新查找
                            buffer.pop(0)
                            raw_buffer.pop(0)
                            continue

                        # 等待完整包
                        if len(buffer) < packet_len or len(raw_buffer) < packet_len:
                            break

                        # 提取数据包(解码后的)和原始包
                        packet = bytes(buffer[0:packet_len])
                        raw_packet = bytes(raw_buffer[0:packet_len])
                        buffer = buffer[packet_len:]
                        raw_buffer = raw_buffer[packet_len:]

                        # 解析数据包
                        self._parse_packet(packet, raw_packet, is_short_packet)

                time.sleep(0.01)
            except Exception as e:
                if self.running:
                    print(f"✗ 接收错误: {e}")
                time.sleep(0.1)

    def _parse_packet(self, packet, raw_packet, is_short):
        """解析接收到的数据包"""
        self.received_count += 1

        # 判断包类型
        packet_type = "短包" if is_short else "长包"

        print(f"\n← 接收[{self.received_count}] {packet_type} ({len(packet)}字节): {packet.hex(' ')}")

        if len(packet) < 6:
            print(f"  ✗ 包太短")
            return

        # 验证CRC16
        crc16_received = struct.unpack('<H', packet[-2:])[0]
        crc16_calc = self.crc16.calc(packet[:-2])

        if crc16_received != crc16_calc:
            print(f"  ✗ CRC16校验失败 (接收:{crc16_received:04X} 计算:{crc16_calc:04X})")
            print(f"     原始包: {raw_packet.hex(' ')}")
            print(f"     包结构: header={packet[0]:02X} type={packet[1]:02X} len={packet[2]:02X}")
            return

        print(f"  ✓ CRC16校验通过")

        # 解析包类型
        if is_short:
            cmd = packet[4]
            self._parse_short_packet(cmd, packet)
        else:  # 长包
            if len(packet) >= 13:
                cmd_type = struct.unpack('<H', packet[11:13])[0]
                self._parse_long_packet(cmd_type, packet)

    def _parse_short_packet(self, cmd, packet):
        """解析短包"""
        if cmd == self.CMD_ONLINE_DETECT:
            print(f"  ↳ 设备上线注册应答")
            if len(packet) >= 7:
                ams_num = packet[6]
                print(f"     AMS编号: {ams_num}")

        elif cmd == self.CMD_MOTION_SHORT:
            print(f"  ↳ 运动控制应答(短)")
            if len(packet) >= 29:
                ams_num = packet[5]
                slot = packet[8]
                meters = struct.unpack('<f', packet[9:13])[0]
                print(f"     AMS: {ams_num}, 料仓: {slot}, 料丝: {meters:.2f}m")

        elif cmd == self.CMD_MOTION_LONG:
            print(f"  ↳ 运动控制应答(长)")
            if len(packet) >= 45:
                ams_num = packet[5]
                humidity = packet[8]
                flags = packet[9:13]
                slot = packet[16]
                meters = struct.unpack('<f', packet[21:25])[0]
                print(f"     AMS: {ams_num}, 湿度: {humidity}%")
                print(f"     料仓: {slot}, 料丝: {meters:.2f}m")
                print(f"     在线标志: {flags[0]:02X}")

        else:
            print(f"  ↳ 未知短包命令: 0x{cmd:02X}")

    def _parse_long_packet(self, cmd_type, packet):
        """解析长包"""
        if cmd_type == self.CMD_LONG_VERSION:
            print(f"  ↳ 版本信息应答")
            if len(packet) >= 17:
                version = packet[13:17]
                print(f"     版本: {version[3]}.{version[2]}.{version[1]}.{version[0]}")

        elif cmd_type == self.CMD_LONG_SERIAL:
            print(f"  ↳ 序列号应答")
            if len(packet) >= 20:
                serial_len = packet[13]
                serial_num = packet[14:14+serial_len].decode('ascii', errors='ignore')
                print(f"     序列号: {serial_num}")

        else:
            print(f"  ↳ 未知长包命令: 0x{cmd_type:04X}")

    def send_heartbeat(self):
        """发送心跳包"""
        print("\n[测试] 发送心跳包...")

        # 构建心跳包 (参考BambuBus.cpp)
        packet = bytearray([
            0x3D,                    # 帧头
            0xC0 | (self.package_num << 3),  # 包类型+序号
            0x08,                    # 长度
            0x00,                    # CRC8 (待计算)
            self.CMD_HEARTBEAT,      # 命令码
            0x00, 0x00,              # CRC16 (待计算)
            0x00                     # 填充
        ])

        packet = self._add_crc(packet, is_short=True)
        self._send_packet(packet)
        self._inc_package_num()
        time.sleep(0.5)

    def send_online_detect(self, phase=0):
        """
        发送设备上线检测

        Args:
            phase: 0=广播查询, 1=注册确认
        """
        print(f"\n[测试] 发送设备上线检测 (阶段{phase})...")

        if phase == 0:
            # 第一阶段：广播查询
            packet = bytearray([
                0x3D, 0xC5, 0x1D, 0x00, 0x05, 0x00, 0x00,
                # 20字节序列号区域
                0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                0x00, 0x00  # CRC16
            ])
        else:
            # 第二阶段：确认注册
            packet = bytearray([
                0x3D, 0xC5, 0x1D, 0x00, 0x05, 0x01, self.ams_num,
                # 20字节序列号
                0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30,
                0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30,
                0x00, 0x00  # CRC16
            ])

        packet = self._add_crc(packet, is_short=True)
        self._send_packet(packet)
        time.sleep(0.5)

    def send_query_version(self):
        """查询固件版本"""
        print("\n[测试] 查询固件版本...")

        # 构建长包
        packet = bytearray([
            0x3D, 0x00,              # 帧头+长包标志
            0x00, 0x00,              # 包序号
            0x11, 0x00,              # 长度 (17字节)
            0x00,                    # CRC8
            self.DEVICE_AMS, 0x07,   # 目标地址
            0x00, 0x00,              # 源地址
            0x03, 0x01,              # 命令类型 0x0103
            self.ams_num,            # AMS编号
            0x00, 0x00               # CRC16
        ])

        packet = self._add_crc(packet, is_short=False)
        self._send_packet(packet)
        time.sleep(0.5)

    def send_motion_command(self, slot, action='load'):
        """
        发送运动控制命令

        Args:
            slot: 料仓编号 0-3
            action: 'load'=送料, 'unload'=退料, 'idle'=停止
        """
        print(f"\n[测试] 发送运动命令: 料仓{slot} - {action}...")

        # 根据动作确定标志
        if action == 'load':
            status_flag = 0x03
            motion_flag = 0x00
        elif action == 'unload':
            status_flag = 0x03
            motion_flag = 0x00
            slot = 0xFF  # 退料使用0xFF
        else:  # idle
            status_flag = 0x01
            motion_flag = 0x00
            slot = 0xFF

        # 构建运动控制长包
        packet = bytearray([
            0x3D,
            0xC0 | (self.package_num << 3),
            0x3C,                    # 长度
            0x00,                    # CRC8
            self.CMD_MOTION_LONG,
            self.ams_num,
            status_flag,
            motion_flag,
            0x00,                    # 保留
            slot,
            0x00, 0x00, 0x00,        # 保留
        ])

        # 填充剩余数据 (参考Dxx_res结构)
        packet.extend([0x00] * 40)  # 补充到60字节
        packet.extend([0x00, 0x00])  # CRC16

        packet = self._add_crc(packet, is_short=True)
        self._send_packet(packet)
        self._inc_package_num()
        time.sleep(0.5)

    def _inc_package_num(self):
        """递增包序号"""
        self.package_num = (self.package_num + 1) % 8

    def interactive_menu(self):
        """交互式测试菜单"""
        while True:
            print("\n" + "="*50)
            print("BMCU 测试菜单")
            print("="*50)
            print("1. 发送心跳包")
            print("2. 设备上线检测")
            print("3. 查询版本信息")
            print("4. 料仓0送料")
            print("5. 料仓1送料")
            print("6. 料仓2送料")
            print("7. 料仓3送料")
            print("8. 退料")
            print("9. 停止运动")
            print("0. 退出")
            print("="*50)

            try:
                choice = input("请选择 (0-9): ").strip()

                if choice == '0':
                    break
                elif choice == '1':
                    self.send_heartbeat()
                elif choice == '2':
                    self.send_online_detect(0)
                    time.sleep(0.5)
                    self.send_online_detect(1)
                elif choice == '3':
                    self.send_query_version()
                elif choice in ['4', '5', '6', '7']:
                    slot = int(choice) - 4
                    self.send_motion_command(slot, 'load')
                elif choice == '8':
                    self.send_motion_command(0, 'unload')
                elif choice == '9':
                    self.send_motion_command(0, 'idle')
                else:
                    print("无效选择")

            except KeyboardInterrupt:
                break
            except Exception as e:
                print(f"错误: {e}")

def main():
    """主函数"""
    import argparse

    parser = argparse.ArgumentParser(description='BMCU通信测试工具')
    parser.add_argument('-p', '--port', default='/dev/ttyUSB0', help='串口设备 (默认: /dev/ttyUSB0)')
    parser.add_argument('-a', '--ams', type=int, default=0, choices=[0,1,2,3], help='AMS编号 0-3 (默认: 0)')
    parser.add_argument('-t', '--test', choices=['heartbeat', 'online', 'version', 'load0', 'unload'], help='快速测试模式')
    parser.add_argument('-w', '--wait', type=int, default=5, help='快速测试模式等待时间(秒) (默认: 5)')
    parser.add_argument('-l', '--listen', action='store_true', help='只监听模式（不发送任何数据，只接收）')

    args = parser.parse_args()

    tester = BMCUTester(port=args.port, ams_num=args.ams)

    if not tester.open():
        return 1

    try:
        if args.listen:
            # 只监听模式
            print("\n" + "="*60)
            print("🎧 进入监听模式 - 只接收数据，不发送任何命令")
            print("="*60)
            print("\n⏱ 持续监听中... (按 Ctrl+C 退出)\n")

            try:
                while True:
                    time.sleep(1)
            except KeyboardInterrupt:
                print("\n\n用户中断监听")

        elif args.test:
            # 快速测试模式
            print(f"\n执行快速测试: {args.test}")
            print(f"等待{args.wait}秒接收BMCU响应...\n")
            time.sleep(1)  # 等待串口稳定

            if args.test == 'heartbeat':
                tester.send_heartbeat()
            elif args.test == 'online':
                tester.send_online_detect(0)
                time.sleep(0.5)
                tester.send_online_detect(1)
            elif args.test == 'version':
                tester.send_query_version()
            elif args.test == 'load0':
                tester.send_motion_command(0, 'load')
            elif args.test == 'unload':
                tester.send_motion_command(0, 'unload')

            print(f"\n⏱ 等待{args.wait}秒接收响应...")
            for i in range(args.wait):
                time.sleep(1)
                print(f"  {i+1}/{args.wait}秒...", end='\r')

            print(f"\n\n{'='*50}")
            if tester.received_count > 0:
                print(f"✓ 测试完成，收到{tester.received_count}个响应包")
            else:
                print("⚠ 测试完成，但未收到BMCU响应")
                print("\n可能的原因：")
                print("  1. BMCU未上电")
                print("  2. 接线错误 (TX<->RX 需要交叉连接)")
                print("  3. BMCU需要先注册，试试: -t online")
                print("  4. RS485 A+/B- 接反")
                print("\n建议：使用交互模式测试")
                print("  ./bmcu_test.py -p /dev/ttyUSB0")
            print(f"{'='*50}")
        else:
            # 交互式模式
            print("\n进入交互式测试模式...")
            time.sleep(1)
            tester.interactive_menu()

    except KeyboardInterrupt:
        print("\n\n用户中断")
    finally:
        tester.close()

    return 0

if __name__ == '__main__':
    sys.exit(main())
