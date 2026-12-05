#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PMS_FRAME_LEN 32
#define PMS_CMD_LEN 7

enum {
    PMS_CMD_READ = 0xE2,
    PMS_CMD_MODE = 0xE1,
    PMS_CMD_SLEEP = 0xE4,
};

typedef struct {
    uint16_t pm1_cf1, pm25_cf1, pm10_cf1;
    uint16_t pm1, pm25, pm10;
    uint16_t n03, n05, n10, n25, n50, n100;
} pms_sample_t;

typedef struct {
    uint8_t buf[PMS_FRAME_LEN];
    size_t len;
    uint32_t good;
    uint32_t bad;
} pms_rx_t;

size_t pms_command(uint8_t cmd, uint16_t data, uint8_t out[PMS_CMD_LEN]);
int pms_parse(const uint8_t f[PMS_FRAME_LEN], pms_sample_t *out);
void pms_rx_reset(pms_rx_t *rx);
bool pms_rx_push(pms_rx_t *rx, uint8_t byte, pms_sample_t *out);

#ifdef __cplusplus
}
#endif
