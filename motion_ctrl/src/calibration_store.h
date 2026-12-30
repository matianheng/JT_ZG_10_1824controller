#ifndef DL1824_CALIBRATION_STORE_H
#define DL1824_CALIBRATION_STORE_H
#include "calibration.h"

#define CAL_SLOTS 2048u
#define CAL_WORDS 16u
#define CAL_PROFILE 0x4a540203u  /* also change when the fixed corrections change */
typedef struct {
    uint32_t uid[3];
    uint32_t reel_id;
    uint32_t revision[2]; /* physical slot of last committed record, 0 = built-in */
    uint32_t pair[2], duty[2];
    unsigned sensor32; /* latest sealed JTC3 slot, read-only diagnostics */
    unsigned next;
    int blocked;
} cal_store_t;

uint32_t cal_crc_word(uint32_t crc, uint32_t word);
int cal_pair_valid(uint32_t pair);
int cal_duty_valid(uint32_t duty);
int cal_read_pair(unsigned arm, uint32_t *pair);
/* -1 corrupt/blocked, 0 absent, 1 verified. Never applies the archived geometry. */
int cal_sensor32_read(cal_reel_t *out);
int cal_append(unsigned arm, uint32_t duty, uint32_t pair);
extern cal_store_t cal_store;

#ifdef CAL_TEST
extern uint32_t cal_flash[CAL_SLOTS][CAL_WORDS];
extern uint32_t cal_uid[3];
extern uint16_t cal_flash_kb;
int cal_test_program(volatile uint32_t *address, uint32_t value);
#endif
#endif
