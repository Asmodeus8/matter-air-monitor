#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { SENSOR_CO2, SENSOR_PM } sensor_id_t;

typedef struct {
    void (*climate)(float co2_ppm, float temp_c, float rh);
    void (*particles)(float pm1, float pm25, float pm10);
    void (*health)(sensor_id_t sensor, bool ok);
} sensors_cb_t;

void sensors_start(const sensors_cb_t *cb);

#ifdef __cplusplus
}
#endif
