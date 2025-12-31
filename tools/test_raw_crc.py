#!/usr/bin/env python3
"""测试是否原始字节能通过CRC校验"""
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

port = '/dev/ttyUSB0'
ser = serial.Serial(port, baudrate=1250000, bytesize=8, parity='E', stopbits=1, timeout=0.1)

print("收集3秒原始数据...")
raw_data = bytearray()
start = time.time()
while time.time() - start < 3:
    if ser.in_waiting > 0:
        raw_data.extend(ser.read(ser.in_waiting))
    time.sleep(0.01)

ser.close()

print(f"收到 {len(raw_data)} 字节原始数据\n")

# 尝试不同的解码方法
crc16 = CRC16()

decodings = [
    ("原始(不解码)", raw_data),
    ("清除bit7和bit6", bytearray([b & 0x3F for b in raw_data])),
    ("清除bit7", bytearray([b & 0x7F for b in raw_data])),
    ("清除bit6", bytearray([b & 0xBF for b in raw_data])),
    ("减去0xC0(如果>=0xC0)", bytearray([b - 0xC0 if b >= 0xC0 else b for b in raw_data])),
]

for name, decoded in decodings:
    print(f"\n{'='*60}")
    print(f"测试: {name}")
    print(f"{'='*60}")
    
    # 查找 0x3D 帧头
    headers = [i for i, b in enumerate(decoded) if b == 0x3D]
    print(f"找到 {len(headers)} 个 0x3D 帧头")
    
    if len(headers) == 0:
        continue
    
    # 检查前10个候选包
    valid_count = 0
    for pos in headers[:20]:
        if pos + 10 > len(decoded):
            continue
        
        # 尝试不同的包长度
        for pkt_len in [29, 60, 61, 62, 63]:
            if pos + pkt_len > len(decoded):
                continue
            
            packet = decoded[pos:pos+pkt_len]
            if len(packet) < 6:
                continue
            
            # 验证CRC16
            crc16_received = struct.unpack('<H', packet[-2:])[0]
            crc16_calc = crc16.calc(packet[:-2])
            
            if crc16_received == crc16_calc:
                print(f"  ✓ 找到有效包！位置={pos}, 长度={pkt_len}")
                print(f"    包: {packet[:20].hex(' ')}...")
                valid_count += 1
                break
    
    if valid_count == 0:
        print(f"  ✗ 未找到CRC16有效的包")
        print(f"  前20字节: {decoded[:20].hex(' ')}")

