#include "scd4x.h"
#include "unity.h"

static void test_crc_datasheet_example(void)
{
    const uint8_t d[2] = {0xBE, 0xEF};
    TEST_ASSERT_EQUAL_HEX8(0x92, scd4x_crc(d, 2));
}

static void test_commands(void)
{
    uint8_t b[5];
    TEST_ASSERT_EQUAL(2, scd4x_cmd(SCD4X_START_PERIODIC, b));
    TEST_ASSERT_EQUAL_HEX8(0x21, b[0]);
    TEST_ASSERT_EQUAL_HEX8(0xB1, b[1]);
    TEST_ASSERT_EQUAL(5, scd4x_cmd_arg(SCD4X_SET_ALTITUDE, 0x0028, b));
    const uint8_t exp[5] = {0x24, 0x27, 0x00, 0x28, 0x00};
    uint8_t e[5];
    for (int i = 0; i < 5; i++) e[i] = exp[i];
    e[4] = scd4x_crc(e + 2, 2);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(e, b, 5);
}

static void test_temperature_offset_word(void)
{
    TEST_ASSERT_EQUAL_HEX16(0x0912, scd4x_temp_offset_word(6.2f));
    TEST_ASSERT_EQUAL_HEX16(0, scd4x_temp_offset_word(-3));
    TEST_ASSERT_EQUAL_HEX16(scd4x_temp_offset_word(20), scd4x_temp_offset_word(99));
}

static void test_measurement_datasheet_example(void)
{
    uint8_t m[9] = {0x01, 0xF4, 0, 0x66, 0x67, 0, 0x5E, 0xB9, 0};
    m[2] = scd4x_crc(m, 2);
    m[5] = scd4x_crc(m + 3, 2);
    m[8] = scd4x_crc(m + 6, 2);
    scd4x_sample_t s;
    TEST_ASSERT_EQUAL(0, scd4x_parse_measurement(m, &s));
    TEST_ASSERT_EQUAL_UINT16(500, s.co2_ppm);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 25.0f, s.temp_c);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 37.0f, s.rh);
}

static void test_measurement_rejects_crc_and_zero(void)
{
    uint8_t m[9] = {0x01, 0xF4, 0, 0x66, 0x67, 0, 0x5E, 0xB9, 0};
    m[2] = scd4x_crc(m, 2);
    m[5] = scd4x_crc(m + 3, 2);
    m[8] = (uint8_t)(scd4x_crc(m + 6, 2) ^ 1);
    scd4x_sample_t s;
    TEST_ASSERT_EQUAL(-2, scd4x_parse_measurement(m, &s));
    uint8_t z[9] = {0, 0, 0, 0x66, 0x67, 0, 0x5E, 0xB9, 0};
    z[2] = scd4x_crc(z, 2);
    z[5] = scd4x_crc(z + 3, 2);
    z[8] = scd4x_crc(z + 6, 2);
    TEST_ASSERT_EQUAL(-3, scd4x_parse_measurement(z, &s));
}

static void test_data_ready_bits(void)
{
    TEST_ASSERT_FALSE(scd4x_data_ready(0x8000));
    TEST_ASSERT_TRUE(scd4x_data_ready(0x8006));
    TEST_ASSERT_TRUE(scd4x_data_ready(0x0001));
}

static void test_words_length_checks(void)
{
    uint8_t in[6] = {0};
    uint16_t w[1];
    TEST_ASSERT_EQUAL(-1, scd4x_words(in, 6, w, 1));
    TEST_ASSERT_EQUAL(-1, scd4x_words(in, 5, w, 1));
}

void run_scd4x_tests(void)
{
    RUN_TEST(test_crc_datasheet_example);
    RUN_TEST(test_commands);
    RUN_TEST(test_temperature_offset_word);
    RUN_TEST(test_measurement_datasheet_example);
    RUN_TEST(test_measurement_rejects_crc_and_zero);
    RUN_TEST(test_data_ready_bits);
    RUN_TEST(test_words_length_checks);
}
