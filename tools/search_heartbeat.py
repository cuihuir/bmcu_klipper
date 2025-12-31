#!/usr/bin/env python3
"""
搜索心跳包模式
根据BMCU370源码，心跳包应该包含 0x20 字段
"""
import re

def search_heartbeat_patterns():
    """搜索可能的心跳包"""
    with open('a1_capture_raw.log', 'r') as f:
        content = f.read()

    # 提取所有RAW行
    raw_pattern = r'RAW\(\s*(\d+)字节\): ((?:[0-9A-F]{2}\s*)+)'
    matches = re.findall(raw_pattern, content)

    # 收集所有原始字节
    all_raw = []
    for _, hex_data in matches:
        bytes_list = [int(b, 16) for b in hex_data.strip().split()]
        all_raw.extend(bytes_list)

    # 解码
    all_decoded = [b & 0x3F for b in all_raw]

    print(f"总字节数: RAW={len(all_raw)}, DECODED={len(all_decoded)}\n")

    # 搜索模式: 3D ?? 08 ?? 20 (8字节短包，第5字节=0x20)
    print("搜索心跳包特征: 3D ?? 08 ?? 20")
    print("="*70)

    found = []
    for i in range(len(all_decoded) - 7):
        if (all_decoded[i] == 0x3D and
            all_decoded[i+2] == 0x08 and
            all_decoded[i+4] == 0x20):

            # 找到可能的心跳包
            packet_decoded = all_decoded[i:i+8]
            packet_raw = all_raw[i:i+8]

            found.append({
                'offset': i,
                'raw': packet_raw,
                'decoded': packet_decoded
            })

    print(f"\n找到 {len(found)} 个疑似心跳包\n")

    if found:
        # 按第2字节分组
        by_second_byte = {}
        for pkt in found:
            sb = pkt['raw'][1]
            if sb not in by_second_byte:
                by_second_byte[sb] = []
            by_second_byte[sb].append(pkt)

        for sb, packets in sorted(by_second_byte.items()):
            print(f"\n类型: 3D {sb:02X} 08 ...  ({len(packets)} 个)")
            print("-"*70)

            # 显示前3个例子
            for pkt in packets[:3]:
                print(f"RAW: {' '.join(f'{b:02X}' for b in pkt['raw'])}")
                print(f"DEC: {' '.join(f'{b:02X}' for b in pkt['decoded'])}")
                print()

            if len(packets) > 3:
                print(f"... (还有 {len(packets)-3} 个)\n")

    # 统计：哪些是A1发送的（第2字节低位）
    print("\n" + "="*70)
    print("分析：")
    print("  - 3D C0 08 ... : BMCU心跳响应 (第2字节高位=1)")
    print("  - 3D 00 08 ... : A1 mini心跳命令? (第2字节高位=0)")
    print("  - 3D 40 08 ... : 其他变体")

if __name__ == '__main__':
    search_heartbeat_patterns()
