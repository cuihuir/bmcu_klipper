# BMCU串口通信测试工具

## 📋 功能说明

这个Python脚本用于测试USB-TTL与BMCU(Bambu AMS兼容控制器)的通信，实现了BambuBus协议的基本功能。

## 🔌 硬件连接

### 方案1: USB-TTL直连 (简单但可能不稳定)
```
USB-TTL          BMCU板
TX      ───────→ RX (UART1 PA10)
RX      ←─────── TX (UART1 PA9)
GND     ───────── GND
```

### 方案2: RS485转USB (推荐)
```
RS485-USB        BMCU板
A+      ───────→ A+ (差分信号)
B-      ───────→ B- (差分信号)
GND     ───────── GND
```

**注意**：BMCU使用半双工RS485通信，如果用普通USB-TTL可能收不到数据。

## 📦 安装依赖

```bash
# 安装pyserial
pip install pyserial

# 或者使用pip3
pip3 install pyserial
```

## 🚀 使用方法

### 1. 给脚本添加执行权限
```bash
chmod +x bmcu_test.py
```

### 2. 查找串口设备
```bash
# Linux
ls /dev/ttyUSB* /dev/ttyACM*

# 可能显示：
# /dev/ttyUSB0
# /dev/ttyACM0
```

### 3. 运行测试

#### 交互式模式 (推荐新手)
```bash
python3 bmcu_test.py -p /dev/ttyUSB0
```

会显示菜单：
```
==================================================
BMCU 测试菜单
==================================================
1. 发送心跳包
2. 设备上线检测
3. 查询版本信息
4. 料仓0送料
5. 料仓1送料
6. 料仓2送料
7. 料仓3送料
8. 退料
9. 停止运动
0. 退出
==================================================
请选择 (0-9):
```

#### 快速测试模式
```bash
# 测试心跳包
python3 bmcu_test.py -p /dev/ttyUSB0 -t heartbeat

# 测试设备注册
python3 bmcu_test.py -p /dev/ttyUSB0 -t online

# 查询版本
python3 bmcu_test.py -p /dev/ttyUSB0 -t version

# 测试料仓0送料
python3 bmcu_test.py -p /dev/ttyUSB0 -t load0

# 测试退料
python3 bmcu_test.py -p /dev/ttyUSB0 -t unload
```

#### 指定AMS编号
```bash
# 如果有多个BMCU，使用-a参数指定编号 (0=A, 1=B, 2=C, 3=D)
python3 bmcu_test.py -p /dev/ttyUSB0 -a 0  # A号AMS
python3 bmcu_test.py -p /dev/ttyUSB0 -a 1  # B号AMS
```

## 📊 预期输出示例

### 成功连接时
```
✓ 串口已打开: /dev/ttyUSB0
  配置: 1250000 8E1
  AMS编号: 0

⚠ 注意: BMCU使用9位数据位，如果通信失败请使用RS485转换器

[测试] 发送心跳包...
→ 发送: 3d c0 08 b2 20 90 e4 00
← 接收: 3d e0 1d b4 05 01 00 30 30 30 30 ...
  ↳ 设备上线注册应答
     AMS编号: 0
```

### 通信失败时
```
✓ 串口已打开: /dev/ttyUSB0
  配置: 1250000 8E1
  AMS编号: 0

[测试] 发送心跳包...
→ 发送: 3d c0 08 b2 20 90 e4 00
(没有响应数据)

👉 可能原因：
1. BMCU未上电
2. 接线错误
3. 需要使用RS485转换器(BMCU是半双工)
```

## 🔧 故障排除

### 1. 权限错误
```bash
# 错误信息：Permission denied: '/dev/ttyUSB0'

# 解决方法：添加用户到dialout组
sudo usermod -a -G dialout $USER
# 然后重新登录或重启

# 临时解决：
sudo chmod 666 /dev/ttyUSB0
```

### 2. 无法打开串口
```bash
# 检查设备是否存在
ls -l /dev/ttyUSB0

# 查看是否被其他程序占用
lsof /dev/ttyUSB0

# 检查内核识别情况
dmesg | grep tty
```

### 3. 能发送但收不到数据

**原因**：BMCU使用RS485半双工通信，需要DE(方向控制)信号。

**解决方案**：
- **方案A**：使用带自动方向控制的RS485转USB模块（推荐CH340/CH341）
- **方案B**：修改BMCU固件，禁用DE控制（需要重新刷固件）
- **方案C**：使用带GPIO控制的USB-TTL，手动控制DE引脚

### 4. 数据乱码或CRC错误

检查波特率配置：
```python
# bmcu_test.py 第85行
baudrate=1250000  # 必须是这个值
```

## 📝 协议说明

### BambuBus协议特点
- 波特率: 1,250,000 bps
- 数据位: 9位 + 偶校验
- 帧头: 0x3D
- 校验: CRC8(多项式0x39) + CRC16(多项式0x1021)

### 关键命令
| 命令码 | 功能 | 说明 |
|--------|------|------|
| 0x03 | 运动控制(短) | 基本送料/退料 |
| 0x04 | 运动控制(长) | 详细状态包含湿度 |
| 0x05 | 设备注册 | AMS上线检测 |
| 0x20 | 心跳包 | 保持连接 |
| 0x0103 | 查询版本 | 获取固件版本 |

## 🧪 测试流程建议

### 第一次测试
```bash
# 1. 先测试心跳包（最简单）
python3 bmcu_test.py -p /dev/ttyUSB0 -t heartbeat

# 2. 测试设备注册
python3 bmcu_test.py -p /dev/ttyUSB0 -t online

# 3. 查询版本信息
python3 bmcu_test.py -p /dev/ttyUSB0 -t version

# 4. 确认通信正常后，测试运动
python3 bmcu_test.py -p /dev/ttyUSB0 -t load0
```

### 完整功能测试
```bash
# 使用交互模式逐项测试
python3 bmcu_test.py -p /dev/ttyUSB0

# 测试顺序：
# 1 → 心跳包
# 2 → 设备注册
# 3 → 版本查询
# 4 → 料仓0送料
# 8 → 退料
# 9 → 停止
```

## 🐛 调试技巧

### 1. 监控原始数据
使用`minicom`或`screen`监控串口原始数据：
```bash
# 监听串口 (只读)
minicom -D /dev/ttyUSB0 -b 1250000

# 或使用screen
screen /dev/ttyUSB0 1250000
```

### 2. 使用逻辑分析仪
如果有逻辑分析仪，可以抓取TX/RX信号：
- 协议：UART
- 波特率：1250000
- 数据位：9E1

### 3. 对比拓竹打印机通信
如果有拓竹打印机，可以抓取它与AMS的通信作为参考。

## 📚 参考资料

- BMCU固件源码: `BMCU370/src/BambuBus.cpp`
- 协议分析文档: 项目根目录分析文档
- 原始项目: https://github.com/karlingen/BMCU

## ⚠️ 注意事项

1. **电源要求**：确保BMCU正确供电(12V/24V)
2. **通信距离**：USB-TTL线不要超过1米
3. **电平匹配**：BMCU使用3.3V电平，确保USB-TTL兼容
4. **不要热插拔**：连接/断开时请先断电
5. **首次测试**：建议不接料丝，避免卡料

## 💡 下一步开发

如果测试成功，可以：
1. 集成到Klipper作为插件
2. 开发Web界面控制BMCU
3. 添加料丝检测和自动换料逻辑
4. 实现多BMCU级联控制
