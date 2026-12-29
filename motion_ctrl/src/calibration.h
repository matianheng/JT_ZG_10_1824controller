#ifndef DL1824_CALIBRATION_H
#define DL1824_CALIBRATION_H

#include <stdint.h>

/* All weights in 0.01 t, pressure in 0.01 MPa. DI 05/03 maps to 5/6. */
#define CAL_FIVE 0x20D5u
#define CAL_SIX  0x20D6u
/* Both arms start at the Muse baseline. Saved values are independent. */
#define CAL_DEFAULT_K 895
#define CAL_DEFAULT_C (-42)
#define CAL_DEFAULT_5_K CAL_DEFAULT_K
#define CAL_DEFAULT_5_C CAL_DEFAULT_C
#define CAL_DEFAULT_6_K CAL_DEFAULT_K
#define CAL_DEFAULT_6_C CAL_DEFAULT_C

/* 0.01 MPa -> equivalent AD. Muse truncates the positive quotient. */
static inline uint16_t pressure_factory_ad(uint16_t p_001mpa)
{
    return (uint16_t)(576u + (uint32_t)p_001mpa * 576u / 1000u);
}

typedef struct {
    int32_t len_k, len_c, ang_k, ang_c;
} cal_reel_t;

typedef struct {
    int32_t length, angle, p1, p2, ad1, ad2, raw, corrected, rated, pct, radius, height;
} cal_point_t;

typedef struct {
    uint32_t vehicle, duty, structure;
    uint8_t arm; /* 0 while changing */
} cal_context_t;

/* Called at boot and on explicit reload. Never restore an arm selection from flash. */
int cal_load(cal_reel_t *reel);
int cal_reload(cal_reel_t *reel, int allow_defaults);
void cal_invalidate_sample(void);
int cal_save_legacy(const cal_reel_t *reel);
/* Sensor two-point calibration (reel+angle), append-only flash record per vehicle. */
int cal_sensor_save(const cal_reel_t *reel, uint32_t vehicle);
uint32_t cal_sensor_vehicle(void); /* 0 = none saved */
void cal_coefficients(unsigned arm, cal_context_t context, int32_t *k, int32_t *corr);
void cal_reset(void);
/* Any inhibit rejects calibration. Only bits 0..2 allow read-only diagnostics. */
#define CAL_FORCE      1u
#define CAL_DIRECTION  2u
#define CAL_UNSTABLE   4u
#define CAL_BLOCKED    8u
void cal_observe(cal_context_t context, const cal_point_t *point, uint32_t now,
                 uint32_t inhibits);

/* Zero means ACK. Writes only take effect after the complete commit is verified. */
uint32_t cal_request(uint16_t index, uint8_t cmd, uint8_t sub, uint32_t value,
                     uint32_t now, cal_context_t context, uint32_t active,
                     uint32_t inhibits, uint32_t *reply, int *changed);
static inline uint32_t cal_pack(int32_t lo, int32_t hi)
{
    return (uint32_t)(uint16_t)lo | ((uint32_t)(uint16_t)hi << 16);
}
#endif
