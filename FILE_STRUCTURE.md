# BMCU Klipper 文件结构说明

## 📁 目录结构

```
bmcu_klipper/
├── README.md                  # 项目主文档
├── Makefile                   # 编译配置
├── .gitignore                 # Git忽略文件
├── PROJECT_INFO.md            # 项目统计信息
├── FILE_STRUCTURE.md          # 本文件
│
├── src/                       # C语言源代码
│   ├── bmcu_comm.c            # ⭐ 主要交互式通信工具
│   ├── test_ams_lite_init.c   # ⭐ AMS Lite初始化测试
│   ├── save_raw_stream.c      # ⭐ 原始数据保存工具
│   ├── capture_raw_realtime.c # ⭐ 实时数据监听
│   ├── bmcu_diagnose.c        # 诊断工具
│   ├── bmcu_final_solution.c  # 连续心跳测试
│   ├── bmcu_final_test.c      # 综合功能测试
│   ├── bmcu_init_test.c       # 初始化测试
│   ├── bmcu_continuous.c      # 持续通信测试
│   ├── bmcu_debug_motion.c    # 运动命令调试
│   ├── bmcu_motion_fixed.c    # 运动控制修正版
│   ├── bmcu_parity_test.c     # 奇偶校验测试
│   ├── test_raw_send.c        # 原始数据发送测试
│   ├── test_8e1_mode.c        # 8E1模式测试
│   ├── test_a1_commands.c     # A1命令测试
│   ├── test_real_a1_commands.c # 真实A1命令测试
│   └── test_init_sequence.c   # 初始化序列测试
│
├── tools/                     # Python分析工具
│   ├── analyze_9bit.py        # ⭐ 9位UART编码分析
│   ├── analyze_capture.py     # 抓包数据分类
│   ├── extract_a1_commands.py # 提取A1命令
│   ├── search_heartbeat.py    # 搜索心跳包
│   ├── bmcu_test.py           # BMCU测试脚本
│   ├── check_packet_structure.py # 包结构检查
│   ├── decode_9bit.py         # 9位解码工具
│   ├── test_smart_decode.py   # 智能解码测试
│   ├── test_raw_crc.py        # CRC测试
│   └── raw_monitor.py         # 原始数据监控
│
├── scripts/                   # Shell脚本
│   ├── capture_a1.sh          # ⭐ A1 mini抓包脚本
│   ├── test_bmcu_motion.sh    # 运动测试脚本
│   ├── test_motor_control.sh  # 电机控制测试
│   ├── check_bmcu_connection.sh # 连接检查
│   ├── quick_test.sh          # 快速测试
│   └── diagnose_receive.sh    # 接收诊断
│
├── docs/                      # 文档
│   ├── TECHNICAL_SUMMARY.md   # ⭐⭐⭐ 技术总结（核心文档）
│   ├── TODO.md                # ⭐⭐ 待办事项清单
│   ├── QUICK_START.md         # ⭐⭐ 快速开始指南
│   ├── DIAGNOSIS_LED_RED.md   # LED红灯诊断
│   ├── BMCU_MOTOR_FIX.md      # 电机问题修复
│   ├── BMCU_MOTOR_SOLVED.md   # 电机解决方案
│   ├── BMCU_TEST_README.md    # 测试说明
│   ├── QUICK_START.md         # 快速开始（旧版）
│   ├── README_BMCU_SUCCESS.md # 成功案例
│   ├── CAPTURE_GUIDE.md       # 抓包指南
│   └── BMCU_CONTROL_GUIDE.md  # 控制指南
│
└── data/                      # 数据文件
    ├── bmcu_raw.bin           # ⭐ A1 mini原始通信数据
    └── a1_capture_raw.log     # A1抓包日志
```

## 🌟 重要文件说明

### 核心文档（必读）

#### 📄 README.md
- **内容**: 项目概述、快速开始、项目状态
- **适合**: 首次了解项目的开发者
- **重要性**: ⭐⭐⭐⭐⭐

#### 📄 docs/TECHNICAL_SUMMARY.md
- **内容**: 完整技术总结，包括：
  - 协议分析
  - 已实现功能
  - 待解决问题
  - 技术细节
  - CRC算法
  - 串口配置
- **适合**: 深入开发和研究
- **重要性**: ⭐⭐⭐⭐⭐

#### 📄 docs/TODO.md
- **内容**: 详细的待办清单和开发计划
- **适合**: 贡献者和开发者
- **重要性**: ⭐⭐⭐⭐

#### 📄 docs/QUICK_START.md
- **内容**: 快速上手指南
- **适合**: 新手用户
- **重要性**: ⭐⭐⭐⭐

### 核心工具

#### ⚙️ src/bmcu_comm.c
- **功能**: 主要的交互式通信工具
- **特点**:
  - 菜单式操作
  - 接收和解析BMCU数据
  - 发送各种命令
  - CRC验证
- **代码量**: 568行
- **使用**: `./bmcu_comm`

#### ⚙️ src/test_ams_lite_init.c
- **功能**: AMS Lite设备初始化测试
- **特点**:
  - 自动发送设备类型初始化
  - 持续心跳保活
  - LED状态监控
- **使用**: `./test_ams_lite_init`

#### ⚙️ src/save_raw_stream.c
- **功能**: 保存原始二进制数据流
- **特点**:
  - 持续录制RS485通信
  - 保存为.bin文件
  - 用于后期分析
- **使用**: `./save_raw_stream /dev/ttyUSB0 10`

#### ⚙️ src/capture_raw_realtime.c
- **功能**: 实时显示通信数据
- **特点**:
  - 原始字节和解码字节对比
  - 包头识别
  - 实时输出
- **使用**: `./capture_raw_realtime`

### 分析工具

#### 🐍 tools/analyze_9bit.py
- **功能**: 分析9位UART编码
- **输出**:
  - 原始/解码数据对比
  - 第6、7位统计
  - 包类型分类
  - 设备地址识别
- **使用**: `python3 analyze_9bit.py bmcu_raw.bin`

#### 🐍 tools/analyze_capture.py
- **功能**: 抓包数据分类
- **输出**:
  - BMCU广播包计数
  - A1命令包计数
  - 包类型统计

#### 🐍 tools/extract_a1_commands.py
- **功能**: 提取A1 mini命令包
- **输出**: 完整的命令包列表

### 测试脚本

#### 📜 scripts/capture_a1.sh
- **功能**: 自动化A1 mini抓包
- **特点**:
  - 自动保存到文件
  - 分析心跳包
  - 统计结果

## 📊 使用流程

### 新手流程

1. **阅读文档**
   ```
   README.md → QUICK_START.md → TECHNICAL_SUMMARY.md
   ```

2. **编译测试**
   ```bash
   make
   ./bmcu_comm
   ```

3. **查看问题**
   ```
   docs/DIAGNOSIS_LED_RED.md
   ```

### 开发流程

1. **了解项目**
   ```
   TECHNICAL_SUMMARY.md → TODO.md
   ```

2. **选择任务**
   ```
   docs/TODO.md (选择一个待办项)
   ```

3. **开发测试**
   ```bash
   # 修改代码
   make
   ./your_tool
   ```

4. **提交贡献**
   ```bash
   git add .
   git commit -m "描述"
   git push
   ```

### 调试流程

1. **抓取数据**
   ```bash
   ./save_raw_stream /dev/ttyUSB0 10
   ```

2. **分析数据**
   ```bash
   python3 tools/analyze_9bit.py bmcu_raw.bin
   ```

3. **测试修改**
   ```bash
   # 修改代码
   make
   ./test_tool
   ```

## 🔧 编译说明

### 编译单个工具
```bash
gcc -o bmcu_comm src/bmcu_comm.c -Wall
```

### 编译所有工具
```bash
make
```

### 清理
```bash
make clean
```

## 📝 文档层次

```
Level 1: README.md
         ├─ 项目概述
         ├─ 快速开始
         └─ 当前状态

Level 2: QUICK_START.md
         ├─ 详细安装步骤
         ├─ 基础测试
         └─ 常见问题

Level 3: TECHNICAL_SUMMARY.md
         ├─ 完整技术分析
         ├─ 协议详解
         ├─ 实现细节
         └─ 下一步计划

Level 4: TODO.md
         ├─ 待办清单
         ├─ 优先级
         └─ 里程碑

Level 5: 其他专题文档
         ├─ DIAGNOSIS_LED_RED.md
         ├─ BMCU_MOTOR_FIX.md
         └─ ...
```

## 🎯 关键路径

### 想快速上手？
```
README.md → QUICK_START.md → bmcu_comm
```

### 想深入了解？
```
TECHNICAL_SUMMARY.md → 源代码 → BMCU370源码
```

### 想贡献代码？
```
TODO.md → 选择任务 → 开发 → Pull Request
```

### 遇到问题？
```
QUICK_START.md常见问题 → DIAGNOSIS_LED_RED.md → GitHub Issues
```

---

**提示**: ⭐ 越多表示越重要，建议优先阅读。

**最后更新**: 2024-12-31
