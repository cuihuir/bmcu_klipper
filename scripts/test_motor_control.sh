#!/bin/bash
# BMCU电机测试 - 完整版本
# 使用修复后的bmcu_comm工具

PORT=${1:-/dev/ttyUSB0}

echo "╔════════════════════════════════════════╗"
echo "║    BMCU电机控制测试 - 修复版本        ║"
echo "╚════════════════════════════════════════╝"
echo ""
echo "串口: $PORT"
echo ""
echo "⚠ 重要说明:"
echo "  修复内容: 现在会自动发送长格式命令设置设备类型"
echo "  这是电机能够运动的关键步骤!"
echo ""
read -p "按Enter开始测试，Ctrl+C取消..."

# 确保bmcu_comm已编译
if [ ! -f "./bmcu_comm" ]; then
    echo "编译bmcu_comm..."
    gcc -o bmcu_comm bmcu_comm.c -Wall
    if [ $? -ne 0 ]; then
        echo "✗ 编译失败"
        exit 1
    fi
fi

echo ""
echo "════════════════════════════════════════"
echo "测试1: 使用bmcu_comm交互式菜单"
echo "════════════════════════════════════════"
echo ""
echo "启动交互式菜单..."
echo "初始化时会自动设置设备类型(AMS 0x0700)"
echo ""
echo "测试步骤:"
echo "  1. 等待初始化完成"
echo "  2. 按 '4' 测试料仓0送料"
echo "  3. 观察BMCU电机是否转动"
echo "  4. 按 '9' 停止运动"
echo "  5. 按 '0' 退出"
echo ""
read -p "准备好了吗? 按Enter启动..."

./bmcu_comm $PORT

echo ""
echo "╔════════════════════════════════════════╗"
echo "║  测试完成                              ║"
echo "╚════════════════════════════════════════╝"
echo ""
echo "电机是否转动了?"
echo ""
echo "如果电机没有动作，可能原因:"
echo "  1. 料仓中没有料丝 (BMCU可能需要检测到料丝)"
echo "  2. BMCU供电未连接 (检查12V/24V电源)"
echo "  3. 硬件接线问题 (TX/RX是否交叉, GND是否连接)"
echo "  4. 电机驱动问题 (检查电机连接)"
echo ""
echo "调试建议:"
echo "  - 查看LED灯: 如果BMCU有LED, 观察是否有变化"
echo "  - 听电机声音: 即使没有料丝, 电机也应该有动静"
echo "  - 手摸电机: 感觉是否有震动"
echo ""
echo "查看详细解决方案: cat BMCU_MOTOR_FIX.md"
echo ""
