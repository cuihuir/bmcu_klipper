#!/usr/bin/env python3
"""分析BMCU数据包结构"""
import serial
import struct
import time

class CRC8:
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

def check_packet_at_offset(data, raw_data, offset, crc8, crc16):
    """检查指定偏移处的数据包"""
    if offset + 10 > len(data):
        return None
        
    # 检查帧头
    if data[offset] != 0x3D:
        return None
    
    # 判断包类型
    is_short = (raw_data[offset + 1] & 0x80) != 0
    
    # 获取长度
    if is_short:
        packet_len = data[offset + 2]
    else:
        if offset + 4 > len(data):
            return None
        packet_len = struct.unpack('<H', data[offset+2:offset+4])[0]
    
    # 长度合理性检查
    if packet_len > 200 or packet_len < 6:
        return None
    
    # 检查是否有完整包
    if offset + packet_len > len(data):
        return None
    
    packet = data[offset:offset+packet_len]
    
    # 验证CRC16
    crc16_received = struct.unpack('<H', packet[-2:])[0]
    crc16_calc = crc16.calc(packet[:-2])
    crc16_ok = (crc16_received == crc16_calc)
    
    # 验证CRC8(如果是短包)
    crc8_ok = None
    if is_short:
        crc8_pos = 3
        crc8_calc = crc8.calc(packet[0:3])
        crc8_received = packet[3]
        crc8_ok = (crc8_received == crc8_calc)
    
    return {
        'offset': offset,
        'length': packet_len,
        'is_short': is_short,
        'packet': packet,
        'crc16_ok': crc16_ok,
        'crc16_received': crc16_received,
        'crc16_calc': crc16_calc,
        'crc8_ok': crc8_ok,
    }

port = '/dev/ttyUSB0'
ser = serial.Serial(port, baudrate=1250000, bytesize=8, parity='E', stopbits=1, timeout=0.1)

print("收集5秒数据...")
raw_data = bytearray()
start = time.time()
while time.time() - start < 5:
    if ser.in_waiting > 0:
        raw_data.extend(ser.read(ser.in_waiting))
    time.sleep(0.01)

ser.close()

# 解码
decoded_data = bytearray([b & 0x3F for b in raw_data])

print(f"收到 {len(raw_data)} 字节，解码后 {len(decoded_data)} 字节")
print(f"前100字节(解码): {decoded_data[:100].hex(' ')}")
print(f"前100字节(原始): {raw_data[:100].hex(' ')}\n")

# 查找所有0x3D位置
crc8 = CRC8()
crc16 = CRC16()

header_positions = [i for i, b in enumerate(decoded_data) if b == 0x3D]
print(f"找到 {len(header_positions)} 个 0x3D 帧头候选\n")

# 检查前50个候选位置
valid_packets = []
for pos in header_positions[:50]:
    result = check_packet_at_offset(decoded_data, raw_data, pos, crc8, crc16)
    if result and result['crc16_ok']:
        valid_packets.append(result)
        print(f"✓ 找到有效包！偏移={pos}, 长度={result['length']}, CRC16通过")
        print(f"  包: {result['packet'].hex(' ')}\n")

if not valid_packets:
    print("❌ 未找到CRC16有效的包，显示前10个候选包的详情:\n")
    for pos in header_positions[:10]:
        result = check_packet_at_offset(decoded_data, raw_data, pos, crc8, crc16)
        if result:
            print(f"偏移{pos}: 长度={result['length']}, {'短包' if result['is_short'] else '长包'}")
            print(f"  CRC16: 接收={result['crc16_received']:04X}, 计算={result['crc16_calc']:04X}")
            if result['crc8_ok'] is not None:
                print(f"  CRC8: {'通过' if result['crc8_ok'] else '失败'}")
            print(f"  前20字节: {result['packet'][:20].hex(' ')}")
            print()

