#include "pms5003.h"

#include <string.h>

static uint16_t be16(const uint8_t *p)
{
    return (uint16_t)((p[0] << 8) | p[1]);
}

size_t pms_command(uint8_t cmd, uint16_t data, uint8_t out[PMS_CMD_LEN])
{
    out[0] = 0x42;
    out[1] = 0x4D;
    out[2] = cmd;
    out[3] = (uint8_t)(data >> 8);
    out[4] = (uint8_t)data;
    uint16_t sum = 0;
    for (int i = 0; i < 5; i++) sum = (uint16_t)(sum + out[i]);
    out[5] = (uint8_t)(sum >> 8);
    out[6] = (uint8_t)sum;
    return PMS_CMD_LEN;
}

int pms_parse(const uint8_t f[PMS_FRAME_LEN], pms_sample_t *out)
{
    if (f[0] != 0x42 || f[1] != 0x4D) return -1;
    if (be16(f + 2) != 28) return -2;
    uint16_t sum = 0;
    for (int i = 0; i < 30; i++) sum = (uint16_t)(sum + f[i]);
    if (sum != be16(f + 30)) return -3;
    uint16_t w[12];
    for (int i = 0; i < 12; i++) w[i] = be16(f + 4 + 2 * i);
    if (w[3] > w[4] || w[4] > w[5] || w[5] > 1000) return -4;
    *out = (pms_sample_t){w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11]};
    return 0;
}

void pms_rx_reset(pms_rx_t *rx)
{
    rx->len = 0;
}

bool pms_rx_push(pms_rx_t *rx, uint8_t byte, pms_sample_t *out)
{
    if (rx->len == 0 && byte != 0x42) return false;
    if (rx->len == 1 && byte != 0x4D) {
        rx->len = byte == 0x42 ? 1 : 0;
        return false;
    }
    rx->buf[rx->len++] = byte;
    if (rx->len < PMS_FRAME_LEN) return false;
    rx->len = 0;
    if (pms_parse(rx->buf, out) == 0) {
        rx->good++;
        return true;
    }
    rx->bad++;
    for (size_t i = 1; i < PMS_FRAME_LEN - 1; i++) {
        if (rx->buf[i] == 0x42 && rx->buf[i + 1] == 0x4D) {
            rx->len = PMS_FRAME_LEN - i;
            memmove(rx->buf, rx->buf + i, rx->len);
            break;
        }
    }
    return false;
}
