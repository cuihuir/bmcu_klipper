#!/usr/bin/env python3
"""
9位数据解码器
尝试将8位接收的数据还原为9位格式
"""

def decode_9bit_method1(data):
    """
    方法1: 假设每2个字节编码1个9位数据
    例如: 7F FD → 合并为 9位
    """
    decoded = []
    i = 0
    while i < len(data) - 1:
        b1 = data[i]
        b2 = data[i+1]

        # 尝试不同的合并方式
        # 方案A: 高位在前
        value_a = ((b1 & 0x01) << 8) | b2

        decoded.append(value_a & 0xFF)  # 取低8位
        i += 2

    return bytes(decoded)

def decode_9bit_method2(data):
    """
    方法2: 假设bit7是第9位标志
    如果 bit7=1，则表示这是9位数据的高位
    """
    decoded = []
    for byte in data:
        # 清除bit7和bit6
        clean_byte = byte & 0x3F
        decoded.append(clean_byte)

    return bytes(decoded)

def decode_9bit_method3(data):
    """
    方法3: 观察模式 - 7F总是和其他字节成对出现
    7F FD → 尝试提取真实数据
    """
    decoded = []
    i = 0

    while i < len(data):
        if data[i] == 0x7F and i + 1 < len(data):
            # 7F 后面的字节可能是真实数据
            next_byte = data[i+1]
            # 尝试提取
            real_value = next_byte & 0x7F  # 清除最高位
            decoded.append(real_value)
            i += 2
        elif data[i] in [0xFD, 0xFE, 0xFF, 0xFB, 0xF5]:
            # 这些高位字节，尝试清除高位
            decoded.append(data[i] & 0x7F)
            i += 1
        else:
            decoded.append(data[i])
            i += 1

    return bytes(decoded)

def analyze_decoded(original, decoded, method_name):
    """分析解码结果"""
    print(f"\n{'='*70}")
    print(f"{method_name}")
    print(f"{'='*70}")
    print(f"原始长度: {len(original)} 字节")
    print(f"解码长度: {len(decoded)} 字节")

    # 查找0x3D
    count_3d = decoded.count(0x3D)
    print(f"包含 0x3D: {count_3d} 次")

    if count_3d > 0:
        print(f"\n✓ 找到0x3D帧头！")
        # 显示第一个0x3D附近的数据
        first_3d = decoded.index(0x3D)
        start = max(0, first_3d - 5)
        end = min(len(decoded), first_3d + 30)
        snippet = decoded[start:end]
        print(f"位置 {first_3d} 附近的数据:")
        print(f"  {snippet.hex(' ')}")

        # 尝试解析为BambuBus包
        if first_3d + 29 <= len(decoded):
            packet = decoded[first_3d:first_3d+29]
            print(f"\n可能的完整包 (29字节):")
            print(f"  {packet.hex(' ')}")
    else:
        # 显示前50字节
        print(f"\n前50字节: {decoded[:50].hex(' ')}")

    # 字节分布
    from collections import Counter
    counter = Counter(decoded)
    print(f"\n字节值分布 (前10个):")
    for byte_val, count in counter.most_common(10):
        print(f"  0x{byte_val:02X}: {count}次")

def main():
    import sys

    # 读取最新的原始数据文件
    import glob
    files = glob.glob("bmcu_raw_*.bin")
    if not files:
        print("未找到原始数据文件，请先运行 analyze_9bit.py")
        return

    latest_file = max(files, key=lambda x: int(x.split('_')[2].split('.')[0]))
    print(f"读取数据文件: {latest_file}")

    with open(latest_file, 'rb') as f:
        data = f.read()

    print(f"原始数据: {len(data)} 字节")
    print(f"前50字节: {data[:50].hex(' ')}")

    # 尝试不同的解码方法
    methods = [
        ("方法1: 每2字节合并", decode_9bit_method1),
        ("方法2: 清除bit7/bit6", decode_9bit_method2),
        ("方法3: 智能提取", decode_9bit_method3),
    ]

    for name, method in methods:
        try:
            decoded = method(data)
            analyze_decoded(data, decoded, name)
        except Exception as e:
            print(f"\n{name} 失败: {e}")

if __name__ == '__main__':
    main()
