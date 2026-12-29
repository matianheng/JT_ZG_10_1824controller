#include "calibration_store.h"
#include "torque.h"

#define BAD_SESSION 0x08000021u
#define BAD_ARM     0x08000022u
#define BAD_SAMPLE  0x08000023u
#define BAD_STORE   0x06060000u
#define STORE_FULL  0x05040005u
#define BAD_VALUE   0x06090030u
#define UNSUPPORTED 0x06010000u
#define TIMEOUT_MS  5000u
#define FRESH_MS    300u
#define STABLE_MS   800u

static struct {
    uint32_t nonce, start, crc, reason;
    uint32_t fields[11], snapshot[6], staged;
    unsigned arm, next;
} session;
static struct {
    cal_point_t first, latest;
    uint32_t start, last;
    unsigned arm;
    uint32_t duty, inhibits;
} window;

static uint32_t defaults(unsigned arm)
{
    return arm == 5 ? cal_pack(CAL_DEFAULT_5_K, CAL_DEFAULT_5_C) :
                      cal_pack(CAL_DEFAULT_6_K, CAL_DEFAULT_6_C);
}

static int supported(cal_context_t c)
{
    return c.vehicle == 0x20u && !c.structure && cal_duty_valid(c.duty);
}

static uint32_t effective(unsigned arm, cal_context_t c)
{
    unsigned i = arm - 5;
    if (supported(c) && cal_store.revision[i] && cal_store.duty[i] == c.duty)
        return cal_store.pair[i];
    return defaults(arm);
}

void cal_coefficients(unsigned arm, cal_context_t c, int32_t *k, int32_t *corr)
{
    if (arm != 5 && arm != 6) return;
    uint32_t p = effective(arm, c);
    *k = p & 0xffffu;
    *corr = (int16_t)(p >> 16);
}

void cal_reset(void)
{
    session.nonce = 0;
    window.arm = 0;
}

void cal_invalidate_sample(void)
{
    window.arm = 0;
    /* Allow a read-only diagnostic header during a pressure fault. */
    if (session.next > 0x10) session.nonce = 0;
}

static int reading_reference(void)
{
    return session.next >= 0x18 && session.next <= 0x1f;
}

static int near(int32_t a, int32_t b, int32_t delta)
{
    int64_t diff = (int64_t)a - b;
    return diff >= -delta && diff <= delta;
}

/* Compare with the first sample, never just the previous one (slow drift).
 * Observe before display smoothing, and only after the pressure window fills. */
void cal_observe(cal_context_t c, const cal_point_t *p, uint32_t now, uint32_t inhibits)
{
    if (session.nonce && (uint32_t)(now - session.start) > TIMEOUT_MS) session.nonce = 0;
    if (!p || (inhibits & ~(CAL_FORCE | CAL_DIRECTION)) || (c.arm != 5 && c.arm != 6) || !supported(c) ||
        p->p1 <= 0 || p->p1 >= 4000 || p->p2 < 0 || p->p2 >= 640 ||
        p->ad1 != pressure_factory_ad((uint16_t)p->p1) ||
        p->ad2 != pressure_factory_ad((uint16_t)p->p2) ||
        p->raw < INT16_MIN || p->raw > INT16_MAX ||
        p->corrected < INT16_MIN || p->corrected > INT16_MAX ||
        p->rated <= 0 || p->rated > INT16_MAX || p->pct < 0 ||
        (uint32_t)p->pct >= TORQUE_WARN_PCT || p->radius <= 0 || p->height <= 0) {
        cal_invalidate_sample();
        return;
    }
    /* A hold invalidates a calibration transfer, but a frozen reference can
     * finish while the hold persists. Hard faults invalidate both paths. */
    if (inhibits && session.next > 0x10 && !reading_reference()) session.nonce = 0;
    const cal_point_t *f = &window.first;
    if (inhibits || window.inhibits || window.arm != c.arm || window.duty != c.duty ||
        (uint32_t)(now - window.last) > FRESH_MS ||
        !near(p->length, f->length, 3) || !near(p->angle, f->angle, 30) ||
        !near(p->p1, f->p1, 10) || !near(p->p2, f->p2, 5) ||
        !near(p->raw, f->raw, 5) || !near(p->corrected, f->corrected, 5)) {
        window.first = *p;
        window.arm = c.arm;
        window.duty = c.duty;
        window.start = now;
    }
    window.inhibits = inhibits;
    window.latest = *p;
    window.last = now;
}

static void latch(void)
{
    const cal_point_t *p = &window.latest;
    session.snapshot[0] = cal_pack(p->length, p->angle);
    session.snapshot[1] = cal_pack(p->p1, p->p2);
    session.snapshot[2] = cal_pack(p->ad1, p->ad2);
    session.snapshot[3] = cal_pack(p->raw, p->corrected);
    session.snapshot[4] = cal_pack(p->rated, p->pct);
    session.snapshot[5] = cal_pack(p->radius, p->height);
}

static uint32_t abort_session(uint32_t code)
{
    session.nonce = 0;
    return code;
}

/* 20D5/20D6: open with a nonzero client nonce. Each read repeats the nonce.
 * Verify the ordered header, then either latch a point or prepare one atomic
 * K/C pair. Commit binds nonce, controller, arm, profile, previous revision and
 * candidate. CRC detects mismatched transactions; it is not authentication. */
uint32_t cal_request(uint16_t index, uint8_t cmd, uint8_t sub, uint32_t value,
                     uint32_t now, cal_context_t c, uint32_t active,
                     uint32_t inhibits, uint32_t *reply, int *changed)
{
    unsigned arm = index == CAL_FIVE ? 5u : index == CAL_SIX ? 6u : 0u;
    *changed = 0;
    if (!arm || arm != c.arm || !supported(c)) return abort_session(BAD_ARM);
    unsigned i = arm - 5;
    if (sub == 0 && cmd == 0x23 && value) {
        uint32_t stored;
        if (!cal_read_pair(arm, &stored) || active != effective(arm, c))
            return abort_session(BAD_STORE);
        session.arm = arm;
        session.start = now;
        session.nonce = value;
        session.crc = cal_crc_word(cal_crc_word(0, value), index);
        session.next = 1;
        session.fields[0] = CAL_PROFILE;
        session.fields[1] = cal_store.uid[0];
        session.fields[2] = cal_store.uid[1];
        session.fields[3] = cal_store.uid[2];
        session.fields[4] = cal_store.reel_id;
        session.fields[5] = c.duty;
        session.fields[6] = cal_store.revision[i];
        session.fields[7] = active;
        session.fields[8] = stored;
        session.fields[9] = cal_store.duty[i];
        session.fields[10] = defaults(arm);
        *reply = value;
        return 0;
    }
    if (!session.nonce || session.arm != arm || (uint32_t)(now - session.start) > TIMEOUT_MS ||
        c.duty != session.fields[5] || session.fields[6] != cal_store.revision[i] ||
        active != session.fields[7] || cal_store.blocked) return abort_session(BAD_SESSION);
    if (reading_reference() && ((inhibits & ~(CAL_FORCE | CAL_DIRECTION)) || cmd != 0x43))
        return abort_session(BAD_SAMPLE);
    if (cmd == 0x43 && value == session.nonce && sub == session.next) {
        if (sub >= 1 && sub <= 11) *reply = session.fields[sub - 1];
        else if (sub >= 0x11 && sub <= 0x16) *reply = session.snapshot[sub - 0x11];
        else if (sub == 0x18) *reply = session.reason;
        else if (sub >= 0x19 && sub <= 0x1e) *reply = session.snapshot[sub - 0x19];
        else if (sub == 12 || sub == 0x17 || sub == 0x1f) {
            *reply = session.crc;
            if (sub == 12) session.next = 0x10;
            else session.nonce = 0;
            return 0;
        } else return abort_session(UNSUPPORTED);
        session.crc = cal_crc_word(session.crc, *reply);
        ++session.next;
        return 0;
    }
    if (cmd != 0x23) return abort_session(BAD_SESSION);
    if ((inhibits & ~(CAL_FORCE | CAL_DIRECTION)) || window.arm != c.arm ||
        window.duty != c.duty || (uint32_t)(now - window.last) > FRESH_MS)
        return abort_session(BAD_SAMPLE);
    inhibits |= window.inhibits;
    if ((uint32_t)(window.last - window.start) < STABLE_MS) inhibits |= CAL_UNSTABLE;
    if (inhibits) {
        /* Keep 0x10 rejected for all clients. Only an ordered, nonce-bound
         * read of 0x18..1F (reason, six words, CRC) can follow this refusal.
         * Never allow a reference to be read as a normal point or staged. */
        if (sub != 0x10 || session.next != 0x10 || value != session.nonce)
            return abort_session(BAD_SAMPLE);
        latch();
        session.reason = inhibits;
        session.next = 0x18;
        return BAD_SAMPLE;
    }
    *reply = value;
    if (sub == 0x10 && session.next == 0x10 && value == session.nonce) {
        latch();
        session.next = 0x11;
        return 0;
    }
    if (sub == 0x20 && session.next == 0x10) {
        if (!cal_pair_valid(value)) return abort_session(BAD_VALUE);
        session.staged = value;
        session.next = 0x21;
        return 0;
    }
    if (sub == 0x21 && session.next == 0x21 &&
        value == cal_crc_word(session.crc, session.staged)) {
        session.nonce = 0;
        if (cal_store.next >= CAL_SLOTS &&
            (session.staged != cal_store.pair[i] || c.duty != cal_store.duty[i])) return STORE_FULL;
        if (!cal_append(arm, c.duty, session.staged)) return BAD_STORE;
        *changed = 1;
        return 0;
    }
    return abort_session(BAD_SESSION);
}
