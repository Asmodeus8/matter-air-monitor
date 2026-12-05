#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    AQ_UNKNOWN = 0,
    AQ_GOOD = 1,
    AQ_FAIR = 2,
    AQ_MODERATE = 3,
    AQ_POOR = 4,
    AQ_VERY_POOR = 5,
    AQ_EXTREMELY_POOR = 6,
} aq_level_t;

typedef enum {
    CONC_UNKNOWN = 0,
    CONC_LOW = 1,
    CONC_MEDIUM = 2,
    CONC_HIGH = 3,
    CONC_CRITICAL = 4,
} conc_level_t;

typedef struct {
    float bounds[5];
    float hysteresis;
    aq_level_t level;
} aq_scale_t;

extern const float AQ_PM25_BOUNDS[5];
extern const float AQ_PM10_BOUNDS[5];
extern const float AQ_CO2_BOUNDS[5];

void aq_scale_init(aq_scale_t *s, const float bounds[5], float hysteresis);
aq_level_t aq_raw_level(const float bounds[5], float value);
aq_level_t aq_scale_update(aq_scale_t *s, float value);
aq_level_t aq_worst(aq_level_t a, aq_level_t b);
conc_level_t aq_conc_level(aq_level_t level);
const char *aq_name(aq_level_t level);

typedef struct {
    float v[3];
    int n;
    int i;
} median3_t;

float median3_push(median3_t *m, float value);

#ifdef __cplusplus
}
#endif
