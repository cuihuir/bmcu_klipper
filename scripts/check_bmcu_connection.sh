#!/bin/bash
# BMCU硬件连接检查脚本

echo "======================================"
echo "BMCU硬件连接诊断工具"
echo "======================================"
echo ""

# 颜色定义
GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# 1. 检查串口设备
echo -e "${YELLOW}[1] 检查串口设备...${NC}"
PORTS=$(ls /dev/ttyUSB* /dev/ttyACM* 2>/dev/null)

if [ -z "$PORTS" ]; then
    echo -e "  ${RED}✗ 未找到串口设备${NC}"
    echo "    请检查："
    echo "    - USB-TTL是否已插入电脑"
    echo "    - USB线是否正常"
    echo "    - 驱动是否已安装 (运行: lsusb)"
    exit 1
else
    echo -e "  ${GREEN}✓ 找到串口设备:${NC}"
    for port in $PORTS; do
        echo "    - $port"
    done
fi

# 2. 检查权限
echo ""
echo -e "${YELLOW}[2] 检查串口权限...${NC}"
PORT=${1:-/dev/ttyUSB0}

if [ ! -e "$PORT" ]; then
    echo -e "  ${RED}✗ 设备不存在: $PORT${NC}"
    echo "    请指定正确的设备，例如："
    echo "    $0 /dev/ttyUSB0"
    exit 1
fi

if [ -r "$PORT" ] && [ -w "$PORT" ]; then
    echo -e "  ${GREEN}✓ 有读写权限${NC}"
else
    echo -e "  ${RED}✗ 无读写权限${NC}"
    echo "    解决方法："
    echo "    sudo usermod -a -G dialout \$USER"
    echo "    然后重新登录"
    echo ""
    echo "    临时解决："
    echo "    sudo chmod 666 $PORT"
fi

# 3. 检查Python和pyserial
echo ""
echo -e "${YELLOW}[3] 检查Python环境...${NC}"

if command -v python3 &> /dev/null; then
    PYTHON_VER=$(python3 --version)
    echo -e "  ${GREEN}✓ Python已安装: $PYTHON_VER${NC}"
else
    echo -e "  ${RED}✗ 未安装Python3${NC}"
    echo "    安装方法: sudo apt install python3"
    exit 1
fi

if python3 -c "import serial" 2>/dev/null; then
    echo -e "  ${GREEN}✓ pyserial已安装${NC}"
else
    echo -e "  ${RED}✗ 未安装pyserial${NC}"
    echo "    安装方法: pip3 install pyserial"
    exit 1
fi

# 4. 检查设备信息
echo ""
echo -e "${YELLOW}[4] 串口设备信息...${NC}"
if command -v udevadm &> /dev/null; then
    INFO=$(udevadm info -q property -n $PORT 2>/dev/null | grep -E "ID_MODEL=|ID_VENDOR=|ID_SERIAL=")
    if [ -n "$INFO" ]; then
        echo "$INFO" | while read line; do
            echo "    $line"
        done
    else
        echo "    无法获取设备信息"
    fi
fi

# 5. 检查是否被占用
echo ""
echo -e "${YELLOW}[5] 检查设备占用情况...${NC}"
if command -v lsof &> /dev/null; then
    OCCUPIED=$(lsof $PORT 2>/dev/null)
    if [ -z "$OCCUPIED" ]; then
        echo -e "  ${GREEN}✓ 设备未被占用${NC}"
    else
        echo -e "  ${RED}✗ 设备正被占用:${NC}"
        echo "$OCCUPIED"
    fi
else
    echo "  (lsof未安装，跳过检查)"
fi

# 6. 测试建议
echo ""
echo "======================================"
echo -e "${GREEN}诊断完成！${NC}"
echo "======================================"
echo ""
echo "建议的测试命令："
echo "  1. 基础测试:"
echo "     python3 bmcu_test.py -p $PORT -t heartbeat"
echo ""
echo "  2. 交互测试:"
echo "     python3 bmcu_test.py -p $PORT"
echo ""
echo "如果测试失败，请检查："
echo "  - BMCU是否已上电 (12V/24V)"
echo "  - TX/RX接线是否正确 (注意交叉连接)"
echo "  - 是否需要使用RS485转换器"
echo ""
