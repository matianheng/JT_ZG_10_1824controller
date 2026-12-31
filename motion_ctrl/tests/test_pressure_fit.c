/* Host test. See tests/run_calibration.sh for the complete source list.
 * The firmware entry point is never called on the host. */
#define main firmware_main
#include "../src/main.c"
#undef main
#include <assert.h>
#include <stdio.h>

static void test_section(void)
{
    uint32_t t = UINT32_MAX - 80u;
    assert(section_sample(3615, 4064, 1, t) == 1);
    assert(section_sample(3615, 4064, 1, t+=50) == 1);
    assert(section_sample(3615, 4064, 1, t+=50) == 5);
    assert(section_sample(3615, 3900, 1, t+=50) == 1);
    assert(section_sample(3615, 3901, 1, t+=50) == 1);
    assert(section_sample(4063, 0, 1, t+=50) == 1);
    assert(section_sample(4063, 0, 1, t+=50) == 1);
    assert(section_sample(4063, 0, 1, t+=50) == 3);
    assert(section_sample(4063, 0, 0, t+=50) == 1);
    for (int i = 0; i < 4; i++) {
        assert(section_sample(4063, 0, 1, t+=150) == 1);
    }
    const uint16_t bad[][2] = {{0,0},{4063,4064},{3900,0},{3900,4064},
        {4063,2049},{4063,3900},{3615,2049},{4096,0},{0,65535}};
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        for (int n = 0; n < 4; n++)
            assert(section_sample(bad[i][0],bad[i][1],1,t+=50) == 1);
    puts("section debounce, conflict, ADC timeout, rollover: PASS");
}

static void test_pressure(void)
{
    const uint16_t *cal[2] = {kP1CalRaw, kP2CalRaw};
    for (unsigned ch = 0; ch < 2; ++ch) {
        uint16_t previous = 0;
        for (unsigned raw = 0; raw <= 4095; ++raw) {
            uint16_t p = pressure_001mpa((uint16_t)raw, cal[ch]);
            assert(p >= previous && p <= P_MPA_MAX_001);
            previous = p;
        }
        assert(pressure_001mpa(0, cal[ch]) == 0);
        assert(pressure_001mpa(4095, cal[ch]) == P_MPA_MAX_001);
        const uint16_t expected[5] = {0, 1025, 2025, 3025, 4000};
        for (unsigned i = 0; i < 5; ++i)
            assert(pressure_001mpa(cal[ch][i], cal[ch]) == expected[i]);
    }
    assert(!pressure_raw_valid(16) && pressure_raw_valid(17));
    assert(pressure_raw_valid(2390) && !pressure_raw_valid(2391));
    uint16_t previous = 0;
    for (unsigned p = 0; p <= P_MPA_MAX_001; ++p) {
        uint16_t converted = pressure_p1_factory((uint16_t)p);
        assert(converted >= previous && converted <= P_MPA_MAX_001);
        previous = converted;
    }
}

static void test_muse_baseline(void)
{
    assert(kTorqueCal.k_scale_permille == 895 && kTorqueCal.corr_centi_t == -42);
    assert(kTorqueCal5.k_scale_permille == 895 && kTorqueCal5.corr_centi_t == -42);
    assert(kTorqueCal.corr_grid_scale_permille == 1);
    assert(kTorqueCal5.corr_grid_scale_permille == 1);
    assert(pressure_factory_ad(0) == 576 && pressure_factory_ad(1) == 576);
    assert(pressure_factory_ad(40) == 599 && pressure_factory_ad(270) == 731);
    assert(pressure_factory_ad(640) == 944 && pressure_factory_ad(4000) == 2880);
    for (uint16_t p = 0; p <= P_MPA_MAX_001; ++p) {
        uint32_t inc = pressure_factory_ad(p) - 576u;
        assert(inc * 1000u <= p * 576u && (inc + 1u) * 1000u > p * 576u);
    }
    assert(torque_apply_corr(&kTorqueCal5, &kCorrGrid, 1000, 1380, 6500) == 853);
    assert(torque_apply_corr(&kTorqueCal, &kCorrGrid, 1000, 880, 8000) == 851);
    assert(five_residual(1500, 6000) == -18);
    assert(five_residual(1500, 7000) == -40);
    assert(five_residual(1500, 6500) == -29);
    assert(five_residual(1200, 5250) == -27);
    assert(five_residual(880, 500) == -50 && five_residual(3380, 500) == -50);
    assert(five_residual(880, 2500) == -30);
    assert(five_residual(3380, 7500) == -20);
}

static void test_pushrod_exclusion(void)
{
    unsigned excluded = 0;
    for (unsigned i = 0; i < PIN_COUNT; ++i) {
        int off = pushrod_pin(kPins[i].base, kPins[i].pin);
        assert(off == (i == 5 || i == 6));
        if (off) {
            ++excluded;
            /* A register access in either function would fault on the host. */
            gpio_output(kPins[i].base, kPins[i].pin);
            pin_write(&kPins[i], 0);
            pin_write(&kPins[i], 1);
        }
    }
    assert(excluded == 2);
    for (unsigned v = 0; v < 16; ++v) {
        uint32_t keep = UINT32_MAX ^ (15u << 18);
        uint32_t mode = keep | (v << 18), pull = mode;
        pushrod_inputs(&mode, &pull);
        assert(mode == keep && pull == (keep | (10u << 18)));
    }
}

static void test_display_thresholds(void)
{
    uint32_t values[] = {0, 9000, 10000, 65534, 65535, 65536, 235750, UINT32_MAX};
    for (unsigned i = 0; i < sizeof(values) / sizeof(values[0]); ++i) {
        uint8_t frame[8];
        torque_out_t t = {.pct_x100 = values[i]};
        torque_fill_298(frame, &t);
        uint32_t encoded = frame[4] | ((uint32_t)frame[5] << 8);
        assert(encoded == (values[i] > 65535 ? 65535 : values[i]));
        assert(t.pct_x100 == values[i]);
    }
    /* A falling IIR could drop below 100% just as the true value rebounded to 100%. */
    const int32_t seq[] = {400, 300, 300, 300, 352, 351, 353};
    torque_filter_reset();
    for (unsigned i = 0; i < sizeof(seq) / sizeof(seq[0]); ++i) {
        torque_out_t t = {.rated_valid = 1, .rated_centi_t = 352,
            .weight_corr_centi_t = seq[i], .pct_x100 = torque_pct_x100(seq[i], 352)};
        torque_filter_apply(&t);
        if (seq[i] >= 352) assert(t.pct_x100 >= TORQUE_ALARM_PCT);
    }
    uint32_t seed = 16807;
    for (int i = 0; i < 100000; ++i) {
        seed = seed * 1664525u + 1013904223u;
        int32_t rated = 35 + (int32_t)(seed % 1166u);
        int32_t w = rated + (int32_t)((seed >> 16) % 401u) - 200;
        uint32_t instant = torque_pct_x100(w, rated);
        torque_out_t t = {.rated_valid = 1, .rated_centi_t = rated,
            .weight_corr_centi_t = w, .pct_x100 = instant};
        torque_filter_apply(&t);
        assert(t.level >= torque_level(instant));
        assert(t.pct_x100 == torque_pct_x100(t.weight_corr_centi_t, rated));
    }
    torque_filter_reset();
}

static void test_pressure_recovery(void)
{
    g_sec_state = 3;
    g_len_cm = 1500;
    g_ang_cdeg = 5000;
    g_len_seen = g_ang_seen = 1;
    g_len_last_ms = g_ang_last_ms = 0;
    for (unsigned i = 0; i < 16; ++i) pressure_update(300, 200);
    torque_update(0);
    assert(g_torque_ok && g_torque_filter.initialized);
    const uint16_t bad[] = {0, 16, 2391, 4095, UINT16_MAX};
    for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        pressure_update(bad[i], 216);
        assert(g_p1_sample_fault && !g_p2_sample_fault);
        assert(!g_p1_factory_ad && !g_p1_001mpa && g_p2_raw == 201);
        assert(!g_torque_ok && !g_torque_filter.initialized);
        pressure_update(300, 200);
        assert(g_p1_raw == 300 && !g_p1_sample_fault && g_p1_001mpa == 595);
        pressure_update(300, bad[i]);
        assert(!g_p1_sample_fault && g_p2_sample_fault);
        assert(!g_p2_factory_ad && !g_p2_001mpa && g_p1_raw == 300);
        torque_update(0);
        assert(!g_torque_ok);
        pressure_update(300, 200);
        assert(g_p2_raw == 200 && !g_p2_sample_fault && g_p2_001mpa == 22);
        torque_update(0);
        assert(g_torque_ok);
        for (unsigned j = 0; j < 16; ++j) pressure_update(300, 200);
    }
    pressure_update(0, 4095);
    assert(g_p1_sample_fault && g_p2_sample_fault);
    for (unsigned i = 0; i < 64; ++i) {
        pressure_update((uint16_t)(300 + i), (uint16_t)(400 - i));
        unsigned first = i < 16 ? 0 : i - 15;
        assert(g_p1_raw == (600 + first + i) / 2);
        assert(g_p2_raw == (800 - first - i) / 2);
    }
}

static void test_mode_change(void)
{
    g_len_cm = 880;
    g_ang_cdeg = 4830;
    g_len_seen = g_ang_seen = 1;
    g_len_last_ms = g_ang_last_ms = 0;
    g_sec_state = 1;
    pressure_update(400, 400);
    torque_update(0);
    assert(!g_torque_ok);
    /* Skip a PDO between the two valid modes. Each first sample must stand alone. */
    const uint8_t modes[] = {3, 5, 3};
    for (unsigned i = 0; i < sizeof(modes); ++i) {
        g_sec_state = modes[i];
        uint16_t raw = (i == 1) ? 300 : 240;
        pressure_update(raw, 320);
        assert(g_p1_raw == raw && g_p2_raw == 320);
        assert(!g_torque_filter.initialized);
        torque_update(0);
        assert(g_torque_ok);
        int32_t first = g_torque.weight_corr_centi_t;
        torque_filter_reset();
        torque_update(0);
        assert(g_torque.weight_corr_centi_t == first);
        /* Perturb only the inactive calibration and evaluate without history. */
        torque_cal_t *other = modes[i] == 3 ? &kTorqueCal5 : &kTorqueCal;
        int32_t saved = other->corr_centi_t;
        other->corr_centi_t += 100;
        torque_filter_reset();
        torque_update(0);
        assert(g_torque_ok && g_torque.weight_corr_centi_t == first);
        other->corr_centi_t = saved;
    }
    g_len_last_ms = UINT32_MAX - 500u;
    g_ang_last_ms = 0;
    torque_update(499);
    assert(g_torque_ok);
    torque_update(500);
    assert(!g_torque_ok);
    g_len_last_ms = 500;
    torque_update(1001);
    assert(!g_torque_ok);
}

static void test_rated_table(const torque_rated_table_t *table)
{
    for (unsigned i = 0; i < table->n_len; ++i) {
        for (unsigned j = 0; j < table->n_amp; ++j) {
            int32_t expected = table->rated_centi_t[i * table->n_amp + j];
            if (expected > 0) {
                int32_t actual = 0;
                assert(torque_rated_centi_t(table, table->len_cm[i],
                                            table->amp_cm[j], &actual) == TORQUE_OK);
                assert(actual == expected);
            }
        }
    }
}

static void test_fits(void)
{
    /* Independent six-section chart cells (length-major, not amplitude-major). */
    int32_t rated;
    assert(torque_rated_centi_t(&kRatedTable6, 880, 600, &rated) == TORQUE_OK && rated == 1000);
    assert(torque_rated_centi_t(&kRatedTable6, 1504, 800, &rated) == TORQUE_OK && rated == 690);
    assert(torque_rated_centi_t(&kRatedTable6, 4000, 3000, &rated) == TORQUE_OK && rated == 35);
    /* These are Muse 3a48e3a parity checks, not a claim of scale accuracy.
     * At 8.8 m / 48.30 degrees the factory photo showed 0.20 t, not 0.07 t. */
    g_len_seen = g_ang_seen = 1;
    g_len_last_ms = g_ang_last_ms = 0;
    g_p1_sample_fault = g_p2_sample_fault = 0;
    g_sec_state = 3;
    g_len_cm = 880; g_ang_cdeg = 4830;
    g_p1_001mpa = 270; g_p2_001mpa = 40;
    torque_filter_reset();
    direction.section = 0;
    torque_update(0);
    assert(g_torque_ok && g_torque.weight_centi_t == 55 && g_torque.weight_corr_centi_t == 7);
    g_sec_state = 5;
    g_ang_cdeg = 4000; g_p1_001mpa = 369; g_p2_001mpa = 35;
    torque_filter_reset();
    torque_update(0);
    assert(g_torque_ok && g_torque.weight_centi_t == 121 && g_torque.weight_corr_centi_t == 36);
    g_ang_cdeg = 0;
    torque_update(0);
    assert(!g_torque_ok);
    g_ang_cdeg = 499; g_p1_001mpa = 299;
    torque_update(0);
    assert(!g_torque_ok);
    g_ang_cdeg = 500;
    torque_update(0);
    assert(g_torque_ok);
    g_ang_cdeg = 499; g_p1_001mpa = 300;
    torque_update(0);
    assert(g_torque_ok);
}

static void test_direction(void)
{
    direction.section = 0;
    assert(direction_correction(5, 5000) == 0);
    assert(direction_correction(5, 4995) == 0);
    for (int i = 1; i <= 7; ++i) assert(direction_correction(5, 4989) == i * 5);
    assert(direction_correction(5, 4994) == 35);
    for (int i = 1; i <= 7; ++i) assert(direction_correction(5, 5000) == 35 - i * 5);
    assert(direction_correction(5, 4990) == 5);
    assert(direction_correction(6, 1000) == 0);
    assert(direction_correction(6, 990) == 5);
    pressure_update(0, 200);
    assert(direction_correction(6, 980) == 0);
    assert(smooth_weight(100, 105) == 100 && smooth_weight(100, 95) == 100);
    assert(smooth_weight(100, 106) == 101 && smooth_weight(100, 94) == 99);
    assert(smooth_weight(100, 180) == 110 && smooth_weight(100, 20) == 90);
}

/* Spot-check the transcribed whole-boom curves independently of the SDO layer. */
static void test_trial_cg(void)
{
    const int five[][2] = {{880,4460},{1379,6580},{1878,8690},{2378,10790},{2877,12900},{3376,14800}};
    const int six[][2] = {{880,4460},{1504,6700},{2128,8930},{2752,11160},{3376,13380},{4000,15410}};
    const int ten[][2] = {{870,4367},{1376,5928},{1882,7514},{2894,10685},{3400,12271}};
    for (unsigned i = 0; i < sizeof five / sizeof five[0]; ++i)
        assert(h6b_five(five[i][0],0) == 4756*five[i][1]/10000);
    for (unsigned i = 0; i < sizeof six / sizeof six[0]; ++i)
        assert(h6b_six(six[i][0],0) == 4756*six[i][1]/10000);
    for (unsigned i = 0; i < sizeof ten / sizeof ten[0]; ++i)
        assert(jtc10h5b_five(ten[i][0],0) == 3762*ten[i][1]/10000);
    assert(h6b_five(3376,60*100) > h6b_six(3376,60*100));
    assert(h6b_five(879,0) == -1 && h6b_five(3377,0) == -1);
    assert(h6b_six(879,0) == -1 && h6b_six(4001,0) == -1);
    assert(jtc10h5b_five(869,0) == -1 && jtc10h5b_five(3401,0) == -1);
    assert(jtc10h5b_five(2388,0) == 3762*((7514+10685)/2)/10000);
    for (int len = 881; len <= 4000; ++len) {
        assert(h6b_six(len,0) >= h6b_six(len-1,0));
        if (len <= 3376) assert(h6b_five(len,0) >= h6b_five(len-1,0));
    }
    for (int len = 871; len <= 3400; ++len)
        assert(jtc10h5b_five(len,0) >= jtc10h5b_five(len-1,0));
    puts("whole-boom CG: 17 knots, domains, interpolation, arm isolation and monotonicity: PASS");
}

static void test_trace(void)
{
    g_sec_state = 3;
    for (int i = 0; i < 16; ++i) {
        pressure_update(280, 205);
        trace_sample(280, 205, 1, 1);
        assert(adc_trace[1] == (i == 15 ? 143 : i));
    }
    const uint8_t expected[8] = {0xd6,143,24,209,12,24,209,12};
    for (int i = 0; i < 8; ++i) assert(adc_trace[i] == expected[i]);
    trace_sample(280, 205, 1, 0);
    assert(adc_trace[1] == 80);
    for (int i = 1; i <= 16; ++i) {
        trace_sample(280, 205, 1, 1);
        assert(adc_trace[1] == (i == 16 ? 128 : 16+i));
    }
    g_sec_state = 5;
    pressure_update(4095, 0);
    trace_sample(4095, 0, 1, 1);
    assert(adc_trace[0] == 0xd5 && adc_trace[1] == 97);
    assert(adc_trace[2] == 255 && adc_trace[3] == 15 && !adc_trace[4]);
}

int main(void)
{
    test_trace();
    test_trial_cg();
    test_pressure();
    test_muse_baseline();
    test_section();
    test_pushrod_exclusion();
    test_display_thresholds();
    test_pressure_recovery();
    test_mode_change();
    test_rated_table(&kRatedTable);
    test_rated_table(&kRatedTable6);
    test_fits();
    test_direction();
    puts("Muse K/C, scale, 4001 AD codes, PA9/10, pressure, 100000 display steps, rated and fits: PASS");
    return 0;
}
