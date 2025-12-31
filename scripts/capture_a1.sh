#!/bin/bash
# 自动抓取A1 mini命令并保存到文件

PORT=${1:-/dev/ttyUSB0}
DURATION=${2:-30}
OUTPUT_FILE="a1mini_capture_$(date +%Y%m%d_%H%M%S).log"

echo "╔════════════════════════════════════════╗"
echo "║  A1 mini命令抓包工具                   ║"
echo "╚════════════════════════════════════════╝"
echo ""
echo "配置:"
echo "  串口: $PORT"
echo "  时长: ${DURATION}秒"
echo "  输出: $OUTPUT_FILE"
echo ""
echo "操作步骤:"
echo "  1. 确保BMCU插在A1 mini上（LED绿色）"
echo "  2. 确保USB-485并联到RS485总线"
echo "  3. 等待${DURATION}秒自动完成"
echo ""
echo "按Enter开始，或Ctrl+C取消..."
read

echo "开始抓包..."
echo ""

# 运行抓包程序，设置超时
timeout ${DURATION}s ./capture_a1_commands $PORT | tee "$OUTPUT_FILE"

echo ""
echo "╔════════════════════════════════════════╗"
echo "║  抓包完成！                            ║"
echo "╚════════════════════════════════════════╝"
echo ""
echo "结果已保存到: $OUTPUT_FILE"
echo ""

# 分析结果
echo "快速分析:"
SHORT_PACKETS=$(grep "★" "$OUTPUT_FILE" | wc -l)
echo "  找到 $SHORT_PACKETS 个短包（可能是A1 mini命令）"

HEARTBEATS=$(grep "心跳包" "$OUTPUT_FILE" | wc -l)
if [ $HEARTBEATS -gt 0 ]; then
    echo "  ✓ 找到 $HEARTBEATS 个心跳包！"
    echo ""
    echo "心跳包示例:"
    grep "心跳包" "$OUTPUT_FILE" | head -3
    echo ""
    echo "🎉 太好了！我们抓到A1 mini的心跳包了！"
    echo "   请把完整的 $OUTPUT_FILE 文件内容发给我。"
else
    echo "  ⚠ 没有发现心跳包"
    echo ""
    echo "建议:"
    echo "  1. 重新插拔BMCU（从A1 mini拔出再插回）"
    echo "  2. 再运行一次: $0 $PORT 30"
    echo "  3. 或者把 $OUTPUT_FILE 内容发给我，我看看有什么"
fi

echo ""
echo "查看完整结果: cat $OUTPUT_FILE"
