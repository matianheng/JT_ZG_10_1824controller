#include "mock_flash.h"
#include <stdio.h>

static cal_reel_t reel;
static const cal_context_t five = {0x20, 0x18, 0, 5}, six = {0x20, 0x18, 0, 6};
static const cal_point_t sample = {880, 4800, 270, 40, 731, 599, 68, 20, 860, 232, 460, 890};
static uint32_t old5, old6, new5;

static uint32_t active(cal_context_t c)
{
    int32_t k, corr;
    cal_coefficients(c.arm, c, &k, &corr);
    return cal_pack(k, corr);
}

static void test_persistence(void)
{
    blank_flash();
    assert(!cal_load(&reel, NULL) && !cal_store.blocked);
    assert(cal_reload(&reel, 1) && !cal_reload(&reel, 0));
    assert(cal_save_legacy(&reel));
    assert(cal_append(5, five.duty, old5));
    assert(cal_append(6, six.duty, old6));
    int before = writes;
    assert(cal_append(6, six.duty, old6) && writes == before);
    assert(cal_save_legacy(&reel) && writes == before);
    assert(cal_load(&reel, NULL) && active(five) == old5 && active(six) == old6);
    cal_context_t different = five;
    different.duty = 0x20;
    assert(active(different) == cal_pack(CAL_DEFAULT_5_K, CAL_DEFAULT_5_C));
    different = six;
    different.structure = 1;
    assert(active(different) == cal_pack(CAL_DEFAULT_6_K, CAL_DEFAULT_6_C));
    assert(!cal_append(0, 24, old6) && !cal_append(7, 24, new5));
    assert(!cal_append(6, 0, old6) && !cal_append(6, 25, old6));
    assert(cal_duty_valid(8) && cal_duty_valid(48) && cal_duty_valid(0xab18));
    assert(!cal_duty_valid(56) && !cal_duty_valid(0xf8) && !cal_duty_valid(0x10018));
    assert(!cal_append(6, 24, cal_pack(699, 0)) && !cal_append(5, 24, cal_pack(1051, 0)));
    assert(!cal_append(6, 24, cal_pack(700, -101)) && !cal_append(5, 24, cal_pack(700, 31)));
    assert(cal_pair_valid(cal_pack(700,-100)) && cal_pair_valid(cal_pack(1050,30)));
    uint32_t good[3][CAL_WORDS];
    memcpy(good, cal_flash, sizeof(good));
    assert(cal_append(5, 24, new5));
    int n = writes - before;
    assert(n == 12);
    for (int corrupt = 0; corrupt < 2; ++corrupt) {
        for (int interrupted = 0; interrupted < n; ++interrupted) {
            blank_flash();
            memcpy(cal_flash, good, sizeof(good));
            assert(cal_load(&reel, NULL));
            if (corrupt) corrupt_at = interrupted;
            else fail_at = interrupted;
            assert(!cal_append(5, 24, new5));
            assert(!memcmp(cal_flash, good, sizeof(good)));
            assert(active(five) == old5 && active(six) == old6);
            fail_at = corrupt_at = -1;
            (void)cal_load(&reel, NULL);
            assert(active(five) == old5 && active(six) == old6);
            if (!corrupt) {
                assert(!cal_store.blocked);
                assert(cal_append(5, 24, new5));
                assert(cal_load(&reel, NULL) && active(five) == new5 && active(six) == old6);
            }
        }
    }
    printf("flash: %d interrupted + %d corrupt writes, both arm records retained\n", n, n);
}

static void test_previous_profile(void)
{
    blank_flash();
    (void)cal_load(&reel, NULL);
    assert(cal_append(5, 24, old5));
    uint32_t *slot = cal_flash[1];
    slot[1] = 0x4a540201u;
    slot[14] = 0;
    for (int i = 0; i < 14; ++i) slot[14] = cal_crc_word(slot[14], slot[i]);
    uint32_t previous[CAL_WORDS];
    memcpy(previous, slot, sizeof(previous));
    assert(!cal_load(&reel, NULL) && !cal_store.blocked && cal_store.next == 2);
    assert(active(five) == cal_pack(895,-42) && active(six) == cal_pack(895,-42));
    assert(cal_append(6, 24, old6));
    assert(cal_load(&reel, NULL) && active(six) == old6 && active(five) == cal_pack(895,-42));
    assert(memcmp(slot, previous, sizeof(previous)) == 0);
    slot[14] ^= 1;
    assert(!cal_load(&reel, NULL) && cal_store.blocked);
    puts("previous profile retained but never applied, bad CRC blocks writes: PASS");
}

static void test_geometry_revision(void)
{
    const cal_reel_t updated = {12445, -384, 2429, -1083};
    blank_flash();
    (void)cal_load(&reel, NULL);
    assert(cal_save_legacy(&reel));
    assert(cal_append(5, 24, old5) && cal_append(6, 24, old6));
    uint32_t old_id = cal_store.reel_id;
    uint32_t saved[3][CAL_WORDS];
    memcpy(saved, cal_flash, sizeof(saved));
    int before = writes;

    assert(cal_load(&reel, &updated) && !cal_store.blocked);
    assert(cal_store.reel_id != old_id && cal_store.next == 3);
    uint32_t new_id = cal_store.reel_id;
    assert(!cal_store.revision[0] && !cal_store.revision[1]);
    assert(active(five) == cal_pack(895, -42) && active(six) == cal_pack(895, -42));
    assert(cal_reload(&reel, 1) && reel.len_k == 12371 && reel.len_c == -355);
    assert(writes == before);
    assert(cal_append(5, 24, new5));
    assert(cal_load(&reel, &updated) && cal_store.reel_id == new_id);
    assert(active(five) == new5 && active(six) == cal_pack(895, -42));
    assert(!memcmp(saved, cal_flash, sizeof(saved)));

    cal_flash[1][8] ^= 1; /* archived records still require valid integrity checks */
    assert(!cal_load(&reel, &updated) && cal_store.blocked);
    puts("geometry revision: old points archived, updated pair restored, CRC still checked: PASS");
}

static void test_storage_faults(void)
{
    uint32_t p;
    blank_flash();
    cal_flash_kb = 512;
    assert(!cal_load(&reel, NULL) && !cal_append(5, 24, old5));
    cal_flash_kb = 1024;
    cal_flash[156][7] = 0xabcdef;
    assert(!cal_load(&reel, NULL) && !cal_append(5, 24, old5) && writes == 0);
    blank_flash();
    assert(!cal_load(&reel, NULL));
    assert(cal_save_legacy(&reel));
    cal_flash[0][4] = 934; cal_flash[0][5] = (uint32_t)-21;
    cal_flash[0][10] += 934u - 21u;
    assert(cal_load(&reel, NULL) && active(five) != cal_pack(934,-21) && active(six) != cal_pack(934,-21));
    cal_flash[0][10] += UINT32_MAX - cal_flash[0][6];
    cal_flash[0][6] = UINT32_MAX;
    assert(!cal_load(&reel, NULL) && cal_store.blocked && reel.len_k == 12371);
    blank_flash();
    (void)cal_load(&reel, NULL);
    assert(cal_append(6,24,old6));
    cal_uid[0]++;
    assert(!cal_load(&reel, NULL) && cal_store.blocked && active(six) != old6);
    cal_uid[0]--;
    assert(cal_load(&reel, NULL));
    cal_flash[1][8] ^= 1;
    assert(!cal_read_pair(6, &p));
    assert(!cal_reload(&reel, 1) && active(six) == old6);
    assert(!cal_load(&reel, NULL) && cal_store.blocked);
    blank_flash();
    (void)cal_load(&reel, NULL);
    for (unsigned i = 1; i < CAL_SLOTS; ++i)
        assert(cal_append(5, 24, (i % 2) ? old5 : new5));
    int n = writes;
    assert(cal_load(&reel, NULL) && active(five) == old5 && cal_store.next == CAL_SLOTS);
    assert(!cal_append(6, 24, old6) && writes == n);
    assert(cal_append(5, 24, old5) && writes == n);
    puts("legacy, wrong chip, foreign sector, bad CRC, full 2047 slots: PASS");
}

static uint32_t reply, stamp, tag = 0xeb03a5c1;
static int changed;
static uint32_t req(cal_context_t c, unsigned cmd, unsigned sub, uint32_t value)
{
    return cal_request(CAL_FIVE, cmd, sub, value, stamp, c, active(five), 0, &reply, &changed);
}

static uint32_t open_header(void)
{
    assert(req(five, 0x23, 0, tag) == 0 && reply == tag);
    uint32_t crc = cal_crc_word(cal_crc_word(0, tag), CAL_FIVE);
    for (unsigned n = 1; n <= 11; ++n) {
        assert(!req(five, 0x43, n, tag));
        crc = cal_crc_word(crc, reply);
    }
    assert(!req(five, 0x43, 12, tag) && reply == crc);
    return crc;
}

static void settle(void)
{
    for (int i = 0; i < 10; ++i) {
        stamp += 100;
        cal_observe(five, &sample, stamp, 0);
    }
}

static void test_reference(void)
{
    blank_flash();
    (void)cal_load(&reel, NULL);
    stamp = UINT32_MAX - 400;
    for (unsigned hold = 0; hold <= (CAL_FORCE | CAL_DIRECTION); ++hold) {
        cal_reset();
        cal_observe(five, &sample, stamp, hold);
        uint32_t crc = open_header();
        assert(req(five, 0x23, 0x10, tag) == 0x08000023u);
        cal_point_t newer = sample;
        newer.angle += 8;
        cal_observe(five, &newer, stamp += 100, hold);
        for (unsigned n = 0x18; n <= 0x1e; ++n) {
            assert(!req(five, 0x43, n, tag));
            if (n == 0x18) assert(reply == (hold | CAL_UNSTABLE));
            if (n == 0x19) assert(reply == cal_pack(sample.length, sample.angle));
            crc = cal_crc_word(crc, reply);
        }
        assert(!req(five, 0x43, 0x1f, tag) && reply == crc);
        assert(req(five, 0x43, 0x1f, tag));
        open_header();
        assert(req(five, 0x23, 0x20, old5) && !writes);
    }
    for (int failure = 0; failure < 5; ++failure) {
        cal_observe(five, &sample, stamp, CAL_FORCE);
        open_header();
        assert(req(five, 0x23, 0x10, tag));
        if (failure == 0) assert(req(five, 0x43, 0x11, tag));
        if (failure == 1) assert(req(five, 0x43, 0x18, tag + 1));
        if (failure == 2) cal_invalidate_sample();
        if (failure == 3) { settle(); assert(req(five, 0x23, 0x20, old5)); }
        if (failure == 4) assert(req(five, 0x43, 0x19, tag));
        assert(req(five, 0x43, 0x18, tag) && !writes);
    }
    cal_observe(five, &sample, stamp, CAL_FORCE);
    cal_observe(five, &sample, stamp += 100, 0);
    open_header();
    assert(req(five, 0x23, 0x10, tag));
    settle();
    uint32_t crc = open_header();
    assert(!req(five, 0x23, 0x20, old5));
    assert(cal_request(CAL_FIVE, 0x23, 0x21, cal_crc_word(crc, old5), stamp,
                       five, active(five), CAL_FORCE, &reply, &changed));
    assert(!writes && !changed);
    puts("reference: isolated reads, frozen point, CRC, holds, abort, no Flash writes: PASS");
}

static void test_session(void)
{
    blank_flash();
    (void)cal_load(&reel, NULL);
    stamp = UINT32_MAX - 450;
    assert(req(six, 0x23, 0, tag));
    assert(req(five, 0x2b, 0, tag));
    assert(req(five, 0x23, 0, 0));
    assert(!req(five, 0x23, 0, tag));
    assert(req(five, 0x43, 2, tag));
    assert(!req(five, 0x23, 0, tag));
    assert(req(five, 0x43, 1, tag + 1));
    open_header();
    assert(req(five, 0x23, 0x10, tag));
    settle();
    cal_point_t saturated = sample;
    saturated.p1 = 4000;
    saturated.ad1 = 2880;
    cal_observe(five, &saturated, stamp, 0);
    open_header();
    assert(req(five, 0x23, 0x10, tag));
    settle();
    cal_point_t bad_ad = sample;
    bad_ad.ad1 = 730;
    cal_observe(five, &bad_ad, stamp, 0);
    open_header();
    assert(req(five, 0x23, 0x10, tag));
    settle();
    open_header();
    assert(!req(five, 0x23, 0x10, tag));
    cal_point_t other = sample; other.raw += 2;
    cal_observe(five, &other, stamp, 0);
    for (unsigned sub = 0x11; sub <= 0x17; ++sub) {
        assert(!req(five, 0x43, sub, tag));
        if (sub == 0x14) assert(reply == cal_pack(sample.raw, sample.corrected));
    }
    open_header();
    assert(!req(five, 0x23, 0x20, old5));
    assert(req(five, 0x23, 0x21, 0) && !writes);
    open_header();
    assert(!req(five, 0x23, 0x20, old5));
    assert(req(six, 0x23, 0x21, 0) && !writes);
    open_header();
    stamp += 5001;
    assert(req(five, 0x23, 0x20, old5) && !writes);
    settle();
    uint32_t crc = open_header();
    assert(!req(five, 0x23, 0x20, old5));
    assert(!req(five, 0x23, 0x21, cal_crc_word(crc, old5)) && changed);
    assert(req(five, 0x23, 0x21, cal_crc_word(crc, old5)) && !changed);
    assert(active(five) == old5);
    other.raw += 10;
    cal_observe(five, &other, stamp, 0);
    open_header();
    assert(req(five, 0x23, 0x10, tag));
    settle();
    open_header();
    stamp += 301;
    assert(req(five, 0x23, 0x10, tag));
    puts("session: mode, order, nonce, snapshot, timeout, replay, stability: PASS");
}

int main(void)
{
    old5 = cal_pack(882,-33);
    old6 = cal_pack(904,-15);
    new5 = cal_pack(888,-30);
    test_persistence();
    test_previous_profile();
    test_geometry_revision();
    test_storage_faults();
    test_session();
    test_reference();
    return 0;
}
