#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "pms5003.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { PMS_SLEEPING, PMS_WARMING, PMS_SAMPLING } pms_phase_t;
typedef enum { PMS_ACT_NONE, PMS_ACT_WAKE, PMS_ACT_SLEEP, PMS_ACT_READ } pms_act_t;
typedef enum { PMS_RESULT_NONE, PMS_RESULT_OK, PMS_RESULT_FAULT } pms_result_t;

typedef struct {
    uint32_t period_ms;
    uint32_t warmup_ms;
    uint32_t sample_ms;
    uint32_t read_every_ms;
    uint32_t silence_ms;
    bool continuous;
    pms_phase_t phase;
    uint32_t cycle_at;
    uint32_t phase_at;
    uint32_t next_read;
    uint32_t last_frame;
    float sum[3];
    uint32_t n;
    pms_result_t pending;
    float result[3];
    uint32_t faults;
} pms_sched_t;

void pms_sched_init(pms_sched_t *s, uint32_t period_ms, bool continuous, uint32_t now_ms);
pms_act_t pms_sched_tick(pms_sched_t *s, uint32_t now_ms);
void pms_sched_sample(pms_sched_t *s, const pms_sample_t *p, uint32_t now_ms);
pms_result_t pms_sched_take(pms_sched_t *s, float *pm1, float *pm25, float *pm10);

#ifdef __cplusplus
}
#endif
