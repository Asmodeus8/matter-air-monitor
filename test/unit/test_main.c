#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

void run_scd4x_tests(void);
void run_pms_tests(void);
void run_airq_tests(void);
void run_sched_tests(void);

int main(void)
{
    UNITY_BEGIN();
    run_scd4x_tests();
    run_pms_tests();
    run_airq_tests();
    run_sched_tests();
    return UNITY_END();
}
