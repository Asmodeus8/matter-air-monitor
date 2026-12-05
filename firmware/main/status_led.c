#include "status_led.h"

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/timers.h"
#include "led_strip.h"

static led_strip_handle_t s_strip;
static SemaphoreHandle_t s_lock;
static TimerHandle_t s_blink;
static int s_level;
static bool s_identify;
static bool s_phase;

static const uint8_t COLORS[7][3] = {
    {0, 0, 12},
    {0, 40, 0},
    {18, 36, 0},
    {40, 30, 0},
    {48, 14, 0},
    {48, 0, 0},
    {30, 0, 30},
};

static void show(void)
{
    if (!s_strip) return;
    if (s_identify) {
        uint8_t v = s_phase ? 60 : 0;
        led_strip_set_pixel(s_strip, 0, v, v, v);
    } else {
        const uint8_t *c = COLORS[s_level];
        led_strip_set_pixel(s_strip, 0, c[0], c[1], c[2]);
    }
    led_strip_refresh(s_strip);
}

static void blink(TimerHandle_t t)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_phase = !s_phase;
    show();
    xSemaphoreGive(s_lock);
}

void status_led_init(int gpio)
{
    s_lock = xSemaphoreCreateMutex();
    led_strip_config_t strip = {
        .strip_gpio_num = gpio,
        .max_leds = 1,
        .led_model = LED_MODEL_WS2812,
        .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB,
    };
    led_strip_rmt_config_t rmt = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10 * 1000 * 1000,
    };
    if (led_strip_new_rmt_device(&strip, &rmt, &s_strip) != ESP_OK) s_strip = NULL;
    s_blink = xTimerCreate("identify", pdMS_TO_TICKS(250), pdTRUE, NULL, blink);
    show();
}

void status_led_level(int aq_level)
{
    if (aq_level < 0 || aq_level > 6) aq_level = 0;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_level = aq_level;
    show();
    xSemaphoreGive(s_lock);
}

void status_led_identify(bool on)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_identify = on;
    s_phase = true;
    show();
    xSemaphoreGive(s_lock);
    if (on) {
        xTimerStart(s_blink, 0);
    } else {
        xTimerStop(s_blink, 0);
    }
}
