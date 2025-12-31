#!/usr/bin/env python3
"""
提取并分析A1 mini命令包的完整结构
"""
import re

def crc8_calc(data):
    """CRC8计算 (poly=0x39, init=0x66)"""
    table = []
    for i in range(256):
        crc = i
        for _ in range(8):
            crc = ((crc << 1) ^ 0x39) & 0xFF if crc & 0x80 else (crc << 1) & 0xFF
        table.append(crc)

    crc = 0x66
    for b in data:
        crc = table[crc ^ b]
    return crc

def crc16_calc(data):
    """CRC16计算 (poly=0x1021, init=0x913D)"""
    table = []
    for i in range(256):
        val = i << 8
        for _ in range(8):
            val = ((val << 1) ^ 0x1021) & 0xFFFF if val & 0x8000 else (val << 1) & 0xFFFF
        table.append(val)

    val = 0x913D
    for b in data:
        val = table[((val >> 8) ^ b) & 0xFF] ^ ((val << 8) & 0xFFFF)
    return val & 0xFFFF

def parse_capture():
    """解析抓包文件，找到完整的A1命令包"""
    with open('a1_capture_raw.log', 'r') as f:
        content = f.read()

    # 提取所有RAW行
    raw_pattern = r'\[\s*([\d.]+)s\] RAW\(\s*(\d+)字节\): ((?:[0-9A-F]{2}\s*)+)'
    matches = re.findall(raw_pattern, content)

    # 收集所有数据字节
    all_bytes = []
    for _, _, hex_data in matches:
        bytes_list = [int(b, 16) for b in hex_data.strip().split()]
        all_bytes.extend(bytes_list)

    print(f"总共收集 {len(all_bytes)} 字节\n")

    # 解码所有字节（& 0x3F）
    decoded = [b & 0x3F for b in all_bytes]

    print("查找以 3D 05 开头的完整包...\n")
    print("="*70)

    commands = []
    i = 0
    while i < len(decoded) - 5:
        # 查找 3D 05 开头
        if decoded[i] == 0x3D and decoded[i+1] == 0x05:
            # 获取长度字段
            if i + 2 < len(decoded):
                pkt_len = decoded[i + 2]

                # 合理性检查
                if 4 <= pkt_len <= 20 and i + pkt_len <= len(decoded):
                    packet = decoded[i:i+pkt_len]

                    # 验证CRC
                    if len(packet) >= 6:
                        crc8_recv = packet[3]
                        crc8_calc_val = crc8_calc(packet[:3])

                        crc16_recv = packet[-1] << 8 | packet[-2]
                        crc16_calc_val = crc16_calc(packet[:-2])

                        crc8_ok = (crc8_recv == crc8_calc_val)
                        crc16_ok = (crc16_recv == crc16_calc_val)

                        if crc8_ok or crc16_ok:  # 至少一个CRC正确
                            commands.append({
                                'offset': i,
                                'length': pkt_len,
                                'data': packet,
                                'crc8_ok': crc8_ok,
                                'crc16_ok': crc16_ok
                            })

                            print(f"\n✓ 找到有效包 (偏移={i}, 长度={pkt_len})")
                            print(f"数据: {' '.join(f'{b:02X}' for b in packet)}")
                            print(f"CRC8: {'✓' if crc8_ok else '✗'}  CRC16: {'✓' if crc16_ok else '✗'}")

                            # 解析包内容
                            if len(packet) >= 5:
                                cmd_type = packet[4]
                                print(f"命令类型: 0x{cmd_type:02X}", end="")
                                if cmd_type == 0x20:
                                    print(" (心跳包!)")
                                elif cmd_type == 0x03:
                                    print(" (查询/状态)")
                                else:
                                    print()

                            i += pkt_len
                            continue

        i += 1

    print("\n" + "="*70)
    print(f"\n总共找到 {len(commands)} 个有效的A1命令包")

    if commands:
        print("\n统计命令类型:")
        cmd_types = {}
        for cmd in commands:
            if len(cmd['data']) >= 5:
                ct = cmd['data'][4]
                cmd_types[ct] = cmd_types.get(ct, 0) + 1

        for ct, count in sorted(cmd_types.items()):
            print(f"  0x{ct:02X}: {count} 次", end="")
            if ct == 0x20:
                print(" ← 心跳包!!!")
            else:
                print()

if __name__ == '__main__':
    parse_capture()
