#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void status_led_init(int gpio);
void status_led_level(int aq_level);
void status_led_identify(bool on);

#ifdef __cplusplus
}
#endif
