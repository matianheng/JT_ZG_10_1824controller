/* APM32F407VG sector 11. Slot 0 is the existing JTC1 reel record.
 * New records are independent per arm. Append only, no erases or wraparound. */
#include "calibration_store.h"
#include <string.h>

#define LEGACY_MAGIC 0x4a544331u
#define MAGIC        0x4a544332u
#define SENSOR_MAGIC 0x4a544333u
#define PREVIOUS_PROFILE 0x4a540201u   /* earlier development K/C and pressure scale */
#define LINEAR_PROFILE   0x4a540202u   /* before Muse directional compensation */
#define COMMITTED    0x43414c32u
#define ERASED       UINT32_MAX
enum { MAGIC_I, PROFILE, UID0, UID1, UID2, ARM, DUTY, REV, PAIR, REEL,
       RESERVED0, RESERVED1, RESERVED2, RESERVED3, CHECK, SEAL };
_Static_assert(SEAL + 1 == CAL_WORDS && CAL_SLOTS * CAL_WORDS * 4u == 128u * 1024u,
               "sector 11 layout");
cal_store_t cal_store;
static cal_reel_t current_reel;
static int legacy_valid;
static cal_reel_t sensor_reel;
static uint32_t sensor_vehicle;

#ifdef CAL_TEST
#define program_word cal_test_program
#else
#define cal_flash ((volatile uint32_t (*)[CAL_WORDS])0x080E0000u)
#define cal_uid ((volatile const uint32_t *)0x1FFF7A10u)
#define cal_flash_kb (*(volatile const uint16_t *)0x1FFF7A22u)
#define FMC(offset) (*(volatile uint32_t *)(0x40023C00u + (offset)))
#define FMC_LOCK (1u << 31)
#define FMC_BUSY (1u << 16)
#define FMC_ERRORS 0xF2u

static int flash_ready(void)
{
    /* 32-bit program is tens of us; 2M polls is a generous >10 ms bound
     * even at full clock, so a timeout here means BSY really is stuck. */
    for (unsigned left = 2000000; left; --left)
        if (!(FMC(12) & FMC_BUSY)) return 1;
    return 0;
}

static uint32_t last_flash_status;
uint32_t cal_flash_status(void) { return last_flash_status; }

/* Sector 11 write protection: FMC_OPTCTRL (offset 0x14) NWPROT bits 16..27,
 * bit 27 = sector 11, 0 = protected. Report it, never modify option bytes
 * here (bootloader sectors share the same register). */
static int sector11_writable(void)
{
    return (FMC(20) & (1u << 27)) != 0;
}

/* Abort low byte: FMC error bits (0xF2 mask) when the controller reports
 * them, otherwise a stage code so the byte is never 0x00 on failure:
 * A1 entry BSY stuck, A2 target not erased, A3 unlock failed,
 * A4 program BSY timeout, A5 readback mismatch, 10 sector11 WRP.
 * Sector 11 of the 1 MB part is 0x080E0000 (128 KB), cal_flash base.
 * Parallelism x16 (PSIZE=01, valid VDD 2.1..3.6 V) instead of x32
 * (2.7..3.6 V): same result at 3.3 V, no failure if VDD sags.
 * Success does NOT require SR.EOP: on this part EOP was observed clear
 * (status low byte 0x00) after program, so requiring it failed every
 * save; BSY clear + no error bits + readback match is the criterion.
 * APM32F407 errata: mask interrupts and disable prefetch + both caches
 * (with reset) for each word, restore afterwards. */
static int program_word(volatile uint32_t *address, uint32_t value)
{
    if (!flash_ready()) { last_flash_status = 0xA1u; return 0; }
    if (*address != ERASED) { last_flash_status = 0xA2u; return 0; }
    if (value == ERASED) return 1;
    if (!sector11_writable()) { last_flash_status = 1u << 4; return 0; }
    uint32_t primask = 0; (void)primask;
#if defined(__arm__) || defined(__thumb__)
    __asm volatile ("mrs %0, primask\n\tcpsid i" : "=r"(primask) :: "memory");
#endif
    if (FMC(16) & FMC_LOCK) {
        FMC(4) = 0x45670123u;
        FMC(4) = 0xCDEF89ABu;
    }
    int ok = 0;
    uint32_t acr = FMC(0);
    if (FMC(16) & FMC_LOCK) {
        last_flash_status = 0xA3u;
    } else {
        /* PRFTEN(8) ICEN(9) DCEN(10) off, then ICRST(11)/DCRST(12) pulse. */
        FMC(0) = acr & ~((1u << 8) | (1u << 9) | (1u << 10));
        FMC(0) |= (1u << 11) | (1u << 12);
        FMC(0) &= ~((1u << 11) | (1u << 12));
        ok = 1;
        for (unsigned half = 0; half < 2 && ok; ++half) {
            FMC(12) = FMC_ERRORS | 1u;      /* clear stale errors + EOP */
            FMC(16) = (1u << 8) | 1u;       /* PSIZE=x16, PG=1 */
#if defined(__arm__) || defined(__thumb__)
            __asm volatile ("dsb" ::: "memory");
#endif
            ((volatile uint16_t *)address)[half] =
                (uint16_t)(value >> (16u * half));
#if defined(__arm__) || defined(__thumb__)
            __asm volatile ("dsb" ::: "memory");
#endif
            if (!flash_ready()) {
                last_flash_status = 0xA4u;
                ok = 0;
            } else if (FMC(12) & FMC_ERRORS) {
                last_flash_status = FMC(12) & 0xffu;
                ok = 0;
            }
        }
        FMC(16) = FMC_LOCK;
        if (ok) {
            /* Drop any cached line before trusting the readback. */
            FMC(0) |= (1u << 12);
            FMC(0) &= ~(1u << 12);
#if defined(__arm__) || defined(__thumb__)
            __asm volatile ("dsb\n\tisb" ::: "memory");
#endif
            if (*address != value) {
                last_flash_status = 0xA5u;
                ok = 0;
            }
        }
        FMC(0) = acr;
    }
#if defined(__arm__) || defined(__thumb__)
    if (!primask) __asm volatile ("cpsie i" ::: "memory");
#endif
    return ok;
}
#endif

/* IEEE CRC-32, little-endian word order. Same as java.util.zip.CRC32. */
uint32_t cal_crc_word(uint32_t crc, uint32_t word)
{
    crc = ~crc ^ word;
    for (unsigned i = 0; i < 32; ++i)
        crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
    return ~crc;
}

static uint32_t checksum(const volatile uint32_t *p, unsigned n)
{
    uint32_t crc = 0;
    for (unsigned i = 0; i < n; ++i) crc = cal_crc_word(crc, p[i]);
    return crc;
}

static int blank(const volatile uint32_t *p, unsigned n)
{
    for (unsigned i = 0; i < n; ++i) if (p[i] != ERASED) return 0;
    return 1;
}

int cal_pair_valid(uint32_t pair)
{
    int32_t k = pair & 0xffffu, c = (int16_t)(pair >> 16);
    return k >= 700 && k <= 1050 && c >= -100 && c <= 30;
}

int cal_duty_valid(uint32_t duty)
{
    /* Only the main boom. Preserve the entire working-condition word. */
    uint32_t lines = (duty >> 3) & 31u;
    return !(duty & 0xffff0007u) && lines >= 1 && lines <= 6;
}

static int valid_record(unsigned slot, unsigned arm, uint32_t profile)
{
    if (!slot || slot >= CAL_SLOTS || (arm != 5 && arm != 6)) return 0;
    const volatile uint32_t *p = cal_flash[slot];
    return p[MAGIC_I] == MAGIC && p[PROFILE] == profile &&
        p[SEAL] == COMMITTED && p[REV] == slot && p[ARM] == arm &&
        p[UID0] == cal_store.uid[0] && p[UID1] == cal_store.uid[1] &&
        p[UID2] == cal_store.uid[2] && p[REEL] == cal_store.reel_id &&
        cal_pair_valid(p[PAIR]) && cal_duty_valid(p[DUTY]) &&
        p[CHECK] == checksum(p, CHECK);
}

static int valid_reel(const cal_reel_t *r)
{
    return r->len_k > 0 && r->len_k <= INT16_MAX &&
           r->ang_k > 0 && r->ang_k <= INT16_MAX &&
           r->len_c >= INT16_MIN && r->len_c <= INT16_MAX &&
           r->ang_c >= INT16_MIN && r->ang_c <= INT16_MAX;
}

static int load_legacy(cal_reel_t *r)
{
    const volatile uint32_t *p = cal_flash[0];
    if (p[0] != LEGACY_MAGIC || !blank(p + 11, CAL_WORDS - 11)) return 0;
    uint32_t sum = 0;
    for (unsigned i = 0; i < 10; ++i) sum += p[i];
    cal_reel_t old = {(int32_t)p[6], (int32_t)p[7], (int32_t)p[8], (int32_t)p[9]};
    if (p[10] != sum || !valid_reel(&old)) return 0;
    *r = old; /* JTC1 shared K/C and requested arm are deliberately ignored. */
    return 1;
}

static int valid_sensor(unsigned slot)
{
    const volatile uint32_t *p = cal_flash[slot];
    cal_reel_t r = {(int32_t)p[ARM], (int32_t)p[DUTY], (int32_t)p[PAIR], (int32_t)p[REEL]};
    return p[MAGIC_I] == SENSOR_MAGIC && p[SEAL] == COMMITTED && p[REV] == slot &&
        p[UID0] == cal_store.uid[0] && p[UID1] == cal_store.uid[1] &&
        p[UID2] == cal_store.uid[2] && valid_reel(&r) &&
        p[CHECK] == checksum(p, CHECK);
}

int cal_load(cal_reel_t *reel)
{
    cal_reset();
    cal_store = (cal_store_t){.next = 1};
    legacy_valid = 0;
    sensor_vehicle = 0;
    *reel = (cal_reel_t){12371, -355, 2429, -943};
    for (unsigned i = 0; i < 3; ++i) cal_store.uid[i] = cal_uid[i];
    if (cal_flash_kb != 1024u || blank(cal_store.uid, 3) ||
        !(cal_store.uid[0] | cal_store.uid[1] | cal_store.uid[2])) {
        cal_store.blocked = 1;
        return 0;
    }
    legacy_valid = load_legacy(reel);
    if (!legacy_valid && !blank(cal_flash[0], CAL_WORDS)) cal_store.blocked = 1;
    current_reel = *reel;
    const uint32_t geometry[4] = {(uint32_t)reel->len_k, (uint32_t)reel->len_c,
                                  (uint32_t)reel->ang_k, (uint32_t)reel->ang_c};
    cal_store.reel_id = checksum(geometry, 4);
    /* Pre-scan sensor records so reel_id matches weight records saved under them. */
    for (unsigned slot = 1; slot < CAL_SLOTS; ++slot) {
        if (cal_flash[slot][MAGIC_I] == SENSOR_MAGIC && valid_sensor(slot)) {
            const volatile uint32_t *p = cal_flash[slot];
            sensor_reel = (cal_reel_t){(int32_t)p[ARM], (int32_t)p[DUTY],
                                       (int32_t)p[PAIR], (int32_t)p[REEL]};
            sensor_vehicle = p[PROFILE];
        }
    }
    if (sensor_vehicle) {
        const uint32_t g2[4] = {(uint32_t)sensor_reel.len_k, (uint32_t)sensor_reel.len_c,
                                (uint32_t)sensor_reel.ang_k, (uint32_t)sensor_reel.ang_c};
        cal_store.reel_id = checksum(g2, 4);
    }
    for (unsigned slot = 1; slot < CAL_SLOTS; ++slot) {
        const volatile uint32_t *p = cal_flash[slot];
        if (blank(p, CAL_WORDS)) continue;
        if (slot != cal_store.next) cal_store.blocked = 1;
        cal_store.next = slot + 1;
        if (p[MAGIC_I] == SENSOR_MAGIC) {
            if (p[SEAL] == ERASED) continue;
            if (!valid_sensor(slot)) { cal_store.blocked = 1; continue; }
            sensor_reel = (cal_reel_t){(int32_t)p[ARM], (int32_t)p[DUTY],
                                       (int32_t)p[PAIR], (int32_t)p[REEL]};
            sensor_vehicle = p[PROFILE];
            continue;
        }
        uint32_t profile = p[PROFILE];
        int previous = profile == PREVIOUS_PROFILE || profile == LINEAR_PROFILE;
        if (p[MAGIC_I] != MAGIC || (profile != ERASED && profile != CAL_PROFILE && !previous)) {
            cal_store.blocked = 1;
            continue;
        }
        if (p[SEAL] == ERASED) continue; /* incomplete, never reuse this slot */
        unsigned arm = p[ARM];
        /* A valid pre-alignment record still occupies its slot. Never activate
         * it, copy it across arms, or erase it to make room for this profile. */
        if (previous && valid_record(slot, arm, profile)) continue;
        if (!valid_record(slot, arm, CAL_PROFILE)) {
            cal_store.blocked = 1; /* retain previous good values, signal storage fault */
            continue;
        }
        cal_store.revision[arm - 5] = slot;
        cal_store.pair[arm - 5] = p[PAIR];
        cal_store.duty[arm - 5] = p[DUTY];
    }
    if (sensor_vehicle) {
        *reel = sensor_reel; current_reel = sensor_reel;
        const uint32_t geometry[4] = {(uint32_t)reel->len_k, (uint32_t)reel->len_c,
                                      (uint32_t)reel->ang_k, (uint32_t)reel->ang_c};
        cal_store.reel_id = checksum(geometry, 4);
    }
    return !cal_store.blocked && (legacy_valid || sensor_vehicle ||
                                  cal_store.revision[0] || cal_store.revision[1]);
}

int cal_read_pair(unsigned arm, uint32_t *pair)
{
    if (cal_store.blocked || (arm != 5 && arm != 6)) return 0;
    unsigned i = arm - 5, slot = cal_store.revision[i];
    if (!slot) { *pair = 0; return 1; }
    if (!valid_record(slot, arm, CAL_PROFILE) || cal_flash[slot][DUTY] != cal_store.duty[i]) return 0;
    *pair = cal_flash[slot][PAIR];
    return *pair == cal_store.pair[i];
}

/* The legacy model selection page requests 1011:01 even on first boot.
 * Revalidate only the selected records. A failed load must not replace live
 * coefficients or continuously rescan a full sector on each retry. */
int cal_reload(cal_reel_t *reel, int allow_defaults)
{
    uint32_t five, six;
    if (!cal_read_pair(5, &five) || !cal_read_pair(6, &six)) return 0;
    if (legacy_valid) {
        cal_reel_t checked;
        if (!load_legacy(&checked) || memcmp(&checked, &current_reel, sizeof(checked))) return 0;
    } else if (!blank(cal_flash[0], CAL_WORDS)) return 0;
    if (!allow_defaults && !legacy_valid && !five && !six) return 0;
    *reel = current_reel;
    return 1;
}

int cal_append(unsigned arm, uint32_t duty, uint32_t pair)
{
    uint32_t previous;
    if (!cal_pair_valid(pair) || !cal_duty_valid(duty) ||
        !cal_read_pair(arm, &previous)) return 0;
    unsigned i = arm - 5;
    if (previous == pair && duty == cal_store.duty[i]) return 1;
    if (cal_store.next >= CAL_SLOTS) return 0;
    unsigned slot = cal_store.next;
    volatile uint32_t *dst = cal_flash[slot];
    if (!blank(dst, CAL_WORDS)) { cal_store.blocked = 1; return 0; }
    uint32_t record[CAL_WORDS] = {MAGIC, CAL_PROFILE, cal_store.uid[0],
        cal_store.uid[1], cal_store.uid[2], arm, duty, slot, pair, cal_store.reel_id,
        ERASED, ERASED, ERASED, ERASED, 0, COMMITTED};
    record[CHECK] = checksum(record, CHECK);
    for (unsigned w = 0; w < CAL_WORDS; ++w) {
        if ((record[w] != ERASED && !program_word(dst + w, record[w])) ||
            dst[w] != record[w]) {
            cal_store.blocked = 1; /* require recovery scan after uncertain write */
            return 0;
        }
    }
    if (!valid_record(slot, arm, CAL_PROFILE)) { cal_store.blocked = 1; return 0; }
    cal_store.next++;
    cal_store.revision[i] = slot;
    cal_store.pair[i] = pair;
    cal_store.duty[i] = duty;
    return 1;
}

/* 1010:00 is reserved for the existing reel settings. Never erase or let
 * generic save create a weight calibration or acknowledge new settings. */
int cal_save_legacy(const cal_reel_t *reel)
{
    if (cal_store.blocked || !valid_reel(reel) ||
        memcmp(reel, &current_reel, sizeof(*reel)) != 0) return 0;
    cal_reel_t readback;
    if (!legacy_valid) {
        if (!blank(cal_flash[0], CAL_WORDS)) return 0;
        uint32_t record[11] = {LEGACY_MAGIC, 0x20u, 0, 0x18u, 0, 0,
            (uint32_t)reel->len_k, (uint32_t)reel->len_c,
            (uint32_t)reel->ang_k, (uint32_t)reel->ang_c, 0};
        for (unsigned w = 0; w < 10; ++w) record[10] += record[w];
        for (unsigned w = 0; w < 11; ++w) {
            if (!program_word(cal_flash[0] + w, record[w])) {
                cal_store.blocked = 1;
                return 0;
            }
        }
    }
    legacy_valid = load_legacy(&readback);
    return legacy_valid && !memcmp(reel, &readback, sizeof(*reel));
}

uint32_t cal_sensor_vehicle(void) { return sensor_vehicle; }

/* Return 1 ok, 0 invalid coefficients, -1 storage hardware/identity fault,
 * -2 flash program/verify fault. Sensor records are append-only and must not
 * be rejected merely because cal_store.blocked was set by an unrelated legacy
 * or weight-calibration record (slot 0, gaps, old profiles): scan for the
 * first blank slot instead of trusting cal_store.next. */
int cal_sensor_save(const cal_reel_t *reel, uint32_t vehicle)
{
    if (!valid_reel(reel) || !vehicle) return 0;
#ifndef CAL_TEST
    if (cal_flash_kb != 1024u) return -1;
#endif
    if (blank(cal_store.uid, 3) ||
        !(cal_store.uid[0] | cal_store.uid[1] | cal_store.uid[2])) return -1;
    if (sensor_vehicle == vehicle && !memcmp(reel, &sensor_reel, sizeof(*reel)))
        return 1;
    unsigned slot = 1;
    while (slot < CAL_SLOTS && !blank(cal_flash[slot], CAL_WORDS)) ++slot;
    if (slot >= CAL_SLOTS) return -2;
    volatile uint32_t *dst = cal_flash[slot];
    uint32_t record[CAL_WORDS] = {SENSOR_MAGIC, vehicle, cal_store.uid[0],
        cal_store.uid[1], cal_store.uid[2], (uint32_t)reel->len_k,
        (uint32_t)reel->len_c, slot, (uint32_t)reel->ang_k,
        (uint32_t)reel->ang_c, ERASED, ERASED, ERASED, ERASED, 0, COMMITTED};
    record[CHECK] = checksum(record, CHECK);
    for (unsigned w = 0; w < CAL_WORDS; ++w) {
        if ((record[w] != ERASED && !program_word(dst + w, record[w])) ||
            dst[w] != record[w]) {
            cal_store.blocked = 1;
            return -2;
        }
    }
    if (!valid_sensor(slot)) { cal_store.blocked = 1; return -2; }
    if (cal_store.next <= slot) cal_store.next = slot + 1;
    sensor_reel = *reel;
    sensor_vehicle = vehicle;
    current_reel = *reel;
    return 1;
}
