#include "pms_sched.h"

#include <string.h>

static bool elapsed(uint32_t now, uint32_t since, uint32_t ms)
{
    return (uint32_t)(now - since) >= ms;
}

void pms_sched_init(pms_sched_t *s, uint32_t period_ms, bool continuous, uint32_t now_ms)
{
    memset(s, 0, sizeof *s);
    s->period_ms = period_ms;
    s->warmup_ms = 30000;
    s->sample_ms = 10000;
    s->read_every_ms = 1000;
    s->silence_ms = 5000;
    s->continuous = continuous;
    s->phase = PMS_SLEEPING;
    s->cycle_at = now_ms - period_ms;
}

static bool due(uint32_t now, uint32_t at)
{
    return (int32_t)(now - at) >= 0;
}

static void enter(pms_sched_t *s, pms_phase_t p, uint32_t now)
{
    s->phase = p;
    s->phase_at = now;
}

static void finish(pms_sched_t *s, uint32_t now)
{
    if (s->n == 0) {
        s->pending = PMS_RESULT_FAULT;
        s->faults++;
    } else {
        for (int i = 0; i < 3; i++) s->result[i] = s->sum[i] / (float)s->n;
        s->pending = PMS_RESULT_OK;
    }
    memset(s->sum, 0, sizeof s->sum);
    s->n = 0;
    (void)now;
}

pms_act_t pms_sched_tick(pms_sched_t *s, uint32_t now)
{
    switch (s->phase) {
    case PMS_SLEEPING:
        if (!elapsed(now, s->cycle_at, s->period_ms)) return PMS_ACT_NONE;
        s->cycle_at = now;
        enter(s, PMS_WARMING, now);
        return PMS_ACT_WAKE;
    case PMS_WARMING:
        if (!elapsed(now, s->phase_at, s->warmup_ms)) return PMS_ACT_NONE;
        enter(s, PMS_SAMPLING, now);
        s->last_frame = now;
        s->next_read = now;
        return PMS_ACT_NONE;
    case PMS_SAMPLING:
        if (elapsed(now, s->phase_at, s->sample_ms) || elapsed(now, s->last_frame, s->silence_ms)) {
            finish(s, now);
            if (s->continuous) {
                enter(s, PMS_SAMPLING, now);
                s->last_frame = now;
                s->next_read = now;
                return PMS_ACT_READ;
            }
            enter(s, PMS_SLEEPING, now);
            return PMS_ACT_SLEEP;
        }
        if (due(now, s->next_read)) {
            s->next_read = now + s->read_every_ms;
            return PMS_ACT_READ;
        }
        return PMS_ACT_NONE;
    }
    return PMS_ACT_NONE;
}

void pms_sched_sample(pms_sched_t *s, const pms_sample_t *p, uint32_t now)
{
    if (s->phase != PMS_SAMPLING) return;
    s->last_frame = now;
    s->sum[0] += p->pm1;
    s->sum[1] += p->pm25;
    s->sum[2] += p->pm10;
    s->n++;
}

pms_result_t pms_sched_take(pms_sched_t *s, float *pm1, float *pm25, float *pm10)
{
    pms_result_t r = s->pending;
    if (r == PMS_RESULT_OK) {
        *pm1 = s->result[0];
        *pm25 = s->result[1];
        *pm10 = s->result[2];
    }
    s->pending = PMS_RESULT_NONE;
    return r;
}
