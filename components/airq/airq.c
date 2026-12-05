#include "airq.h"

#include <math.h>

const float AQ_PM25_BOUNDS[5] = {9.0f, 35.4f, 55.4f, 125.4f, 225.4f};
const float AQ_PM10_BOUNDS[5] = {54.0f, 154.0f, 254.0f, 354.0f, 424.0f};
const float AQ_CO2_BOUNDS[5] = {800.0f, 1000.0f, 1400.0f, 2000.0f, 5000.0f};

void aq_scale_init(aq_scale_t *s, const float bounds[5], float hysteresis)
{
    for (int i = 0; i < 5; i++) s->bounds[i] = bounds[i];
    s->hysteresis = hysteresis;
    s->level = AQ_UNKNOWN;
}

aq_level_t aq_raw_level(const float bounds[5], float value)
{
    if (isnan(value) || value < 0) return AQ_UNKNOWN;
    for (int i = 0; i < 5; i++) {
        if (value <= bounds[i]) return (aq_level_t)(i + 1);
    }
    return AQ_EXTREMELY_POOR;
}

aq_level_t aq_scale_update(aq_scale_t *s, float value)
{
    aq_level_t raw = aq_raw_level(s->bounds, value);
    if (raw == AQ_UNKNOWN || s->level == AQ_UNKNOWN || raw >= s->level) {
        s->level = raw;
        return s->level;
    }
    aq_level_t held = aq_raw_level(s->bounds, value * (1.0f + s->hysteresis));
    if (held < s->level) s->level = held;
    return s->level;
}

aq_level_t aq_worst(aq_level_t a, aq_level_t b)
{
    return a > b ? a : b;
}

conc_level_t aq_conc_level(aq_level_t level)
{
    switch (level) {
    case AQ_GOOD:
    case AQ_FAIR: return CONC_LOW;
    case AQ_MODERATE: return CONC_MEDIUM;
    case AQ_POOR:
    case AQ_VERY_POOR: return CONC_HIGH;
    case AQ_EXTREMELY_POOR: return CONC_CRITICAL;
    default: return CONC_UNKNOWN;
    }
}

const char *aq_name(aq_level_t level)
{
    static const char *names[] = {"unknown", "good", "fair", "moderate", "poor", "very poor", "extremely poor"};
    return names[level <= AQ_EXTREMELY_POOR ? level : 0];
}

float median3_push(median3_t *m, float value)
{
    m->v[m->i] = value;
    m->i = (m->i + 1) % 3;
    if (m->n < 3) m->n++;
    if (m->n == 1) return m->v[0];
    if (m->n == 2) return (m->v[0] + m->v[1]) / 2;
    float a = m->v[0], b = m->v[1], c = m->v[2];
    if ((a <= b && b <= c) || (c <= b && b <= a)) return b;
    if ((b <= a && a <= c) || (c <= a && a <= b)) return a;
    return c;
}
