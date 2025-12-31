#!/usr/bin/env python3
"""
分析抓包数据，区分BMCU广播和A1 mini命令
"""
import re
import sys

def parse_capture_file(filename):
    """解析抓包文件"""
    with open(filename, 'r') as f:
        content = f.read()

    # 提取所有RAW行
    raw_pattern = r'\[\s*([\d.]+)s\] RAW\(\s*(\d+)字节\): ((?:[0-9A-F]{2}\s*)+)'
    matches = re.findall(raw_pattern, content)

    print(f"找到 {len(matches)} 条数据包\n")

    bmcu_broadcasts = []
    potential_commands = []

    for timestamp, byte_count, hex_data in matches:
        bytes_list = hex_data.strip().split()
        if len(bytes_list) < 2:
            continue

        # 检查包头
        if bytes_list[0] == '3D':
            second_byte = bytes_list[1]

            # BMCU广播包的特征：3D C5/C0/C8/D0/D8/E0/E8/F0/F8
            bmcu_patterns = ['C0', 'C5', 'C8', 'D0', 'D8', 'E0', 'E8', 'F0', 'F8']

            if second_byte in bmcu_patterns:
                bmcu_broadcasts.append((timestamp, bytes_list))
            else:
                # 可能是命令包！
                potential_commands.append((timestamp, bytes_list))

    print(f"BMCU广播包: {len(bmcu_broadcasts)} 个")
    print(f"可能的A1命令: {len(potential_commands)} 个\n")

    if potential_commands:
        print("="*60)
        print("发现可能的A1 mini命令包!")
        print("="*60)
        for ts, data in potential_commands[:20]:  # 只显示前20个
            print(f"\n[{ts}s] 长度={len(data)} 字节")
            print(f"RAW: {' '.join(data[:20])}" + (" ..." if len(data) > 20 else ""))

            # 解码（& 0x3F）
            decoded = [f"{int(b, 16) & 0x3F:02X}" for b in data[:20]]
            print(f"DEC: {' '.join(decoded)}" + (" ..." if len(data) > 20 else ""))
    else:
        print("⚠ 没有发现明显的命令包")
        print("\n最常见的包类型（原始第2字节）：")

        second_bytes = {}
        for ts, data in bmcu_broadcasts[:100]:
            if len(data) >= 2:
                sb = data[1]
                second_bytes[sb] = second_bytes.get(sb, 0) + 1

        for sb, count in sorted(second_bytes.items(), key=lambda x: -x[1])[:10]:
            print(f"  3D {sb}: {count} 次")

if __name__ == '__main__':
    filename = sys.argv[1] if len(sys.argv) > 1 else 'a1_capture_raw.log'
    parse_capture_file(filename)
