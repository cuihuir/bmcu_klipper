#!/usr/bin/env python3
"""
分析原始9位UART数据流
找出第9位的编码规律
"""

def analyze_9bit_encoding(filename):
    """分析9位数据如何编码在8位字节中"""
    with open(filename, 'rb') as f:
        data = f.read()

    print(f"文件大小: {len(data)} 字节\n")

    # 显示前200字节的原始数据和解码数据
    print("="*80)
    print("原始数据 vs 解码数据 (前200字节)")
    print("="*80)

    for i in range(0, min(200, len(data)), 20):
        chunk = data[i:i+20]

        # 原始
        print(f"\n[{i:04d}] RAW: ", end="")
        for b in chunk:
            print(f"{b:02X} ", end="")

        # 解码
        print(f"\n       DEC: ", end="")
        for b in chunk:
            decoded = b & 0x3F
            print(f"{decoded:02X} ", end="")

        # 标记第9位（第6、7位）
        print(f"\n       BIT: ", end="")
        for b in chunk:
            bit9_high = (b >> 6) & 0x03  # 提取第6、7位
            if bit9_high == 0:
                print("-- ", end="")
            elif bit9_high == 1:
                print("01 ", end="")
            elif bit9_high == 2:
                print("10 ", end="")
            else:  # 3
                print("11 ", end="")
        print()

    # 统计第6、7位的组合
    print("\n" + "="*80)
    print("第6、7位统计 (可能是第9位编码)")
    print("="*80)

    bit_patterns = {0: 0, 1: 0, 2: 0, 3: 0}
    for b in data:
        pattern = (b >> 6) & 0x03
        bit_patterns[pattern] += 1

    total = sum(bit_patterns.values())
    for pattern, count in sorted(bit_patterns.items()):
        pct = count * 100.0 / total
        print(f"  {pattern:02b} (第6、7位): {count:6d} 次 ({pct:5.1f}%)")

    # 查找 3D 开头的包
    print("\n" + "="*80)
    print("查找所有 3D 开头的包")
    print("="*80)

    packets_by_second_byte = {}

    i = 0
    while i < len(data) - 1:
        if (data[i] & 0x3F) == 0x3D:  # 解码后是3D
            second_raw = data[i+1]
            second_dec = second_raw & 0x3F

            key = f"{second_raw:02X}"
            if key not in packets_by_second_byte:
                packets_by_second_byte[key] = []

            # 提取接下来的10字节
            packet = data[i:i+10]
            packets_by_second_byte[key].append((i, packet))

            i += 1
        else:
            i += 1

    print(f"\n找到 {len(packets_by_second_byte)} 种不同的包类型:\n")

    for second_byte, packets in sorted(packets_by_second_byte.items()):
        second_val = int(second_byte, 16)
        second_dec = second_val & 0x3F
        bit67 = (second_val >> 6) & 0x03

        print(f"\n3D {second_byte} (解码:3D {second_dec:02X}, 第6-7位:{bit67:02b}) - {len(packets)} 个包")

        # 显示前3个例子
        for i, (offset, pkt) in enumerate(packets[:3]):
            print(f"  [{offset:04d}] RAW: {' '.join(f'{b:02X}' for b in pkt)}")
            print(f"         DEC: {' '.join(f'{b & 0x3F:02X}' for b in pkt)}")

if __name__ == '__main__':
    import sys
    filename = sys.argv[1] if len(sys.argv) > 1 else 'bmcu_raw.bin'

    try:
        analyze_9bit_encoding(filename)
    except FileNotFoundError:
        print(f"错误: 文件 {filename} 不存在")
        print("\n请先运行: ./save_raw_stream /dev/ttyUSB0 10")
