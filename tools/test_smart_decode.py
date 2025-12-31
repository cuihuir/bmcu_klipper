#!/usr/bin/env python3
"""尝试智能解码 - 区分地址字节和数据字节"""
import serial
import struct
import time

class CRC16:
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

def smart_decode(raw_data):
    """智能解码：0xFx字节解码为&0x3F，0x7x字节解码为&0x7F，其他保持"""
    decoded = bytearray()
    for b in raw_data:
        if b >= 0xF0:  # 0xFx - address/control frame
            decoded.append(b & 0x3F)
        elif b >= 0x70:  # 0x7x - data frame
            decoded.append(b & 0x7F)
        else:
            decoded.append(b)
    return decoded

port = '/dev/ttyUSB0'
ser = serial.Serial(port, baudrate=1250000, bytesize=8, parity='E', stopbits=1, timeout=0.1)

print("收集3秒数据...")
raw_data = bytearray()
start = time.time()
while time.time() - start < 3:
    if ser.in_waiting > 0:
        raw_data.extend(ser.read(ser.in_waiting))
    time.sleep(0.01)

ser.close()

print(f"收到 {len(raw_data)} 字节\n")

# 测试不同的解码方法
decodings = [
    ("方法1: 全部&0x3F", bytearray([b & 0x3F for b in raw_data])),
    ("方法2: 智能解码", smart_decode(raw_data)),
    ("方法3: 全部&0x7F", bytearray([b & 0x7F for b in raw_data])),
]

crc16 = CRC16()

for name, decoded in decodings:
    print(f"\n{'='*60}")
    print(f"{name}")
    print(f"{'='*60}")
    
    headers = [i for i, b in enumerate(decoded) if b == 0x3D]
    print(f"找到 {len(headers)} 个 0x3D 帧头")
    
    if len(headers) == 0:
        print(f"  前20字节: {decoded[:20].hex(' ')}")
        continue
    
    # 检查前20个候选包
    valid_count = 0
    for pos in headers[:20]:
        if pos + 65 > len(decoded):
            continue
        
        # 尝试29字节包(心跳) 和 60-63字节包(常见)
        for pkt_len in [29, 60, 61, 62, 63]:
            if pos + pkt_len > len(decoded):
                continue
            
            packet = decoded[pos:pos+pkt_len]
            
            # 验证CRC16
            crc16_received = struct.unpack('<H', packet[-2:])[0]
            crc16_calc = crc16.calc(packet[:-2])
            
            if crc16_received == crc16_calc:
                print(f"  ✓✓✓ 找到CRC16有效的包！位置={pos}, 长度={pkt_len}")
                print(f"      包内容: {packet.hex(' ')}")
                valid_count += 1
                break
    
    if valid_count > 0:
        print(f"\n  >>> 成功！找到 {valid_count} 个有效包！<<<")
    else:
        print(f"  ✗ 未找到有效包")
        print(f"  前30字节: {decoded[:30].hex(' ')}")

