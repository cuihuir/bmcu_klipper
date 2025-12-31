# BMCU Klipper 快速开始指南

## 📋 前置要求

### 硬件
- ✓ BMCU控制板（AMS或AMS Lite）
- ✓ USB-RS485转换器
- ✓ 跳线/杜邦线
- ⚠️ (可选) Arduino Mega 或逻辑分析仪

### 软件
- Linux系统（推荐Ubuntu 20.04+）
- GCC编译器
- Python 3.7+
- Git

### 连接说明

**BMCU引脚**:
```
RS485 A  ──→  USB-RS485转换器 A
RS485 B  ──→  USB-RS485转换器 B
GND      ──→  USB-RS485转换器 GND
VCC      ──→  12V电源
```

**检查设备**:
```bash
ls -l /dev/ttyUSB*
# 应该看到 /dev/ttyUSB0（或类似设备）
```

---

## 🚀 快速安装

### 1. 进入项目目录
```bash
cd bmcu_klipper
```

### 2. 编译工具
```bash
cd src

# 编译主要工具
gcc -o bmcu_comm bmcu_comm.c -Wall
gcc -o test_ams_lite_init test_ams_lite_init.c -Wall
gcc -o save_raw_stream save_raw_stream.c -Wall

# 验证编译
ls -lh bmcu_comm test_ams_lite_init
```

### 3. 测试连接
```bash
# 测试是否能接收BMCU数据
./bmcu_comm

# 应该能看到菜单和BMCU广播数据
```

---

## 🔍 基础测试

### 测试1: 验证接收

```bash
./bmcu_comm
# 选择选项 1 (接收数据)
# 应该看到: ✓ 有效包 CRC16:OK
```

### 测试2: 尝试发送心跳

```bash
./test_ams_lite_init
# 观察BMCU LED
# 当前会失败（已知问题）
```

---

## 🔧 常见问题

### 找不到 /dev/ttyUSB0
```bash
ls -l /dev/tty*
# 可能是 ttyUSB1 等
```

### 权限不足
```bash
sudo usermod -a -G dialout $USER
# 注销重新登录
```

### LED一直红色
这是已知问题，参见 TODO.md 的硬件方案。

---

## 📖 进一步学习

- [技术总结](TECHNICAL_SUMMARY.md)
- [待办清单](TODO.md)
- BMCU370源码

---

**最后更新**: 2024-12-31
