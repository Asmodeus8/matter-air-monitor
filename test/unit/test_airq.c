#include <math.h>

#include "airq.h"
#include "unity.h"

static void test_pm25_breakpoints(void)
{
    TEST_ASSERT_EQUAL(AQ_GOOD, aq_raw_level(AQ_PM25_BOUNDS, 0));
    TEST_ASSERT_EQUAL(AQ_GOOD, aq_raw_level(AQ_PM25_BOUNDS, 9.0f));
    TEST_ASSERT_EQUAL(AQ_FAIR, aq_raw_level(AQ_PM25_BOUNDS, 9.1f));
    TEST_ASSERT_EQUAL(AQ_MODERATE, aq_raw_level(AQ_PM25_BOUNDS, 55.4f));
    TEST_ASSERT_EQUAL(AQ_POOR, aq_raw_level(AQ_PM25_BOUNDS, 100));
    TEST_ASSERT_EQUAL(AQ_VERY_POOR, aq_raw_level(AQ_PM25_BOUNDS, 200));
    TEST_ASSERT_EQUAL(AQ_EXTREMELY_POOR, aq_raw_level(AQ_PM25_BOUNDS, 400));
    TEST_ASSERT_EQUAL(AQ_UNKNOWN, aq_raw_level(AQ_PM25_BOUNDS, NAN));
    TEST_ASSERT_EQUAL(AQ_UNKNOWN, aq_raw_level(AQ_PM25_BOUNDS, -1));
}

static void test_co2_breakpoints(void)
{
    TEST_ASSERT_EQUAL(AQ_GOOD, aq_raw_level(AQ_CO2_BOUNDS, 420));
    TEST_ASSERT_EQUAL(AQ_FAIR, aq_raw_level(AQ_CO2_BOUNDS, 950));
    TEST_ASSERT_EQUAL(AQ_MODERATE, aq_raw_level(AQ_CO2_BOUNDS, 1200));
    TEST_ASSERT_EQUAL(AQ_POOR, aq_raw_level(AQ_CO2_BOUNDS, 1800));
    TEST_ASSERT_EQUAL(AQ_EXTREMELY_POOR, aq_raw_level(AQ_CO2_BOUNDS, 6000));
}

static void test_rises_immediately_falls_with_hysteresis(void)
{
    aq_scale_t s;
    aq_scale_init(&s, AQ_CO2_BOUNDS, 0.05f);
    TEST_ASSERT_EQUAL(AQ_GOOD, aq_scale_update(&s, 700));
    TEST_ASSERT_EQUAL(AQ_FAIR, aq_scale_update(&s, 801));
    TEST_ASSERT_EQUAL(AQ_FAIR, aq_scale_update(&s, 790));
    TEST_ASSERT_EQUAL(AQ_FAIR, aq_scale_update(&s, 765));
    TEST_ASSERT_EQUAL(AQ_GOOD, aq_scale_update(&s, 760));
}

static void test_no_flapping_around_a_boundary(void)
{
    aq_scale_t s;
    aq_scale_init(&s, AQ_CO2_BOUNDS, 0.05f);
    int changes = 0;
    aq_level_t last = aq_scale_update(&s, 800);
    for (int i = 0; i < 200; i++) {
        float v = 800.0f + ((i % 2) ? 12.0f : -12.0f);
        aq_level_t l = aq_scale_update(&s, v);
        if (l != last) changes++;
        last = l;
    }
    TEST_ASSERT_EQUAL(1, changes);
}

static void test_big_drop_skips_levels(void)
{
    aq_scale_t s;
    aq_scale_init(&s, AQ_PM25_BOUNDS, 0.1f);
    aq_scale_update(&s, 300);
    TEST_ASSERT_EQUAL(AQ_GOOD, aq_scale_update(&s, 4));
}

static void test_unknown_and_recovery(void)
{
    aq_scale_t s;
    aq_scale_init(&s, AQ_PM25_BOUNDS, 0.1f);
    aq_scale_update(&s, 60);
    TEST_ASSERT_EQUAL(AQ_UNKNOWN, aq_scale_update(&s, NAN));
    TEST_ASSERT_EQUAL(AQ_GOOD, aq_scale_update(&s, 5));
}

static void test_worst_and_concentration_levels(void)
{
    TEST_ASSERT_EQUAL(AQ_POOR, aq_worst(AQ_GOOD, AQ_POOR));
    TEST_ASSERT_EQUAL(AQ_FAIR, aq_worst(AQ_UNKNOWN, AQ_FAIR));
    TEST_ASSERT_EQUAL(CONC_LOW, aq_conc_level(AQ_FAIR));
    TEST_ASSERT_EQUAL(CONC_MEDIUM, aq_conc_level(AQ_MODERATE));
    TEST_ASSERT_EQUAL(CONC_HIGH, aq_conc_level(AQ_VERY_POOR));
    TEST_ASSERT_EQUAL(CONC_CRITICAL, aq_conc_level(AQ_EXTREMELY_POOR));
    TEST_ASSERT_EQUAL(CONC_UNKNOWN, aq_conc_level(AQ_UNKNOWN));
    TEST_ASSERT_EQUAL_STRING("very poor", aq_name(AQ_VERY_POOR));
}

static void test_median3_rejects_a_spike(void)
{
    median3_t m = {0};
    median3_push(&m, 612);
    median3_push(&m, 615);
    TEST_ASSERT_EQUAL_FLOAT(615, median3_push(&m, 3100));
    TEST_ASSERT_EQUAL_FLOAT(618, median3_push(&m, 618));
    TEST_ASSERT_EQUAL_FLOAT(620, median3_push(&m, 620));
}

void run_airq_tests(void)
{
    RUN_TEST(test_pm25_breakpoints);
    RUN_TEST(test_co2_breakpoints);
    RUN_TEST(test_rises_immediately_falls_with_hysteresis);
    RUN_TEST(test_no_flapping_around_a_boundary);
    RUN_TEST(test_big_drop_skips_levels);
    RUN_TEST(test_unknown_and_recovery);
    RUN_TEST(test_worst_and_concentration_levels);
    RUN_TEST(test_median3_rejects_a_spike);
}
