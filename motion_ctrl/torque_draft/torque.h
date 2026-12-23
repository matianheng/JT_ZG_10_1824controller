/* torque.h — 力矩限制器算法模块（草稿 v0，2026-11-13）
 *
 * 来源：用户 2026-11-13 16:35（北京时间）问“力矩的算法公式有哪些”，
 * 助手当场给了五层公式并问要不要写成固件可落的 C 函数。本文件就是那
 * 个函数的草稿：按 motion_ctrl v2.5 的单位与风格写（定点整数、无浮点、
 * 无 libm），可直接放进 motion_ctrl。
 *
 * 单位（与现有 main.c / PDO 一致，全部是 0.01 单位）：
 *   长度/幅度/高度  0.01 m（即 cm）；角度 0.01°；压力 0.01 MPa；
 *   重量 0.01 t；力矩百分比以“百分比×100”存（与 0x298 byte4-5 一致）：
 *   即值 = W/W_rated × 10000，例如 0.20t/2.05t → 976（= 9.76%），
 *   与 upload-3 实测 974 吻合。
 *
 * 本模块的定位（诚实说明）：
 *   - 几何层、查表层、分级层：现在就能算，输入只差 L、θ。
 *   - 压力反推吊重：公式已写全，但油缸常数（A1/A2、力臂 l_cyl(θ)、
 *     臂架自重力矩 M_boom、铰点偏距 d/h0）工作区里没有，填了才能算；
 *     未填时函数返回 TORQUE_ERR_NO_CAL，绝不编数。
 *   - 超载切断：默认关闭（cal.cut_enable = 0），只上报百分比；
 *     与 main.c 的 OVERLOAD_CUT_ENABLE 0 保持一致，标定完成后再开。
 */
#ifndef TORQUE_H
#define TORQUE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 分级阈值（百分比×100；GB 7950 / 厂家惯例，文件 04 待核对后可改） */
#define TORQUE_WARN_PCT   9000u   /* 90% 预警 */
#define TORQUE_ALARM_PCT  10000u  /* 100% 报警 */
#define TORQUE_CUT_PCT    10500u  /* 105% 切断（只切增大力矩的动作） */

typedef enum {
    TORQUE_OK = 0,
    TORQUE_ERR_NO_CAL = -1,   /* 标定常数未填（A1/A2/力臂/臂架力矩任一为 0） */
    TORQUE_ERR_NO_INPUT = -2, /* L/θ/P1/P2 输入缺失（为 0 或断线） */
    TORQUE_ERR_OUT_OF_RANGE = -3 /* 超出额定表包络（表外不外推） */
} torque_err_t;

typedef enum {
    TORQUE_LVL_NORMAL = 0,  /* <90% 正常 */
    TORQUE_LVL_WARN = 1,    /* 90~100% 预警 */
    TORQUE_LVL_ALARM = 2,   /* 100~105% 报警 */
    TORQUE_LVL_CUT = 3      /* >=105% 切断 */
} torque_level_t;

/* 标定常数：全部待填，来源写在注释里；填之前 torque_weight() 拒绝计算。
 * 压力单位换算：P 用 0.01MPa；面积用 mm²；力 = P(MPa) × A(mm²)，
 * 1 MPa × 1 mm² = 1 N，所以 F(N) = p_001mpa × A_mm2 / 100。 */
typedef struct {
    uint32_t cyl_a1_mm2;   /* 变幅缸大腔活塞面积 mm²（油缸图纸）——待填 */
    uint32_t cyl_a2_mm2;   /* 变幅缸小腔环形面积 mm²（油缸图纸）——待填 */
    int32_t  hook_centi_t; /* 吊钩+吊具自重 0.01t；245 点实验提示约 45（0.45t），
                              定性待定：空钩悬空屏显≈0.45t 则为零点偏（A），
                              ≈0 则为试验口径漏计钩重（B），见 analysis_round2 */
    int32_t  k_scale_permille; /* 吊重比例系数千分比，2026-12-10 标定拟合 */
    int32_t  corr_centi_t; /* 实验修正常数项 0.01t；角度分段修正见 corr_grid */
    int32_t  corr_grid_scale_permille; /* 修正面比例千分比；0 按 1000 处理 */
    int32_t  hinge_d_cm;   /* 回转中心到臂架铰点水平偏距 d（cm），实车量一次写死 */
    int32_t  hinge_h0_cm;  /* 铰点高度 h0（cm），实车量一次写死 */
    uint8_t  cut_enable;   /* 超载切断总开关：0=只上报不切断（默认），1=允许切断 */
} torque_cal_t;

/* 力臂 l_cyl(θ) 与臂架自重力矩 M_boom(L, θ)：几何量，无通用公式，
 * 由铰点布置算或标定成表。先用查表回调，表由用户按油缸/臂架图纸填；
 * 回调返回 0 即视为未标定。单位：力臂 mm；力矩 0.01 t·m。 */
typedef int32_t (*torque_lever_fn_t)(int32_t angle_centi_deg);
typedef int32_t (*torque_boom_fn_t)(int32_t len_cm, int32_t angle_centi_deg);

/* 额定表：离散表 + 双线性插值，表外不外推。
 * 表格本身必须来自文件 06《起重性能表》，不得用 upload-3 反推。
 * 警示：upload-3 实测同 15.99° 下 11.44m 额定 2.05t、12.09m 额定
 * 2.64t，臂越长额定越高，与性能表方向相反——在该反常查清前，
 * 任何拿 upload-3 当额定表的做法都是错的。 */
typedef struct {
    const int32_t *len_cm;      /* 臂长分档（cm），升序，n_len 个 */
    const int32_t *amp_cm;      /* 幅度分档（cm），升序，n_amp 个 */
    const int32_t *rated_centi_t; /* n_len × n_amp，行=臂长，列=幅度，0.01t */
    uint8_t n_len;
    uint8_t n_amp;
} torque_rated_table_t;

/* 实验修正面 ΔW(L, θ)：角度分段 × 臂长分档的残差均值表（0.01t）。
 * 245 点结论：先扣常数 -0.45t，残差 SD 由 0.45 降到 0.12t；大头在
 * 60~75° 大角度端，分段补。表全 0 即只用常数项。 */
typedef struct {
    const int32_t *angle_centi_deg; /* 角度分段点（0.01°），升序，n_ang 个 */
    const int32_t *len_cm;          /* 臂长分档（cm），升序，n_len 个 */
    const int32_t *delta_centi_t;   /* n_len 行（臂长）× n_ang 列（角度），与额定表同一布局 */
    uint8_t n_ang;
    uint8_t n_len;
} torque_corr_grid_t;

typedef struct {
    int32_t amp_cm;        /* 幅度 R（cm） */
    int32_t height_cm;     /* 吊钩高度 H（cm） */
    int32_t weight_centi_t;/* 修正前实际吊重 W（0.01t，含钩重） */
    int32_t weight_corr_centi_t; /* 修正后显示吊重（0.01t） */
    int32_t rated_centi_t; /* 当前姿态额定吊重（0.01t），rated_valid=0 时无效 */
    uint8_t rated_valid;   /* 额定查表是否成功；0 时 pct_x100 恒 0 */
    uint32_t pct_x100;     /* 力矩百分比 ×100（= W/W_rated × 10000） */
    torque_level_t level;
} torque_out_t;

/* 几何：R = L·cosθ + d；H = L·sinθ + h0。角度以 0.01° 计，0~9000。 */
int32_t torque_amplitude_cm(int32_t len_cm, int32_t angle_centi_deg,
                            int32_t hinge_d_cm);
int32_t torque_height_cm(int32_t len_cm, int32_t angle_centi_deg,
                         int32_t hinge_h0_cm);

/* 压力 → 吊重：W_total = (F·l_cyl − M_boom) / (L·cosθ)（含钩重；R 只查表），
 * F = P1·A1 − P2·A2（P 为 0.01MPa，A 为 mm²，F 单位 N）。
 * M_hook = hook_centi_t 换算；M_boom 由回调给（0.01 t·m）。
 * 标定未填或输入缺失时返回负的 torque_err_t，out 不写。 */
int torque_weight_centi_t(const torque_cal_t *cal,
                          torque_lever_fn_t lever_fn,
                          torque_boom_fn_t boom_fn,
                          uint16_t p1_001mpa, uint16_t p2_001mpa,
                          int32_t len_cm, int32_t angle_centi_deg,
                          int32_t amp_cm, int32_t *weight_centi_t);

/* 双线性插值，边界钳位，返回未乘比例的修正量（0.01 t）。 */
int32_t torque_grid_delta(const torque_corr_grid_t *grid, int32_t len_cm, int32_t angle_centi_deg);

/* 实验修正：W_final = W + corr_const + ΔW(L, θ) 查表插值。 */
int32_t torque_apply_corr(const torque_cal_t *cal,
                          const torque_corr_grid_t *grid,
                          int32_t weight_centi_t,
                          int32_t len_cm, int32_t angle_centi_deg);

/* 额定查表：双线性插值；表外返回 TORQUE_ERR_OUT_OF_RANGE。 */
int torque_rated_centi_t(const torque_rated_table_t *table,
                         int32_t len_cm, int32_t amp_cm,
                         int32_t *rated_centi_t);

/* 百分比与分级：η = W/W_rated；分级按 90/100/105。 */
uint32_t torque_pct_x100(int32_t weight_centi_t, int32_t rated_centi_t);
torque_level_t torque_level(uint32_t pct_x100);

/* 一站式：输入全部实测值，输出 torque_out_t。
 * 几何/实际重量计算失败时返回负错误码；grid 可为 NULL（只用常数项）。
 * table 为 NULL 或当前姿态无额定工况时，实际重量/幅度/高度仍有效，
 * rated_valid=0 且 rated/pct 保持 0；调用方不得把这种状态当作安全额定值。 */
int torque_eval(const torque_cal_t *cal,
                torque_lever_fn_t lever_fn,
                torque_boom_fn_t boom_fn,
                const torque_rated_table_t *table,
                const torque_corr_grid_t *grid,
                uint16_t p1_001mpa, uint16_t p2_001mpa,
                int32_t len_cm, int32_t angle_centi_deg,
                torque_out_t *out);

/* 切断决策（仅当 cal.cut_enable=1 且 level=CUT 时置位；否则全 0）：
 * 只切增大力矩的动作：主卷起、落幅、伸臂；起幅/缩臂/主卷落是安全
 * 方向，不切。位：bit0=切主卷起，bit1=切落幅，bit2=切伸臂。 */
uint8_t torque_cut_mask(const torque_cal_t *cal, torque_level_t level);

/* PDO 填充（与 0x298 / 0x2A8 帧格式一致，见 screen_protocol）：
 * 0x298：byte0-1 额定，byte2-3 修正后实际，byte4-5 百分比×100，
 *        byte6-7 修正前实际；0x2A8：byte0-1 幅度，byte2-3 高度。 */
void torque_fill_298(uint8_t d[8], const torque_out_t *out);
void torque_fill_2a8(uint8_t d[8], const torque_out_t *out);

#ifdef __cplusplus
}
#endif

#endif /* TORQUE_H */
