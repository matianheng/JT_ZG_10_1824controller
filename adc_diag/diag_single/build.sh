#!/bin/zsh
# diag_single 构建：ADC 使能脚台架单脚试测版（2026-12-05）
#
# 用法：在本目录执行  ./build.sh 步号
#   ./build.sh 0     基线：不置高任何脚，行为同屏蔽版 e2（先刷这版确认
#                    录 CAN 的链路通、矩阵全 4095/7，再逐脚试）
#   ./build.sh 27    试测步 27 = PD2（Tier 1 第一个）
#   ./build.sh 39    试测步 39 = PE0（Tier 1 第二组第一个）
# 候选与顺序见 README.md 与 ../../enable_pin_single_trial_sheet.md。
# 阀脚步号（11/16/17/18/24/26/33/36/43）与越界步号会被 main.c 的
# 编译期 #error 拦截，编不过。
#
# 有 arm-none-eabi-gcc 时：CMake 交叉编译 + 填充至 189551 字节，
# 产物 build/dl1824.bin，并复制一份带步号/脚名的
# build/dl1824_trial_stepNN_脚名.bin，刷哪脚看文件名就不会混。
# 无交叉工具链时（本机）：只做宿主 cc 严格语法检查，不产生可刷 bin。
#
# ⚠️ 本版绝不上车：台架输出空载（J2 阀线圈全拔）专用，红线见 README.md。
set -e

STEP="${1:-0}"
case "$STEP" in
    0)  PIN="all_low_baseline" ;;
    99) PIN="auto_cycle_all_nonvalve" ;;
    23) PIN="PC9"  ;;
    25) PIN="PC14" ;;
    27) PIN="PD2"  ;;
    28) PIN="PD3"  ;;
    29) PIN="PD4"  ;;
    30) PIN="PD5"  ;;
    31) PIN="PD6"  ;;
    32) PIN="PD7"  ;;
    34) PIN="PD11" ;;
    35) PIN="PD12" ;;
    37) PIN="PD14" ;;
    38) PIN="PD15" ;;
    39) PIN="PE0"  ;;
    40) PIN="PE1"  ;;
    41) PIN="PE2"  ;;
    42) PIN="PE3"  ;;
    44) PIN="PE7"  ;;
    45) PIN="PE15" ;;
    *)
        PIN="step${STEP}"
        echo "警告：步号 $STEP 不在候选表（Tier 1/2 共 18 脚）里。"
        echo "      若是阀脚或越界，编译会被 #error 拦截；其余步号请先确认"
        echo "      为什么要测它，并确保台架输出空载（推杆步号未知）。"
        ;;
esac
echo "--- diag_single：TRIAL_STEP=$STEP（$PIN）---"

if ! command -v arm-none-eabi-gcc >/dev/null 2>&1; then
    echo "--- 本机无 arm-none-eabi-gcc，改做宿主 cc 严格语法检查（不产生可刷 bin）---"
    # 只查 src/main.c，理由同 diag_e2/build.sh（startup.c 为已验证复制件，
    # 64 位宿主机上向量表初始化必然假报错，目标机上不存在）。
    cc -std=c11 -Wall -Wextra -Werror=implicit-function-declaration -Werror=implicit-int \
       -Wno-int-to-pointer-cast -DTRIAL_STEP="$STEP" -fsyntax-only src/main.c
    echo "宿主语法检查通过：src/main.c（TRIAL_STEP=$STEP $PIN）"
    echo "注意：要得到可刷的 bin，请在装有 arm-none-eabi-gcc 的机器上再跑 ./build.sh $STEP"
    exit 0
fi

# 每换步号全量重配，避免 CMake 缓存里的旧 -DTRIAL_STEP 残留
rm -rf build
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake \
      -DTRIAL_STEP=$STEP > /dev/null
cmake --build build
# 填充到与原厂 dl1824.bin 相同的 189551 字节（不足填 0xFF，超长报错）
python3 - << 'PYEOF'
import os, sys
path = "build/dl1824.bin"
target = 189551
size = os.path.getsize(path)
if size > target:
    sys.exit("错误：%s 已 %d 字节，超过原厂大小 %d，不填充" % (path, size, target))
if size < target:
    with open(path, "ab") as f:
        f.write(b"\xFF" * (target - size))
    print("已填充：%d -> %d 字节（0xFF）" % (size, target))
else:
    print("无需填充：已是 %d 字节" % target)
PYEOF
NAMED="build/dl1824_trial_step$(printf '%02d' "$STEP")_${PIN}.bin"
cp build/dl1824.bin "$NAMED"
echo "--- bin 头 8 字节自检（应为 0x20006538 小端：38 65 00 20 + 0x0801xxxx 奇数地址）---"
xxd -l 8 build/dl1824.bin
ls -lh build/dl1824.bin "$NAMED"
echo "试测步号 $STEP（$PIN）的可刷文件：$NAMED（$(wc -c < "$NAMED") 字节）"
echo "⚠️ 台架专用、输出空载、绝不上车；测完命中或收工后刷回 v2.11（main，92e6ef4）。"
