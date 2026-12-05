#include <string.h>

#include "pms5003.h"
#include "unity.h"

static void make_frame(uint16_t pm1, uint16_t pm25, uint16_t pm10, uint8_t f[PMS_FRAME_LEN])
{
    uint16_t w[13] = {pm1, pm25, pm10, pm1, pm25, pm10, 1500, 420, 90, 12, 3, 1, 0};
    f[0] = 0x42;
    f[1] = 0x4D;
    f[2] = 0;
    f[3] = 28;
    for (int i = 0; i < 13; i++) {
        f[4 + 2 * i] = (uint8_t)(w[i] >> 8);
        f[5 + 2 * i] = (uint8_t)w[i];
    }
    uint16_t sum = 0;
    for (int i = 0; i < 30; i++) sum = (uint16_t)(sum + f[i]);
    f[30] = (uint8_t)(sum >> 8);
    f[31] = (uint8_t)sum;
}

static void test_commands_match_datasheet(void)
{
    uint8_t c[PMS_CMD_LEN];
    pms_command(PMS_CMD_MODE, 0, c);
    const uint8_t passive[7] = {0x42, 0x4D, 0xE1, 0x00, 0x00, 0x01, 0x70};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(passive, c, 7);
    pms_command(PMS_CMD_READ, 0, c);
    const uint8_t read[7] = {0x42, 0x4D, 0xE2, 0x00, 0x00, 0x01, 0x71};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(read, c, 7);
    pms_command(PMS_CMD_SLEEP, 0, c);
    const uint8_t sleep[7] = {0x42, 0x4D, 0xE4, 0x00, 0x00, 0x01, 0x73};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(sleep, c, 7);
    pms_command(PMS_CMD_SLEEP, 1, c);
    const uint8_t wake[7] = {0x42, 0x4D, 0xE4, 0x00, 0x01, 0x01, 0x74};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(wake, c, 7);
}

static void test_parse_frame(void)
{
    uint8_t f[PMS_FRAME_LEN];
    make_frame(7, 12, 19, f);
    pms_sample_t s;
    TEST_ASSERT_EQUAL(0, pms_parse(f, &s));
    TEST_ASSERT_EQUAL_UINT16(12, s.pm25);
    TEST_ASSERT_EQUAL_UINT16(19, s.pm10);
    TEST_ASSERT_EQUAL_UINT16(1500, s.n03);
}

static void test_parse_rejects(void)
{
    uint8_t f[PMS_FRAME_LEN];
    pms_sample_t s;
    make_frame(7, 12, 19, f);
    f[31] ^= 1;
    TEST_ASSERT_EQUAL(-3, pms_parse(f, &s));
    make_frame(7, 12, 19, f);
    f[3] = 20;
    TEST_ASSERT_EQUAL(-2, pms_parse(f, &s));
    make_frame(30, 12, 19, f);
    TEST_ASSERT_EQUAL(-4, pms_parse(f, &s));
}

static void test_stream_with_noise_and_bad_frame(void)
{
    uint8_t good[PMS_FRAME_LEN], bad[PMS_FRAME_LEN];
    make_frame(5, 8, 11, good);
    memcpy(bad, good, sizeof bad);
    bad[10] ^= 0x40;
    uint8_t stream[4 + 3 * PMS_FRAME_LEN] = {0x00, 0x42, 0x13, 0x4D};
    memcpy(stream + 4, bad, PMS_FRAME_LEN);
    memcpy(stream + 4 + PMS_FRAME_LEN, good, PMS_FRAME_LEN);
    memcpy(stream + 4 + 2 * PMS_FRAME_LEN, good, PMS_FRAME_LEN);
    pms_rx_t rx = {0};
    pms_sample_t s;
    int got = 0;
    for (size_t i = 0; i < sizeof stream; i++) got += pms_rx_push(&rx, stream[i], &s);
    TEST_ASSERT_EQUAL(2, got);
    TEST_ASSERT_EQUAL_UINT32(1, rx.bad);
    TEST_ASSERT_EQUAL_UINT16(8, s.pm25);
}

static void test_resync_when_frame_starts_inside_garbage(void)
{
    uint8_t good[PMS_FRAME_LEN];
    make_frame(5, 8, 11, good);
    uint8_t stream[10 + PMS_FRAME_LEN] = {0x42, 0x4D, 0, 28, 1, 2, 3, 4, 5, 6};
    memcpy(stream + 10, good, PMS_FRAME_LEN);
    pms_rx_t rx = {0};
    pms_sample_t s;
    int got = 0;
    for (size_t i = 0; i < sizeof stream; i++) got += pms_rx_push(&rx, stream[i], &s);
    TEST_ASSERT_EQUAL(1, got);
}

void run_pms_tests(void)
{
    RUN_TEST(test_commands_match_datasheet);
    RUN_TEST(test_parse_frame);
    RUN_TEST(test_parse_rejects);
    RUN_TEST(test_stream_with_noise_and_bad_frame);
    RUN_TEST(test_resync_when_frame_starts_inside_garbage);
}
