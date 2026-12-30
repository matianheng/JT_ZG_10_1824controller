/* torque.c — 力矩限制器算法模块（草稿 v0，2026-11-13）
 *
 * 定点整数实现，无浮点、无 libm，可直接编进 STM32F407 固件。
 * 三角函数用 0~90° 整度 cos 表（×10000），角度先取整度查表；
 * 0.01° 的尾数用线性插值补，误差 < 0.01%，远小于标定误差。
 *
 * 与 main.c 的接线点（见 torque_draft/README.md）：
 *   输入：g_p1_001mpa / g_p2_001mpa（已有，0.01MPa）；
 *         L、θ 尚无来源（0x198/0x1A8 目前发 0，record 11/12 未定）——
 *         在 L/θ 接入前，torque_eval() 返回 TORQUE_ERR_NO_INPUT，
 *         0x298/0x2A8 继续发 0，OVERLOAD_CUT_ENABLE 保持 0。
 */
#include "torque.h"

/* cos(0°..90°) × 10000（整度表） */
static const int32_t kCos10000[91] = {
    10000, 9998, 9994, 9986, 9976, 9962, 9945, 9925, 9903, 9877,
    9848, 9816, 9781, 9744, 9703, 9659, 9613, 9563, 9511, 9455,
    9397, 9336, 9272, 9205, 9135, 9063, 8988, 8910, 8829, 8746,
    8660, 8572, 8480, 8387, 8290, 8192, 8090, 7986, 7880, 7771,
    7660, 7547, 7431, 7314, 7193, 7071, 6947, 6820, 6691, 6561,
    6428, 6293, 6157, 6018, 5878, 5736, 5592, 5446, 5299, 5150,
    5000, 4848, 4695, 4540, 4384, 4226, 4067, 3907, 3746, 3584,
    3420, 3256, 3090, 2924, 2756, 2588, 2419, 2250, 2079, 1908,
    1736, 1564, 1392, 1219, 1045, 872, 698, 523, 349, 175, 0
};

/* 角度（0.01°，-9000~9000）→ cos×10000，整度查表 + 尾数线性插值；
 * cos 为偶函数，负角度取绝对值，幅度随负角度实时变化不清零。 */
static int32_t cos_10000(int32_t angle_centi_deg)
{
    if (angle_centi_deg < 0) angle_centi_deg = -angle_centi_deg;
    if (angle_centi_deg > 9000) angle_centi_deg = 9000;
    int32_t deg = angle_centi_deg / 100;
    int32_t frac = angle_centi_deg % 100; /* 0~99 */
    if (deg >= 90) return 0;
    int32_t c0 = kCos10000[deg];
    int32_t c1 = kCos10000[deg + 1];
    return c0 + (c1 - c0) * frac / 100;
}

/* sin(θ) = cos(90°−θ)；sin 为奇函数，负角度高度实时下减不清零。 */
static int32_t sin_10000(int32_t angle_centi_deg)
{
    if (angle_centi_deg < 0) return -sin_10000(-angle_centi_deg);
    return cos_10000(9000 - angle_centi_deg);
}

int32_t torque_amplitude_cm(int32_t len_cm, int32_t angle_centi_deg,
                            int32_t hinge_d_cm)
{
    /* R = L·cosθ + d；cos 以 ×10000 计 */
    return (int32_t)(((int64_t)len_cm * cos_10000(angle_centi_deg)) / 10000)
           + hinge_d_cm;
}

int32_t torque_height_cm(int32_t len_cm, int32_t angle_centi_deg,
                         int32_t hinge_h0_cm)
{
    /* H = L·sinθ + h0 */
    return (int32_t)(((int64_t)len_cm * sin_10000(angle_centi_deg)) / 10000)
           + hinge_h0_cm;
}

int torque_weight_centi_t(const torque_cal_t *cal,
                          torque_lever_fn_t lever_fn,
                          torque_boom_fn_t boom_fn,
                          uint16_t p1_001mpa, uint16_t p2_001mpa,
                          int32_t len_cm, int32_t angle_centi_deg,
                          int32_t amp_cm, int32_t *weight_centi_t)
{
    if (!cal || !weight_centi_t) return TORQUE_ERR_NO_INPUT;
    if (p1_001mpa == 0 && p2_001mpa == 0) return TORQUE_ERR_NO_INPUT;
    if (len_cm <= 0) return TORQUE_ERR_NO_INPUT; /* amp 可<=0（高角度小幅度），只进查表不进取矩 */
    /* 标定未填：油缸面积任一为 0 即拒绝，绝不编数 */
    if (cal->cyl_a1_mm2 == 0 || cal->cyl_a2_mm2 == 0)
        return TORQUE_ERR_NO_CAL;
    if (!lever_fn || !boom_fn) return TORQUE_ERR_NO_CAL;

    /* 油缸推力 F(N) = P(MPa) × A(mm²)；P 以 0.01MPa 计，故 /100 */
    int64_t f_n = ((int64_t)p1_001mpa * (int64_t)cal->cyl_a1_mm2
                   - (int64_t)p2_001mpa * (int64_t)cal->cyl_a2_mm2) / 100;

    int32_t lever_mm = lever_fn(angle_centi_deg); /* 力臂，mm */
    if (lever_mm <= 0) return TORQUE_ERR_NO_CAL;
    int32_t m_boom = boom_fn(len_cm, angle_centi_deg); /* 臂架自重力矩，0.01 t·m */
    if (m_boom < 0) return TORQUE_ERR_NO_CAL;

    /* 力矩平衡（绕臂架铰点 A 取矩）：F·l_cyl = W·(L·cosθ) + M_boom + M_hook
     * 分母是铰点到吊钩水平距离 L·cosθ，不是回转幅度 R=L·cosθ−F；
     * R 只用于查额定表（2026-12-09 更正，原草稿混用两参考点）。
     * 单位统一到 0.01 t·m：F(N)·l(mm) = N·mm；1 t·m = 9.8e6 N·mm，
     * 取 g≈9.8，0.01 t·m = 98000 N·mm。W(0.01t)·R(cm) 的力矩：
     * W(t)·R(m) = W(0.01t)/100 × R(cm)/100 t·m，
     * 故 W(0.01t) = 力矩(0.01 t·m) × 10000 / R(cm)。 */
    int64_t moment_c_t_m = (f_n * (int64_t)lever_mm) / 98000; /* 油缸力矩，0.01 t·m
        （1 t·m = 9.8e6 N·mm，0.01 t·m = 98000 N·mm） */
    /* W_total = (F·l − M_boom)/(L·cosθ)，含钩重；货重由调用方扣钩重。
     * 力矩(0.01 t·m) = W(0.01t) × 距离(cm) / 100，故 W = 力矩 × 100 / 距离。 */
    int32_t r_hinge_cm = torque_amplitude_cm(len_cm, angle_centi_deg, 0);
    if (r_hinge_cm <= 0) return TORQUE_ERR_NO_INPUT;
    (void)amp_cm; /* 幅度只进查表，不进取矩 */
    int64_t w = (moment_c_t_m - (int64_t)m_boom) * 100 / r_hinge_cm;
    if (w < -100000) w = -100000; /* 原始重量允许为负(长臂空载臂重力矩占优), 钳负会吃掉灵敏度 */
    if (w > 100000) w = 100000; /* 钳 1000t 防溢出误值 */
    *weight_centi_t = (int32_t)w;
    return TORQUE_OK;
}

/* 在升序分档数组里定位区间 [i, i+1]，返回 i；表外返回 -1 */
static int find_bracket(const int32_t *pts, uint8_t n, int32_t x)
{
    if (!pts || n < 2) return -1;
    if (x < pts[0] || x > pts[n - 1]) return -1;
    int i;
    for (i = 0; i < n - 1; i++) {
        if (x <= pts[i + 1]) return i;
    }
    return n - 2;
}

/* 双线性插值：vals 为 xn 行 × yn 列（行=x 轴，列=y 轴）；表外返回 -1 */
static int bilinear_centi(const int32_t *xpts, uint8_t xn,
                          const int32_t *ypts, uint8_t yn,
                          const int32_t *vals,
                          int32_t x, int32_t y, int32_t *out)
{
    int xi = find_bracket(xpts, xn, x);
    int yi = find_bracket(ypts, yn, y);
    if (xi < 0 || yi < 0 || !out) return -1;
    int32_t x0 = xpts[xi], x1 = xpts[xi + 1];
    int32_t y0 = ypts[yi], y1 = ypts[yi + 1];
    int32_t v00 = vals[xi * yn + yi];
    int32_t v01 = vals[xi * yn + yi + 1];
    int32_t v10 = vals[(xi + 1) * yn + yi];
    int32_t v11 = vals[(xi + 1) * yn + yi + 1];
    /* 先沿 y 插，再沿 x 插；分母为 0（两档重合）时退化为取点 */
    int64_t vy0 = (y1 == y0) ? v00
        : (int64_t)v00 + (int64_t)(v01 - v00) * (y - y0) / (y1 - y0);
    int64_t vy1 = (y1 == y0) ? v10
        : (int64_t)v10 + (int64_t)(v11 - v10) * (y - y0) / (y1 - y0);
    int64_t v = (x1 == x0) ? vy0 : vy0 + (vy1 - vy0) * (x - x0) / (x1 - x0);
    *out = (int32_t)v;
    return 0;
}

int32_t torque_grid_delta(const torque_corr_grid_t *grid, int32_t len_cm, int32_t angle_centi_deg)
{
    if (!grid || !grid->delta_centi_t || !grid->len_cm || !grid->angle_centi_deg ||
        grid->n_ang < 2 || grid->n_len < 2) return 0;
    int32_t v = 0;
    /* 表外钳到网格边界取修正，不突然无修正（高角度修正量大） */
    if (len_cm < grid->len_cm[0]) len_cm = grid->len_cm[0];
    if (len_cm > grid->len_cm[grid->n_len - 1]) len_cm = grid->len_cm[grid->n_len - 1];
    if (angle_centi_deg < grid->angle_centi_deg[0]) angle_centi_deg = grid->angle_centi_deg[0];
    if (angle_centi_deg > grid->angle_centi_deg[grid->n_ang - 1])
        angle_centi_deg = grid->angle_centi_deg[grid->n_ang - 1];
    if (bilinear_centi(grid->len_cm, grid->n_len, grid->angle_centi_deg, grid->n_ang,
                       grid->delta_centi_t, len_cm, angle_centi_deg, &v) != 0) return 0;
    return v;
}

int32_t torque_apply_corr(const torque_cal_t *cal,
                          const torque_corr_grid_t *grid,
                          int32_t weight_centi_t,
                          int32_t len_cm, int32_t angle_centi_deg)
{
    int32_t w = weight_centi_t;
    if (cal && cal->k_scale_permille > 0) w = (int32_t)(((int64_t)w * cal->k_scale_permille) / 1000);
    w += (cal ? cal->corr_centi_t : 0);
    int32_t v = torque_grid_delta(grid, len_cm, angle_centi_deg);
    int32_t grid_scale = (cal && cal->corr_grid_scale_permille > 0)
        ? cal->corr_grid_scale_permille : 1000;
    return w + (int32_t)(((int64_t)v * grid_scale) / 1000);
}

/* 某一臂长行内有效额定（非 0）的幅度范围；无有效值返回 -1 */
static int rated_row_range(const torque_rated_table_t *table, int row,
                           int32_t *amp_min, int32_t *amp_max)
{
    int first = -1, last = -1;
    for (int j = 0; j < table->n_amp; j++) {
        if (table->rated_centi_t[row * table->n_amp + j] > 0) {
            if (first < 0) first = j;
            last = j;
        }
    }
    if (first < 0) return -1;
    *amp_min = table->amp_cm[first];
    *amp_max = table->amp_cm[last];
    return 0;
}

/* 某一臂长行内按幅度插值；幅度超出该行有效范围时钳到行端值。
 * 只供相邻两行一侧空白时的保守回退（见 torque_rated_centi_t）。 */
static int32_t rated_row_interp_clamped(const torque_rated_table_t *table,
                                        int row, int32_t amp_cm)
{
    int32_t amp_min = 0, amp_max = 0;
    if (rated_row_range(table, row, &amp_min, &amp_max) != 0) return -1;
    if (amp_cm < amp_min) amp_cm = amp_min;
    if (amp_cm > amp_max) amp_cm = amp_max;
    const int32_t *v = &table->rated_centi_t[row * table->n_amp];
    for (int j = 0; j + 1 < table->n_amp; j++) {
        if (v[j] <= 0 || v[j + 1] <= 0) continue;
        if (amp_cm < table->amp_cm[j] || amp_cm > table->amp_cm[j + 1])
            continue;
        int32_t y0 = table->amp_cm[j], y1 = table->amp_cm[j + 1];
        if (y1 == y0) return v[j];
        return v[j] + (int32_t)((int64_t)(v[j + 1] - v[j]) *
                                (amp_cm - y0) / (y1 - y0));
    }
    return -1;
}

/* 表内空格/表外（低角度大半径、高角度小半径、幅度超表尾）取最近
 * 有效格显示（2026-12-30用户要求：查不到也要显示，不能显0装超载）。
 * 距离按臂长/幅度 cm 平方和，tie 取较小额定偏保守。延申值100/50
 * 是有效格，参与最近格。注意：最近格只是显示兜底，不是真实工况
 * 额定，开超载切断前须另行区分。 */
static int rated_nearest(const torque_rated_table_t *table,
                         int32_t len_cm, int32_t amp_cm,
                         int32_t *rated_centi_t)
{
    int64_t best_d = -1;
    int32_t best_v = 0;
    for (int i = 0; i < table->n_len; i++) {
        for (int j = 0; j < table->n_amp; j++) {
            int32_t v = table->rated_centi_t[i * table->n_amp + j];
            if (v <= 0) continue;
            int64_t dl = (int64_t)len_cm - table->len_cm[i];
            int64_t da = (int64_t)amp_cm - table->amp_cm[j];
            int64_t d = dl * dl + da * da;
            if (best_d < 0 || d < best_d || (d == best_d && v < best_v)) {
                best_d = d;
                best_v = v;
            }
        }
    }
    if (best_d < 0) return TORQUE_ERR_OUT_OF_RANGE;
    *rated_centi_t = best_v;
    return TORQUE_OK;
}

int torque_rated_centi_t(const torque_rated_table_t *table,
                         int32_t len_cm, int32_t amp_cm,
                         int32_t *rated_centi_t)
{
    if (!table || !table->rated_centi_t || !rated_centi_t)
        return TORQUE_ERR_OUT_OF_RANGE;
    /* 臂长差几 cm 出表（如 879 vs 表首 880）按边界查；幅度小于表首
     * （高角度小幅度）按表首查。幅度大于表尾取最近格显示。 */
    if (len_cm < table->len_cm[0]) len_cm = table->len_cm[0];
    if (len_cm > table->len_cm[table->n_len - 1]) len_cm = table->len_cm[table->n_len - 1];
    if (amp_cm < table->amp_cm[0]) amp_cm = table->amp_cm[0];
    if (amp_cm > table->amp_cm[table->n_amp - 1])
        return rated_nearest(table, len_cm, amp_cm, rated_centi_t);

    /* 臂长正好落在某一行：只用该行，幅度超出该行有效范围取最近格 */
    for (int i = 0; i < table->n_len; i++) {
        if (len_cm == table->len_cm[i]) {
            int32_t amp_min = 0, amp_max = 0;
            if (rated_row_range(table, i, &amp_min, &amp_max) != 0 ||
                amp_cm < amp_min || amp_cm > amp_max)
                return rated_nearest(table, len_cm, amp_cm, rated_centi_t);
            int32_t v = rated_row_interp_clamped(table, i, amp_cm);
            if (v <= 0)
                return rated_nearest(table, len_cm, amp_cm, rated_centi_t);
            *rated_centi_t = v;
            return TORQUE_OK;
        }
    }

    int xi = find_bracket(table->len_cm, table->n_len, len_cm);
    int yi = find_bracket(table->amp_cm, table->n_amp, amp_cm);
    if (xi < 0 || yi < 0) return rated_nearest(table, len_cm, amp_cm, rated_centi_t);
    const int32_t *v = table->rated_centi_t;
    if (v[xi * table->n_amp + yi] > 0 && v[xi * table->n_amp + yi + 1] > 0 &&
        v[(xi + 1) * table->n_amp + yi] > 0 &&
        v[(xi + 1) * table->n_amp + yi + 1] > 0) {
        if (bilinear_centi(table->len_cm, table->n_len,
                           table->amp_cm, table->n_amp,
                           table->rated_centi_t,
                           len_cm, amp_cm, rated_centi_t) != 0)
            return rated_nearest(table, len_cm, amp_cm, rated_centi_t);
        return TORQUE_OK;
    }

    /* 相邻两行一侧空白：性能表只给离散臂长行，短行最大幅度小、长行
     * 最小幅度大，中间臂长在空白侧本有工况（2026-12-12 实车：38.9°
     * 伸过约 10.3m、幅度过 6.5m 后额定变 0，就是 8.8m 行 7m 列空白
     * 把整个插值拒了）。回退分两侧：幅度超短行上限（低角度侧）取
     * 两行钳幅插值的较小者，即长行值，偏保守；幅度低于长行下限
     * （高角度侧）按臂长比例在两行钳幅值间插值，避免跨行时额定
     * 跳变。幅度两行都不覆盖取最近格显示。 */
    {
        int32_t lo0 = 0, hi0 = 0, lo1 = 0, hi1 = 0;
        if (rated_row_range(table, xi, &lo0, &hi0) != 0 ||
            rated_row_range(table, xi + 1, &lo1, &hi1) != 0)
            return rated_nearest(table, len_cm, amp_cm, rated_centi_t);
        int in0 = (amp_cm >= lo0 && amp_cm <= hi0);
        int in1 = (amp_cm >= lo1 && amp_cm <= hi1);
        if (!in0 && !in1) return rated_nearest(table, len_cm, amp_cm, rated_centi_t);
        int32_t r0 = rated_row_interp_clamped(table, xi, amp_cm);
        int32_t r1 = rated_row_interp_clamped(table, xi + 1, amp_cm);
        if (r0 <= 0 || r1 <= 0) return rated_nearest(table, len_cm, amp_cm, rated_centi_t);
        if (amp_cm > hi0) {
            *rated_centi_t = r0 < r1 ? r0 : r1;
        } else {
            int32_t l0 = table->len_cm[xi], l1 = table->len_cm[xi + 1];
            *rated_centi_t = (l1 == l0) ? r0
                : r0 + (int32_t)((int64_t)(r1 - r0) *
                                 (len_cm - l0) / (l1 - l0));
        }
        return TORQUE_OK;
    }
}

uint32_t torque_pct_x100(int32_t weight_centi_t, int32_t rated_centi_t)
{
    if (rated_centi_t <= 0) return 0;
    if (weight_centi_t < 0) weight_centi_t = 0;
    return (uint32_t)(((int64_t)weight_centi_t * 10000) / rated_centi_t);
}

torque_level_t torque_level(uint32_t pct_x100)
{
    if (pct_x100 >= TORQUE_CUT_PCT) return TORQUE_LVL_CUT;
    if (pct_x100 >= TORQUE_ALARM_PCT) return TORQUE_LVL_ALARM;
    if (pct_x100 >= TORQUE_WARN_PCT) return TORQUE_LVL_WARN;
    return TORQUE_LVL_NORMAL;
}

int torque_eval(const torque_cal_t *cal,
                torque_lever_fn_t lever_fn,
                torque_boom_fn_t boom_fn,
                const torque_rated_table_t *table,
                const torque_corr_grid_t *grid,
                uint16_t p1_001mpa, uint16_t p2_001mpa,
                int32_t len_cm, int32_t angle_centi_deg,
                torque_out_t *out)
{
    if (!cal || !out) return TORQUE_ERR_NO_INPUT;
    if (len_cm <= 0) return TORQUE_ERR_NO_INPUT;
    /* 负/低角度（-1.1° 实车）也照算幅度/高度/重量实时显示，不清零
     * （2026-12-30用户要求）；仅钳物理合理范围防传感器垃圾值。 */
    if (angle_centi_deg < -1000) angle_centi_deg = -1000;
    if (angle_centi_deg > 8500) angle_centi_deg = 8500;
    out->amp_cm = torque_amplitude_cm(len_cm, angle_centi_deg, cal->hinge_d_cm);
    out->height_cm = torque_height_cm(len_cm, angle_centi_deg, cal->hinge_h0_cm);
    out->weight_centi_t = 0;
    out->weight_corr_centi_t = 0;
    out->rated_centi_t = 0;
    out->rated_valid = 0;
    out->pct_x100 = 0;
    out->level = TORQUE_LVL_NORMAL;

    int rc = torque_weight_centi_t(cal, lever_fn, boom_fn,
                                   p1_001mpa, p2_001mpa,
                                   len_cm, angle_centi_deg, out->amp_cm,
                                   &out->weight_centi_t);
    if (rc != TORQUE_OK) return rc;
    out->weight_corr_centi_t = torque_apply_corr(cal, grid,
                                                out->weight_centi_t,
                                                len_cm, angle_centi_deg);
    /* 额定表空格/表外由 torque_rated_centi_t 取最近有效格显示
     * （含电气延申值，2026-12-30用户要求），rated_valid 正常置1；
     * 仅无表/表全空才 rated_valid=0、等级报警。注意：最近格不是
     * 真实工况额定，开超载切断前须另行区分，不能据此放行。 */
    if (table &&
        torque_rated_centi_t(table, len_cm, out->amp_cm,
                             &out->rated_centi_t) == TORQUE_OK) {
        out->rated_valid = 1;
        out->pct_x100 = torque_pct_x100(out->weight_corr_centi_t,
                                       out->rated_centi_t);
    } else {
        out->rated_centi_t = 0;
        out->pct_x100 = 0;
    }
    out->level = out->rated_valid ? torque_level(out->pct_x100)
                                   : TORQUE_LVL_ALARM;
    return TORQUE_OK;
}

uint8_t torque_cut_mask(const torque_cal_t *cal, torque_level_t level)
{
    if (!cal || !cal->cut_enable) return 0;
    if (level != TORQUE_LVL_CUT) return 0;
    /* bit0=切主卷起，bit1=切落幅，bit2=切伸臂；起幅/缩臂/主卷落不切 */
    return 0x07u;
}

void torque_fill_298(uint8_t d[8], const torque_out_t *out)
{
    d[0] = (uint8_t)(out->rated_centi_t & 0xFFu);
    d[1] = (uint8_t)((out->rated_centi_t >> 8) & 0xFFu);
    d[2] = (uint8_t)(out->weight_corr_centi_t & 0xFFu);
    d[3] = (uint8_t)((out->weight_corr_centi_t >> 8) & 0xFFu);
    /* The screen decodes an unsigned 16-bit percent. Do not wrap 655.36% to zero. */
    uint32_t pct = out->pct_x100 > UINT16_MAX ? UINT16_MAX : out->pct_x100;
    d[4] = (uint8_t)(pct & 0xFFu);
    d[5] = (uint8_t)(pct >> 8);
    d[6] = (uint8_t)(out->weight_centi_t & 0xFFu);
    d[7] = (uint8_t)((out->weight_centi_t >> 8) & 0xFFu);
}

void torque_fill_2a8(uint8_t d[8], const torque_out_t *out)
{
    d[0] = (uint8_t)(out->amp_cm & 0xFFu);
    d[1] = (uint8_t)((out->amp_cm >> 8) & 0xFFu);
    d[2] = (uint8_t)(out->height_cm & 0xFFu);
    d[3] = (uint8_t)((out->height_cm >> 8) & 0xFFu);
    d[4] = 0; d[5] = 0; d[6] = 0; d[7] = 0;
}

#ifdef TORQUE_TEST
/* 宿主自测：cc -DTORQUE_TEST -o /tmp/torque_test torque.c && /tmp/torque_test */
#include <stdio.h>
static int32_t test_lever(int32_t a) { (void)a; return 1000; } /* 1m 力臂（占位） */
static int32_t test_boom(int32_t l, int32_t a) { (void)l; (void)a; return 0; }
int main(void)
{
    int fails = 0;
    /* 几何：L=12.09m、θ=15.99°、d=0 → R≈11.62m（cos15.99°=0.9613） */
    int32_t r = torque_amplitude_cm(1209, 1599, 0);
    printf("R(1209cm,15.99deg)=%dcm expect 1162\n", r);
    if (r != 1162) fails++;
    /* H：sin15.99°=0.2756 → 333cm + h0 */
    int32_t h = torque_height_cm(1209, 1599, 100);
    printf("H(1209cm,15.99deg,h0=100)=%dcm expect 433\n", h);
    if (h != 433) fails++;
    /* 未标定：A1/A2 为 0 时必须拒绝，不编数 */
    torque_cal_t cal = {0};
    int32_t w = -1;
    int rc = torque_weight_centi_t(&cal, test_lever, test_boom,
                                   1000, 300, 1209, 1599, 1162, &w);
    printf("no-cal rc=%d expect %d\n", rc, TORQUE_ERR_NO_CAL);
    if (rc != TORQUE_ERR_NO_CAL) fails++;
    /* 压力反推数值验算：P1=10MPa、P2=3MPa、A1=10000mm²、A2=5000mm²、
     * 力臂 1000mm、M_boom=0、钩重 0.45t、R=1162cm：
     * F=(1000×10000−300×5000)/100=85000N；力矩=85000×1000/98000=867；
     * W_total=867×100/1162=74（0.01t，含钩重，θ=15.99° 时 L·cosθ=1162cm） */
    torque_cal_t cal2 = {.cyl_a1_mm2 = 10000, .cyl_a2_mm2 = 5000,
                         .hook_centi_t = 45};
    rc = torque_weight_centi_t(&cal2, test_lever, test_boom,
                               1000, 300, 1209, 1599, 1162, &w);
    printf("weight rc=%d w=%d expect rc=0 w=74\n", rc, w);
    if (rc != TORQUE_OK || w != 74) fails++;
    /* 额定双线性插值：2×2 表，(1000,500)=200、(1000,1000)=100、
     * (1500,500)=300、(1500,1000)=200；中点 (1250,750) 应为 200 */
    {
        static const int32_t lens[2] = {1000, 1500};
        static const int32_t amps[2] = {500, 1000};
        static const int32_t rated[4] = {200, 100, 300, 200};
        torque_rated_table_t t = {.len_cm = lens, .amp_cm = amps,
                                  .rated_centi_t = rated, .n_len = 2, .n_amp = 2};
        int32_t rv = -1;
        rc = torque_rated_centi_t(&t, 1250, 750, &rv);
        printf("rated(1250,750)=%d expect 200 rc=%d\n", rv, rc);
        if (rc != TORQUE_OK || rv != 200) fails++;
        rc = torque_rated_centi_t(&t, 2000, 750, &rv); /* 臂长按边界钳位 */
        printf("rated length clamp rc=%d value=%d expect 250\n", rc, rv);
        if (rc != TORQUE_OK || rv != 250) fails++;
        rc = torque_rated_centi_t(&t, 1250, 1200, &rv); /* 幅度超过表尾取最近格(1000,1000)=100 */
        printf("rated nearest rc=%d value=%d expect rc=0 value=100\n", rc, rv);
        if (rc != TORQUE_OK || rv != 100) fails++;
    }
    if (torque_level(8999) != TORQUE_LVL_NORMAL) fails++;
    if (torque_level(9000) != TORQUE_LVL_WARN) fails++;
    if (torque_level(10000) != TORQUE_LVL_ALARM) fails++;
    if (torque_level(10500) != TORQUE_LVL_CUT) fails++;
    /* 百分比：0.20t/2.05t → 976（≈ upload-3 实测 974） */
    uint32_t pct = torque_pct_x100(20, 205);
    printf("pct(0.20/2.05)=%u expect 975..976\n", pct);
    if (pct < 975 || pct > 976) fails++;
    /* 切断默认关：cut_enable=0 时 CUT 级也不切 */
    if (torque_cut_mask(&cal, TORQUE_LVL_CUT) != 0) fails++;
    printf(fails ? "FAIL %d\n" : "ALL PASS\n", fails);
    return fails ? 1 : 0;
}
#endif /* TORQUE_TEST */
