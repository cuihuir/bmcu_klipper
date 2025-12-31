#!/bin/bash
# GitHub快速发布脚本

echo "╔════════════════════════════════════════╗"
echo "║  BMCU Klipper - GitHub 发布向导       ║"
echo "╚════════════════════════════════════════╝"
echo ""

# 检查是否已经有remote
if git remote get-url origin &>/dev/null; then
    echo "✓ 已配置远程仓库:"
    git remote get-url origin
    echo ""
    read -p "是否要推送到现有远程仓库? (y/n): " confirm
    if [[ $confirm == [yY] ]]; then
        git push -u origin main || git push -u origin master
        echo ""
        echo "✅ 推送完成！"
        exit 0
    else
        echo "取消推送"
        exit 0
    fi
fi

echo "请输入你的GitHub用户名:"
read -r username

if [ -z "$username" ]; then
    echo "❌ 用户名不能为空"
    exit 1
fi

echo ""
echo "仓库信息:"
echo "  用户名: $username"
echo "  仓库名: bmcu_klipper"
echo "  地址: https://github.com/$username/bmcu_klipper.git"
echo ""

read -p "确认无误? (y/n): " confirm

if [[ $confirm != [yY] ]]; then
    echo "取消发布"
    exit 0
fi

echo ""
echo "════════════════════════════════════════"
echo "下一步操作:"
echo "════════════════════════════════════════"
echo ""
echo "1️⃣  在浏览器中访问: https://github.com/new"
echo ""
echo "2️⃣  填写以下信息:"
echo "   Repository name: bmcu_klipper"
echo "   Description: Open-source integration of Bambu Lab BMCU with Klipper"
echo "   选择: Public"
echo "   ❌ 不要勾选 'Initialize this repository with a README'"
echo ""
echo "3️⃣  点击 'Create repository'"
echo ""
read -p "已完成上述步骤? 按Enter继续..." wait

echo ""
echo "正在配置远程仓库..."
git remote add origin "https://github.com/$username/bmcu_klipper.git"

echo "正在推送代码..."
git branch -M main
git push -u origin main

if [ $? -eq 0 ]; then
    echo ""
    echo "╔════════════════════════════════════════╗"
    echo "║  ✅ 发布成功！                        ║"
    echo "╚════════════════════════════════════════╝"
    echo ""
    echo "🎉 你的项目已发布到:"
    echo "   https://github.com/$username/bmcu_klipper"
    echo ""
    echo "📋 下一步建议:"
    echo "   1. 添加许可证 (推荐GPL-3.0)"
    echo "   2. 添加Topics标签"
    echo "   3. 创建第一个Release"
    echo "   4. 启用Issues和Discussions"
    echo ""
    echo "详见: GITHUB_PUBLISH_GUIDE.md"
    echo ""
else
    echo ""
    echo "❌ 推送失败"
    echo ""
    echo "可能的原因:"
    echo "  1. GitHub仓库未创建"
    echo "  2. 仓库名不正确"
    echo "  3. 需要认证（使用token或SSH key）"
    echo ""
    echo "解决方法:"
    echo "  1. 确认已在GitHub创建仓库"
    echo "  2. 使用GitHub Personal Access Token认证"
    echo "  3. 或配置SSH key"
    echo ""
    echo "详见: GITHUB_PUBLISH_GUIDE.md"
fi
