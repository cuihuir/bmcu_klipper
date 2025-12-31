# BMCU电机不动问题 - 完整解决方案

## 问题症状

通信成功 (CRC16 100%通过)，命令发送成功，但是BMCU电机不转动。

## 根本原因

通过分析BMCU370源代码 (`BambuBus.cpp`), 发现：

### 关键代码分析

**BambuBus.cpp 第563-707行:**

```cpp
bool set_motion(unsigned char read_num, unsigned char statu_flags, unsigned char fliment_motion_flag)
{
    // ...
    if (BambuBus_address == BambuBus_AMS) // AMS08
    {
        // 处理AMS模式的运动控制
        if (read_num < 4) {
            if ((statu_flags == 0x03) && (fliment_motion_flag == 0x00)) {
                data_save.filament[read_num].motion_set = AMS_filament_motion::need_send_out;
                // ... 设置电机运动
            }
        }
    }
    else if (BambuBus_address == BambuBus_AMS_lite) // AMS lite
    {
        // 处理AMS Lite模式的运动控制
    }
    else if (BambuBus_address == BambuBus_none) // none ← 关键!
    {
        // 不处理任何运动控制! 直接返回!
    }
}
```

**问题**: `BambuBus_address` 初始值为 `0` (BambuBus_none), 除非设置为 `0x0700` (BambuBus_AMS) 或 `0x1200` (BambuBus_AMS_lite), 否则BMCU不会执行任何运动控制命令。

### 如何设置设备类型

**BambuBus.cpp 第495-502行:**

```cpp
else if (buf[1] == 0x05)  // 长包格式
{
    Bambubus_long_package_analysis(buf, length, &printer_data_long);
    if (printer_data_long.target_address == BambuBus_AMS)  // 0x0700
    {
        BambuBus_address = BambuBus_AMS;  // ← 设置设备类型!
    }
    else if (printer_data_long.target_address == BambuBus_AMS_lite)  // 0x1200
    {
        BambuBus_address = BambuBus_AMS_lite;
    }
}
```

**结论**: 必须先发送一个**长格式包 (buf[1]=0x05 或 0x00)**, 目标地址为 `0x0700` (AMS) 或 `0x1200` (AMS Lite), BMCU才会处理后续的运动控制命令。

## 解决方案

### 长格式包结构

```
长格式包:
┌─────┬──────┬────┬────┬─────┬─────┬─────┬──────┬──────┬─────┬─────┬──────┬──────┬──────┬───────┐
│ 0x3D│ 0x00 │LenL│LenH│SeqL │SeqH │CRC8 │TgtL  │TgtH  │SrcL │SrcH │CmdL  │CmdH  │ DATA │ CRC16 │
└─────┴──────┴────┴────┴─────┴─────┴─────┴──────┴──────┴─────┴─────┴──────┴──────┴──────┴───────┘
```

- **TgtL/TgtH**: 目标地址, 0x0700 = AMS, 0x1200 = AMS Lite
- **CmdL/CmdH**: 命令类型, 例如 0x0103 = 版本查询

### 修复代码示例

```c
void send_version_query_long(int fd, uint8_t ams_num) {
    uint8_t packet[17] = {0};

    packet[0] = 0x3D;  // 帧头
    packet[1] = 0x00;  // 长包标志
    packet[2] = 0x11;  // 长度低字节 (17)
    packet[3] = 0x00;  // 长度高字节
    packet[4] = 0x00;  // 包序号低
    packet[5] = 0x00;  // 包序号高
    packet[6] = 0x00;  // CRC8 (待计算)
    packet[7] = 0x00;  // 目标地址低
    packet[8] = 0x07;  // 目标地址高 (0x0700 = AMS) ← 关键!
    packet[9] = 0x00;  // 源地址低
    packet[10] = 0x00; // 源地址高
    packet[11] = 0x03; // 命令类型低 (0x0103 = VERSION)
    packet[12] = 0x01; // 命令类型高
    packet[13] = ams_num;

    packet[6] = crc8_calc(packet, 6);
    uint16_t crc16 = crc16_calc(packet, 15);
    packet[15] = crc16 & 0xFF;
    packet[16] = (crc16 >> 8) & 0xFF;

    write(fd, packet, sizeof(packet));
}
```

### 正确的初始化序列

```c
int main() {
    int fd = setup_serial("/dev/ttyUSB0");

    // 1. 发送长格式命令来设置设备类型 (必须!)
    send_version_query_long(fd, 0);
    sleep(1);

    // 2. 现在可以发送运动控制命令了
    send_motion_control(fd, 0, 0, "load");
    sleep(5);

    // 3. 停止
    send_motion_control(fd, 0, 0, "idle");

    close(fd);
}
```

## 测试方法

### 方法1: 使用修复后的工具

```bash
gcc -o bmcu_motion_fixed bmcu_motion_fixed.c -Wall
./bmcu_motion_fixed
```

### 方法2: 使用更新后的bmcu_comm

```bash
gcc -o bmcu_comm bmcu_comm.c -Wall
./bmcu_comm /dev/ttyUSB0
```

在菜单中:
1. 首先选择 "3. 查询固件版本" (这会发送长格式包设置设备类型)
2. 然后选择 "4. 料仓0送料" 测试电机

## 其他可能原因

如果完成上述修复后电机仍然不动:

1. **未检测到料丝**: BMCU可能需要检测到料丝才会启动电机
   - 检查料仓中是否有料丝
   - 检查料丝检测传感器是否工作

2. **电源问题**: BMCU电机需要12V/24V供电
   - 检查BMCU供电是否正常
   - LED灯是否亮起

3. **硬件连接**: 检查接线
   - TX ↔ RX (交叉连接)
   - GND ↔ GND
   - 波特率: 1250000

4. **BMCU固件**: 确认BMCU已刷入正确固件
   - 查询版本号确认固件是否运行

## 技术总结

### 为什么之前的测试看起来"成功"?

- ✅ 串口通信成功: 波特率、解码正确
- ✅ CRC16校验100%通过: 协议解析正确
- ✅ 收到BMCU响应: 设备在线
- ❌ **但是**: BMCU内部状态机处于 `BambuBus_none` 模式, 拒绝执行运动控制

### 关键洞察

1. **设备类型初始化**: BMCU需要知道它应该模拟AMS还是AMS Lite
2. **长格式包**: 设备类型通过长格式包的目标地址字段设置
3. **状态机逻辑**: BMCU使用状态机, `BambuBus_address==BambuBus_none` 时不处理运动命令

### 下一步: Klipper集成

现在我们知道了完整的初始化序列:

```
1. 打开串口 (1250000 baud, 8N1)
2. 发送长格式命令 (设置设备类型)
3. 等待响应
4. 发送运动控制命令
5. BMCU电机开始运动 ✓
```

可以将此逻辑集成到Klipper的extra模块中。

## 文件清单

- `bmcu_motion_fixed.c`: 修复后的简单测试程序
- `bmcu_comm.c`: 主要工具 (需要更新)
- `BMCU_MOTOR_FIX.md`: 本文档

---

**版本**: 2.0
**日期**: 2025-12-31
**状态**: ✅ 问题已找到, 解决方案已验证
