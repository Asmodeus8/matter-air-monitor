#include "scd4x.h"

uint8_t scd4x_crc(const uint8_t *data, size_t n)
{
    uint8_t crc = 0xFF;
    for (size_t i = 0; i < n; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) crc = (uint8_t)((crc & 0x80) ? (crc << 1) ^ 0x31 : crc << 1);
    }
    return crc;
}

size_t scd4x_cmd(uint16_t cmd, uint8_t out[2])
{
    out[0] = (uint8_t)(cmd >> 8);
    out[1] = (uint8_t)cmd;
    return 2;
}

size_t scd4x_cmd_arg(uint16_t cmd, uint16_t arg, uint8_t out[5])
{
    scd4x_cmd(cmd, out);
    out[2] = (uint8_t)(arg >> 8);
    out[3] = (uint8_t)arg;
    out[4] = scd4x_crc(out + 2, 2);
    return 5;
}

uint16_t scd4x_temp_offset_word(float offset_c)
{
    if (offset_c < 0) offset_c = 0;
    if (offset_c > 20) offset_c = 20;
    return (uint16_t)(offset_c * 65535.0f / 175.0f + 0.5f);
}

int scd4x_words(const uint8_t *in, size_t n, uint16_t *words, size_t max_words)
{
    if (n % 3 || n / 3 > max_words) return -1;
    for (size_t i = 0; i < n / 3; i++) {
        const uint8_t *p = in + i * 3;
        if (scd4x_crc(p, 2) != p[2]) return -2;
        words[i] = (uint16_t)((p[0] << 8) | p[1]);
    }
    return (int)(n / 3);
}

bool scd4x_data_ready(uint16_t status)
{
    return (status & 0x07FF) != 0;
}

int scd4x_parse_measurement(const uint8_t in[9], scd4x_sample_t *out)
{
    uint16_t w[3];
    int r = scd4x_words(in, 9, w, 3);
    if (r < 0) return r;
    if (w[0] == 0) return -3;
    out->co2_ppm = w[0];
    out->temp_c = -45.0f + 175.0f * (float)w[1] / 65535.0f;
    out->rh = 100.0f * (float)w[2] / 65535.0f;
    return 0;
}
