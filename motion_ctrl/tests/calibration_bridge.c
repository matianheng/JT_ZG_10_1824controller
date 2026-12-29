/* Host-only line protocol for the Android calibration tests. No hardware I/O. */
#include "mock_flash.h"
#define main firmware_main
#include "../src/main.c"
#undef main
#include <stdio.h>

static uint8_t pressure[8], copy1[8], copy2[8];
static uint8_t answer[8], fault[8], weight[8], amplitude[8];
static int answered;
int cal_test_send(uint16_t id, const uint8_t d[8])
{
    if (id == ID_SDO_TX) { memcpy(answer, d, 8); answered = 1; }
    if (id == ID_PDO_PRES) memcpy(pressure, d, 8);
    if (id == 0x1C8) memcpy(copy1, d, 8);
    if (id == 0x1D8) memcpy(copy2, d, 8);
    if (id == ID_PDO_FLT) memcpy(fault, d, 8);
    if (id == ID_PDO_WGT) memcpy(weight, d, 8);
    if (id == ID_PDO_AMP) memcpy(amplitude, d, 8);
    return 1;
}

static void boot(void)
{
    g_sec_state = 1;
    g_nmt_state = NMT_OPER;
    g_duty = 0x18;
    g_vehicle = 0x20;
    g_struct = 0;
    g_ms_acc = 0;
    g_fault = g_fault_b2 = 0;
    g_force_on = g_over_hoist_main = g_over_hoist_aux = 0;
    pressure_update(0, 0);
    param_load();
}

static void pose(int arm, int len, int angle, unsigned p1, unsigned p2)
{
    g_sec_state = arm == 6 ? 3 : arm == 5 ? 5 : 1;
    g_len_cm = len; g_ang_cdeg = angle;
    g_len_seen = g_ang_seen = 1;
    for (unsigned i = 0; i < 48; ++i) {
        g_ms_acc += 50;
        g_len_last_ms = g_ang_last_ms = g_ms_acc;
        pressure_update((uint16_t)p1, (uint16_t)p2);
        if (i % 2) send_pdos(g_ms_acc);
    }
}

static unsigned u16(const uint8_t *d) { return d[0] | ((unsigned)d[1] << 8); }

static void check_reel(void)
{
    const uint8_t load[8] = {0x23,0x11,0x10,1,'l','o','a','d'};
    const uint8_t model32[8] = {0x2F,0x22,0x20,1,32};
    const uint8_t model34[8] = {0x2F,0x22,0x20,1,34};
    int before = writes;
    uint32_t id = cal_store.reel_id;
    reel_receive(1016, 2088, 10);
    assert(g_len_cm == 880 && g_ang_cdeg == 3988 && g_len_seen && g_ang_seen);
    reel_receive(3523, 2088, 11);
    assert(g_len_cm == 4000);
    reel_receive(1007, 2088, 12);
    assert(g_len_cm == 869); /* an out-of-range reading is not the base stop */
    reel_receive(0, UINT16_MAX, 13);
    assert(!g_len_seen && !g_ang_seen && !g_len_cm && !g_ang_cdeg);

    sdo_handle(model34);
    assert(answer[0] == 0x60 && !g_len_seen && !g_ang_seen);
    reel_receive(1016, 2088, 14);
    assert(g_len_cm == 901 && g_ang_cdeg == 4128);
    sdo_handle(model32);
    assert(answer[0] == 0x60 && !g_len_seen && !g_ang_seen);
    reel_receive(3523, 2088, 15);
    sdo_handle(load);
    assert(answer[0] == 0x60 && !g_len_seen && !g_ang_seen);
    assert(g_reel.len_k == 12445 && g_reel.len_c == -384);
    assert(cal_store.reel_id == id && writes == before);

    pose(6, 3520, 4990, 350, 210);
    assert(!g_torque_ok && !u16(weight) && !u16(weight + 2) && !u16(weight + 4));
    assert(u16(amplitude) > 2100 && u16(amplitude) < 2200);
    send_pdos(g_ms_acc + TORQUE_INPUT_TIMEOUT_MS + 1);
    assert(!u16(amplitude) && !u16(weight));
    fputs("H6C-1 endpoints, reload, model isolation, long geometry and stale input: PASS\n", stderr);
}

static void check_pressure_pdos(void)
{
    for (unsigned raw = 0; raw <= 4095; ++raw) {
        unsigned r2 = 4095 - raw;
        /* Start each measurement with a fresh window. */
        pressure_update(0, 0);
        pressure_update((uint16_t)raw, (uint16_t)r2);
        send_pdos(g_ms_acc);
        unsigned p1 = u16(pressure + 2), p2 = u16(pressure + 6);
        assert(p1 == g_p1_001mpa && p2 == g_p2_001mpa && p1 <= 4000 && p2 <= 640);
        int ok1 = raw > 16 && raw <= 2390, ok2 = r2 > 16 && r2 <= 2390;
        assert(u16(pressure) == (ok1 ? 576 + p1 * 72 / 125 : 0));
        assert(u16(pressure + 4) == (ok2 ? 576 + p2 * 72 / 125 : 0));
        assert(!memcmp(pressure + 4, copy1 + 4, 4) && !memcmp(copy2 + 4, copy1 + 4, 4));
    }
}

static void check_alarm(void)
{
    torque_out_t t = {.weight_centi_t = 400, .weight_corr_centi_t = 351,
                      .rated_centi_t = 352, .rated_valid = 1, .pct_x100 = 9971};
    torque_filter_reset();
    torque_filter_apply(&t);
    t.weight_corr_centi_t = 353;
    t.pct_x100 = torque_pct_x100(353, 352);
    torque_filter_apply(&t);
    assert(t.weight_corr_centi_t == 353 && t.pct_x100 >= 10000 && t.level == TORQUE_LVL_ALARM);
    pose(5, 1880, 4000, 480, 200);
    assert(g_torque_ok && g_torque.rated_valid && g_torque.pct_x100 >= 10000);
    assert((fault[0] & 1u) && (weight[4] | (weight[5] << 8)) >= 10000);
}

int main(void)
{
    blank_flash();
    boot();
    uint8_t read_section[8] = {0x4F,0x28,0x20,1};
    uint8_t write_section[8] = {0x2F,0x28,0x20,1,1};
    for (unsigned state = 1; state <= 5; state += 2) {
        g_sec_state = state;
        answered = 0;
        sdo_handle(write_section);
        assert(answered && answer[0] == 0x80 && answer[4] == 2 && g_sec_state == state);
        answered = 0;
        sdo_handle(read_section);
        assert(answered);
        if (state == 1) assert(answer[0] == 0x80 && answer[4] == 0x22 && answer[7] == 8);
        else assert(answer[0] == 0x60 && answer[4] == (state == 3));
    }
    boot();
    check_reel();
    boot();
    check_pressure_pdos();
    check_alarm();
    boot();
    char line[160];
    while (fgets(line, sizeof(line), stdin)) {
        int a, l, t;
        unsigned p, q;
        if (sscanf(line, "POSE %d %d %d %u %u", &a, &l, &t, &p, &q) == 5) {
            pose(a, l, t, p, q);
            printf("POSE %d %d %d %d %u %u %u\n", (int)g_torque_ok,
                   (int)g_torque.weight_centi_t, (int)g_torque.weight_corr_centi_t,
                   (int)g_torque.rated_centi_t, (unsigned)g_torque.pct_x100,
                   g_p1_001mpa, g_p2_001mpa);
        } else if (!strncmp(line, "BOOT", 4)) { boot(); puts("OK"); }
        else if (!strncmp(line, "WRITES", 6)) printf("%d\n", writes);
        else if (sscanf(line, "WAIT %u", &p) == 1) { g_ms_acc += p; puts("OK"); }
        else if (sscanf(line, "FORCE %u", &p) == 1) {
            g_force_on = p != 0;
            g_fault = g_force_on ? 128 : 0;
            send_pdos(g_ms_acc);
            puts("OK");
        } else if (!strncmp(line, "JITTER", 6)) {
            int start = g_ang_cdeg;
            for (int i = 0; i < 28; ++i) {
                g_ms_acc += 100;
                g_ang_last_ms = g_len_last_ms = g_ms_acc;
                g_ang_cdeg = start + (i % 2) * 8;
                send_pdos(g_ms_acc);
            }
            puts("OK");
        } else if (!strncmp(line, "FAULT", 5)) { pressure_update(0, 200); puts("OK"); }
        else if (!strncmp(line, "CORRUPT", 7)) {
            cal_flash[cal_store.next - 1][8] ^= 1u; puts("OK");
        } else if (!strncmp(line, "FAIL", 4)) { fail_at = writes; puts("OK"); }
        else {
            unsigned char d[8];
            assert(sscanf(line, "%2hhx%2hhx%2hhx%2hhx%2hhx%2hhx%2hhx%2hhx",
                         d,d+1,d+2,d+3,d+4,d+5,d+6,d+7) == 8);
            answered = 0;
            sdo_handle(d);
            if (answered) for (unsigned i = 0; i < 8; ++i) printf("%02x", answer[i]);
            puts("");
        }
        fflush(stdout);
    }
    return 0;
}
