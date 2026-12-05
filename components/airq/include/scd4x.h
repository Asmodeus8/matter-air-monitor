#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SCD4X_ADDR 0x62

enum {
    SCD4X_START_PERIODIC = 0x21B1,
    SCD4X_START_LOW_POWER = 0x21AC,
    SCD4X_READ_MEASUREMENT = 0xEC05,
    SCD4X_STOP_PERIODIC = 0x3F86,
    SCD4X_DATA_READY = 0xE4B8,
    SCD4X_SET_TEMP_OFFSET = 0x241D,
    SCD4X_SET_ALTITUDE = 0x2427,
    SCD4X_SET_PRESSURE = 0xE000,
    SCD4X_FORCED_RECAL = 0x362F,
    SCD4X_SET_ASC = 0x2416,
    SCD4X_SERIAL = 0x3682,
    SCD4X_SELF_TEST = 0x3639,
    SCD4X_PERSIST = 0x3615,
    SCD4X_REINIT = 0x3646,
};

typedef struct {
    uint16_t co2_ppm;
    float temp_c;
    float rh;
} scd4x_sample_t;

uint8_t scd4x_crc(const uint8_t *data, size_t n);
size_t scd4x_cmd(uint16_t cmd, uint8_t out[2]);
size_t scd4x_cmd_arg(uint16_t cmd, uint16_t arg, uint8_t out[5]);
uint16_t scd4x_temp_offset_word(float offset_c);
int scd4x_words(const uint8_t *in, size_t n, uint16_t *words, size_t max_words);
bool scd4x_data_ready(uint16_t status);
int scd4x_parse_measurement(const uint8_t in[9], scd4x_sample_t *out);

#ifdef __cplusplus
}
#endif
