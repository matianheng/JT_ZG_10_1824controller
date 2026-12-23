#ifndef CAL_TEST
#error Build this host fixture with -DCAL_TEST
#endif
#include "../src/calibration_store.h"
#include <assert.h>
#include <string.h>

uint32_t cal_flash[CAL_SLOTS][CAL_WORDS];
uint32_t cal_uid[3] = {0x1a2b3c4d, 0x90807060, 0x135a5b78};
uint16_t cal_flash_kb = 1024;
static int writes, fail_at = -1, corrupt_at = -1;
int cal_test_program(volatile uint32_t *dst, uint32_t value)
{
    assert((uintptr_t)dst >= (uintptr_t)cal_flash &&
           (uintptr_t)dst < (uintptr_t)cal_flash + sizeof(cal_flash));
    assert(*dst == UINT32_MAX);
    if (writes++ == fail_at) return 0;
    *dst &= value;
    if (writes - 1 == corrupt_at) *dst ^= 1u;
    return 1;
}

static void blank_flash(void)
{
    memset(cal_flash, 0xff, sizeof(cal_flash));
    writes = 0;
    fail_at = corrupt_at = -1;
}
