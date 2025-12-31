#!/bin/bash
# BMCU快速测试脚本

PORT=${1:-/dev/ttyUSB0}
WAIT=10

echo "======================================"
echo "BMCU 快速测试流程"
echo "======================================"
echo "串口: $PORT"
echo "等待时间: ${WAIT}秒"
echo ""

# 检查脚本是否存在
if [ ! -f "bmcu_test.py" ]; then
    echo "错误: 找不到 bmcu_test.py"
    echo "请在项目目录下运行此脚本"
    exit 1
fi

# 测试1: 设备注册
echo -e "\n[测试 1/3] 设备上线注册..."
echo "按 Enter 继续，Ctrl+C 退出"
read
./bmcu_test.py -p $PORT -t online -w $WAIT

# 测试2: 心跳包
echo -e "\n[测试 2/3] 心跳包..."
echo "按 Enter 继续，Ctrl+C 退出"
read
./bmcu_test.py -p $PORT -t heartbeat -w $WAIT

# 测试3: 版本查询
echo -e "\n[测试 3/3] 查询版本..."
echo "按 Enter 继续，Ctrl+C 退出"
read
./bmcu_test.py -p $PORT -t version -w $WAIT

echo ""
echo "======================================"
echo "测试完成！"
echo "======================================"
echo ""
echo "如果都收到响应，说明通信正常！"
echo "下一步可以测试运动控制："
echo "  ./bmcu_test.py -p $PORT -t load0 -w 10"
echo ""
echo "或进入交互模式："
echo "  ./bmcu_test.py -p $PORT"
echo ""
