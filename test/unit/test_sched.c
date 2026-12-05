#include "pms_sched.h"
#include "unity.h"

static pms_sample_t sample(uint16_t pm25)
{
    pms_sample_t p = {0};
    p.pm1 = (uint16_t)(pm25 / 2);
    p.pm25 = pm25;
    p.pm10 = (uint16_t)(pm25 + 5);
    return p;
}

static void test_duty_cycle(void)
{
    pms_sched_t s;
    pms_sched_init(&s, 300000, false, 0);
    TEST_ASSERT_EQUAL(PMS_ACT_WAKE, pms_sched_tick(&s, 0));
    TEST_ASSERT_EQUAL(PMS_ACT_NONE, pms_sched_tick(&s, 29999));
    TEST_ASSERT_EQUAL(PMS_ACT_NONE, pms_sched_tick(&s, 30000));
    int reads = 0;
    pms_act_t a = PMS_ACT_NONE;
    uint32_t t;
    for (t = 30000; t < 60000; t += 100) {
        a = pms_sched_tick(&s, t);
        if (a == PMS_ACT_READ) {
            reads++;
            pms_sample_t p = sample(10);
            pms_sched_sample(&s, &p, t + 50);
        }
        if (a == PMS_ACT_SLEEP) break;
    }
    TEST_ASSERT_EQUAL(PMS_ACT_SLEEP, a);
    TEST_ASSERT_EQUAL_UINT32(40000, t);
    TEST_ASSERT_EQUAL(10, reads);
    float a1, a25, a10;
    TEST_ASSERT_EQUAL(PMS_RESULT_OK, pms_sched_take(&s, &a1, &a25, &a10));
    TEST_ASSERT_EQUAL_FLOAT(10, a25);
    TEST_ASSERT_EQUAL(PMS_RESULT_NONE, pms_sched_take(&s, &a1, &a25, &a10));
    TEST_ASSERT_EQUAL(PMS_ACT_NONE, pms_sched_tick(&s, 299999));
    TEST_ASSERT_EQUAL(PMS_ACT_WAKE, pms_sched_tick(&s, 300000));
}

static void test_averages_the_window(void)
{
    pms_sched_t s;
    pms_sched_init(&s, 300000, false, 0);
    pms_sched_tick(&s, 0);
    pms_sched_tick(&s, 30000);
    uint16_t vals[] = {8, 12, 10, 14, 6};
    int i = 0;
    for (uint32_t t = 30000; t <= 40000; t += 100) {
        if (pms_sched_tick(&s, t) == PMS_ACT_READ && i < 5) {
            pms_sample_t p = sample(vals[i++]);
            pms_sched_sample(&s, &p, t);
        }
    }
    float a1, a25, a10;
    TEST_ASSERT_EQUAL(PMS_RESULT_OK, pms_sched_take(&s, &a1, &a25, &a10));
    TEST_ASSERT_EQUAL_FLOAT(10, a25);
    TEST_ASSERT_EQUAL_FLOAT(15, a10);
}

static void test_silent_sensor_is_a_fault(void)
{
    pms_sched_t s;
    pms_sched_init(&s, 300000, false, 0);
    pms_sched_tick(&s, 0);
    pms_sched_tick(&s, 30000);
    pms_act_t a = PMS_ACT_NONE;
    uint32_t t;
    for (t = 30000; t < 40000 && a != PMS_ACT_SLEEP; t += 100) a = pms_sched_tick(&s, t);
    TEST_ASSERT_EQUAL(PMS_ACT_SLEEP, a);
    TEST_ASSERT_TRUE(t <= 35100);
    float a1, a25, a10;
    TEST_ASSERT_EQUAL(PMS_RESULT_FAULT, pms_sched_take(&s, &a1, &a25, &a10));
    TEST_ASSERT_EQUAL_UINT32(1, s.faults);
}

static void test_samples_outside_window_are_ignored(void)
{
    pms_sched_t s;
    pms_sched_init(&s, 300000, false, 0);
    pms_sched_tick(&s, 0);
    pms_sample_t p = sample(500);
    pms_sched_sample(&s, &p, 1000);
    TEST_ASSERT_EQUAL_UINT32(0, s.n);
}

static void test_continuous_mode_never_sleeps(void)
{
    pms_sched_t s;
    pms_sched_init(&s, 300000, true, 0);
    int results = 0;
    for (uint32_t t = 0; t < 120000; t += 100) {
        pms_act_t a = pms_sched_tick(&s, t);
        TEST_ASSERT_NOT_EQUAL(PMS_ACT_SLEEP, a);
        if (a == PMS_ACT_READ) {
            pms_sample_t p = sample(20);
            pms_sched_sample(&s, &p, t);
        }
        float a1, a25, a10;
        if (pms_sched_take(&s, &a1, &a25, &a10) == PMS_RESULT_OK) results++;
    }
    TEST_ASSERT_EQUAL(8, results);
}

static void test_wraparound(void)
{
    pms_sched_t s;
    uint32_t t0 = 0xFFFFFFFFu - 35000u;
    pms_sched_init(&s, 300000, false, t0);
    TEST_ASSERT_EQUAL(PMS_ACT_WAKE, pms_sched_tick(&s, t0));
    pms_act_t a = PMS_ACT_NONE;
    for (uint32_t i = 0; i < 60000 && a != PMS_ACT_SLEEP; i += 100) {
        a = pms_sched_tick(&s, t0 + i);
        if (a == PMS_ACT_READ) {
            pms_sample_t p = sample(9);
            pms_sched_sample(&s, &p, t0 + i);
        }
    }
    float a1, a25, a10;
    TEST_ASSERT_EQUAL(PMS_RESULT_OK, pms_sched_take(&s, &a1, &a25, &a10));
    TEST_ASSERT_EQUAL_FLOAT(9, a25);
}

void run_sched_tests(void)
{
    RUN_TEST(test_duty_cycle);
    RUN_TEST(test_averages_the_window);
    RUN_TEST(test_silent_sensor_is_a_fault);
    RUN_TEST(test_samples_outside_window_are_ignored);
    RUN_TEST(test_continuous_mode_never_sleeps);
    RUN_TEST(test_wraparound);
}
