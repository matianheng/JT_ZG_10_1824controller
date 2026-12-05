# 力矩限制器算法模块 — 草稿 v0（2026-11-13）

用户 2026-11-13 16:35 问“力矩的算法公式有哪些”，助手当场给了五层公式
（几何→压力反推→额定查表→分级→实验修正面），并问要不要写成固件
可落的 C 函数。本目录就是那个函数的草稿，**未接进构建**（CMakeLists
仍只编 `src/startup.c src/main.c`，`src/` 未动；本目录独立，可直接删）。

## 文件

- `torque.h` / `torque.c`：定点整数实现，无浮点、无 libm；单位与 main.c
  一致（长度/幅度 0.01m、角度 0.01°、压力 0.01MPa、重量 0.01t、
  百分比“百分比×100”，如 0.20t/2.05t → 975，upload-3 实测 974）。
- 宿主自测已过：`cc -DTORQUE_TEST -o /tmp/torque_test torque.c && /tmp/torque_test`
  → 几何 R=1162cm（L=1209cm、θ=15.99°）、H=433cm（h0=100cm）、
  未标定拒绝计算、压力反推数值验算、双线性插值中点、表外拒绝、
  90/100/105 分级边界，全部 PASS。固件语法检查同 main.c 口径
  （`cc -std=c11 -Wall -Wextra -Werror -fsyntax-only`）通过。

## 现在就能用的部分

- 几何（`torque_amplitude_cm` / `torque_height_cm`）：R = L·cosθ + d，
  H = L·sinθ + h0；cos 用 0~90° 整度表 + 尾数插值。
- 额定查表（`torque_rated_centi_t`）：双线性插值，表外返回错误、不外推。
- 百分比与分级（`torque_pct_x100` / `torque_level`）：90 预警 / 100 报警 /
  105 切断；切断决策（`torque_cut_mask`）只切增大力矩的动作
  （主卷起、落幅、伸臂），起幅/缩臂/主卷落不切。
- PDO 填充（`torque_fill_298` / `torque_fill_2a8`）：0x298 按
  额定/修正后实际/百分比×100/修正前实际，0x2A8 按幅度/高度。

## 接线前必须先填的东西（缺一不可，函数会拒绝计算、不编数）

1. **L、θ 输入**：目前 0x198/0x1A8 发 0，record 11/12 未定。
   在 L/θ 接入前 `torque_eval()` 返回 `TORQUE_ERR_NO_INPUT`，
   0x298/0x2A8 继续发 0。
2. **油缸常数**（油缸图纸）：大腔面积 A1、小腔面积 A2（mm²）；
   力臂 `l_cyl(θ)`、臂架自重力矩 `M_boom(L, θ)` 以回调表给
   （`torque_lever_fn_t` / `torque_boom_fn_t`）；铰点偏距 d、高度 h0
   实车量一次写死。
3. **额定表**：必须来自文件 06《起重性能表》。**不要用 upload-3 反推**：
   同 15.99° 下 11.44m 额定 2.05t、12.09m 额定 2.64t，臂越长额定
   越高，与性能表方向相反，反常未查清。
4. **+0.45t 定性**（245 点实验）：模块先按常数项 -0.45t 扣，
   但定性待空钩判据——空钩悬空屏显≈0.45t 则为零点偏（A），
   ≈0 则为试验漏计钩重（B）。判据结果出来改 `corr_centi_t` /
   `hook_centi_t` 各一项即可。
5. **超载切断默认关闭**（`cut_enable = 0`，只上报不切断），与
   main.c 的 `OVERLOAD_CUT_ENABLE 0` 一致；标定完成后再开。

## 接入 main.c 的改动（待 L/θ 与标定就绪后做，现在不做）

1. CMakeLists 加 `torque_draft/torque.c`（或把两个文件移进 `src/`）。
2. 主循环 50ms 采样后（`g_p1_001mpa` 更新处）调 `torque_eval()`，
   结果存全局 `torque_out_t`；`send_pdos()` 里 0x298/0x2A8 两帧
   改用 `torque_fill_298` / `torque_fill_2a8` 填充。
3. 切断：`torque_cut_mask()` 的 bit0/1/2 并进现有 `cut_dn` /
   `cut_winch_main` 逻辑；开切断前先置 `cal.cut_enable = 1`。
4. SDO 标定接口（与厂家协议对齐，屏可直接标定）：0x2012 幅度修正、
   0x2013/0x2014 各通道零点/满点（子索引 01=L1/02=L2/03=A1/04=A2/
   05=P1/06=P2）、0x2018 P1/P2 修正系数（80~120）、0x2019 砝码值、
   0x2020 调重参数开关——目前 v2.5 的 SDO 表里 0x2013/0x2014
   回中止码，接本模块时把这几个对象接上。
