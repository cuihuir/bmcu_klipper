#!/usr/bin/env python3
"""
BMCU原始数据监控工具
用于确认Linux是否收到BMCU的数据
"""

import serial
import time
import sys

def print_hex_dump(data, prefix=""):
    """以十六进制和ASCII格式打印数据"""
    hex_str = ' '.join([f'{b:02x}' for b in data])
    ascii_str = ''.join([chr(b) if 32 <= b < 127 else '.' for b in data])
    print(f"{prefix}HEX: {hex_str}")
    print(f"{prefix}ASCII: {ascii_str}")

def monitor_serial(port, baudrate=1250000, duration=None):
    """
    监控串口原始数据

    Args:
        port: 串口设备路径
        baudrate: 波特率
        duration: 监听时长(秒)，None表示持续监听
    """
    print("="*70)
    print(f"BMCU原始数据监控工具")
    print("="*70)
    print(f"串口: {port}")
    print(f"波特率: {baudrate}")
    print(f"数据位: 8")
    print(f"校验: Even")
    print(f"停止位: 1")
    print("="*70)
    print()

    try:
        # 打开串口
        ser = serial.Serial(
            port=port,
            baudrate=baudrate,
            bytesize=serial.EIGHTBITS,
            parity=serial.PARITY_EVEN,
            stopbits=serial.STOPBITS_ONE,
            timeout=0.1
        )

        print("✓ 串口已打开")
        print("\n开始监听... (按 Ctrl+C 停止)\n")

        total_bytes = 0
        packet_count = 0
        start_time = time.time()
        last_data_time = start_time

        while True:
            # 检查是否超时
            if duration and (time.time() - start_time) > duration:
                break

            # 读取数据
            if ser.in_waiting > 0:
                data = ser.read(ser.in_waiting)
                current_time = time.time()

                if len(data) > 0:
                    total_bytes += len(data)
                    packet_count += 1
                    elapsed = current_time - last_data_time
                    last_data_time = current_time

                    # 打印时间戳和数据量
                    timestamp = time.strftime("%H:%M:%S")
                    print(f"\n{'='*70}")
                    print(f"[{timestamp}] 数据包 #{packet_count} | 长度: {len(data)} 字节 | 间隔: {elapsed:.3f}秒")
                    print(f"{'='*70}")

                    # 打印数据
                    print_hex_dump(data, "  ")

                    # 检查是否有0x3D帧头
                    if 0x3D in data:
                        indices = [i for i, b in enumerate(data) if b == 0x3D]
                        print(f"  🔍 发现帧头 0x3D 在位置: {indices}")

                    print()

            else:
                time.sleep(0.01)

        # 打印统计
        print("\n" + "="*70)
        print("监听统计:")
        print("="*70)
        print(f"总字节数: {total_bytes}")
        print(f"数据包数: {packet_count}")
        print(f"运行时间: {time.time() - start_time:.1f} 秒")

        if total_bytes > 0:
            avg_rate = total_bytes / (time.time() - start_time)
            print(f"平均速率: {avg_rate:.1f} 字节/秒")
            print("\n✓ 确认收到数据！")
        else:
            print("\n⚠ 未收到任何数据")
            print("\n可能原因：")
            print("  1. BMCU未上电")
            print("  2. 接线错误")
            print("  3. RS485方向控制问题")

        ser.close()

    except serial.SerialException as e:
        print(f"✗ 串口错误: {e}")
        return 1
    except KeyboardInterrupt:
        print("\n\n用户中断")
        if 'ser' in locals() and ser.is_open:
            ser.close()
    except Exception as e:
        print(f"✗ 错误: {e}")
        return 1

    return 0

def main():
    import argparse

    parser = argparse.ArgumentParser(description='BMCU原始数据监控')
    parser.add_argument('-p', '--port', default='/dev/ttyUSB0', help='串口设备')
    parser.add_argument('-b', '--baud', type=int, default=1250000, help='波特率 (默认: 1250000)')
    parser.add_argument('-d', '--duration', type=int, help='监听时长(秒)，不指定则持续监听')

    args = parser.parse_args()

    return monitor_serial(args.port, args.baud, args.duration)

if __name__ == '__main__':
    sys.exit(main())
