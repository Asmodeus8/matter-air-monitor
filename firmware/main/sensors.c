#include "sensors.h"

#include <string.h>

#include "driver/i2c_master.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "airq.h"
#include "pms5003.h"
#include "pms_sched.h"
#include "scd4x.h"

#define PMS_UART UART_NUM_1
#define SCD_MISSES_BEFORE_FAULT 15

static const char *TAG = "sensors";
static sensors_cb_t s_cb;
static i2c_master_dev_handle_t s_scd;

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static esp_err_t scd_send(const uint8_t *b, size_t n)
{
    return i2c_master_transmit(s_scd, b, n, 100);
}

static esp_err_t scd_command(uint16_t cmd)
{
    uint8_t b[2];
    scd4x_cmd(cmd, b);
    return scd_send(b, sizeof b);
}

static esp_err_t scd_command_arg(uint16_t cmd, uint16_t arg)
{
    uint8_t b[5];
    scd4x_cmd_arg(cmd, arg, b);
    return scd_send(b, sizeof b);
}

static esp_err_t scd_read(uint16_t cmd, uint8_t *out, size_t n)
{
    esp_err_t err = scd_command(cmd);
    if (err != ESP_OK) return err;
    vTaskDelay(pdMS_TO_TICKS(2));
    return i2c_master_receive(s_scd, out, n, 100);
}

static esp_err_t scd_configure(void)
{
    scd_command(SCD4X_STOP_PERIODIC);
    vTaskDelay(pdMS_TO_TICKS(500));
    esp_err_t err = scd_command_arg(SCD4X_SET_TEMP_OFFSET, scd4x_temp_offset_word(CONFIG_AM_TEMP_OFFSET_DC / 10.0f));
    if (err != ESP_OK) return err;
    vTaskDelay(pdMS_TO_TICKS(2));
    err = scd_command_arg(SCD4X_SET_ALTITUDE, CONFIG_AM_ALTITUDE_M);
    if (err != ESP_OK) return err;
    vTaskDelay(pdMS_TO_TICKS(2));
    return scd_command(SCD4X_START_PERIODIC);
}

static void scd_task(void *arg)
{
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = CONFIG_AM_I2C_SDA,
        .scl_io_num = CONFIG_AM_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus));
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = SCD4X_ADDR,
        .scl_speed_hz = 100000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &dev_cfg, &s_scd));

    median3_t med = {0};
    int misses = 0;
    bool faulted = false;
    bool configured = false;
    for (;;) {
        if (!configured) {
            configured = scd_configure() == ESP_OK;
            if (!configured) ESP_LOGW(TAG, "SCD41 not answering");
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
        uint8_t st[3];
        uint16_t status;
        bool got = false;
        if (configured && scd_read(SCD4X_DATA_READY, st, sizeof st) == ESP_OK &&
            scd4x_words(st, sizeof st, &status, 1) == 1 && scd4x_data_ready(status)) {
            uint8_t m[9];
            scd4x_sample_t s;
            if (scd_read(SCD4X_READ_MEASUREMENT, m, sizeof m) == ESP_OK && scd4x_parse_measurement(m, &s) == 0) {
                got = true;
                misses = 0;
                if (faulted) {
                    faulted = false;
                    s_cb.health(SENSOR_CO2, true);
                }
                s_cb.climate(median3_push(&med, s.co2_ppm), s.temp_c, s.rh);
            }
        }
        if (!got && ++misses == SCD_MISSES_BEFORE_FAULT) {
            faulted = true;
            configured = false;
            med = (median3_t){0};
            s_cb.health(SENSOR_CO2, false);
        }
    }
}

static void pms_send(uint8_t cmd, uint16_t data)
{
    uint8_t b[PMS_CMD_LEN];
    pms_command(cmd, data, b);
    uart_write_bytes(PMS_UART, b, sizeof b);
}

static void pms_task(void *arg)
{
    uart_config_t cfg = {
        .baud_rate = 9600,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(PMS_UART, 512, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(PMS_UART, &cfg));
    ESP_ERROR_CHECK(uart_set_pin(PMS_UART, CONFIG_AM_PMS_TX, CONFIG_AM_PMS_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    pms_sched_t sched;
    pms_rx_t rx;
    pms_rx_reset(&rx);
    pms_sched_init(&sched, CONFIG_AM_PM_PERIOD_S * 1000u,
#ifdef CONFIG_AM_PM_CONTINUOUS
                   true,
#else
                   false,
#endif
                   now_ms());
    bool faulted = false;
    for (;;) {
        switch (pms_sched_tick(&sched, now_ms())) {
        case PMS_ACT_WAKE:
            pms_send(PMS_CMD_SLEEP, 1);
            uart_flush_input(PMS_UART);
            pms_rx_reset(&rx);
            break;
        case PMS_ACT_READ:
            pms_send(PMS_CMD_MODE, 0);
            pms_send(PMS_CMD_READ, 0);
            break;
        case PMS_ACT_SLEEP:
            pms_send(PMS_CMD_SLEEP, 0);
            break;
        case PMS_ACT_NONE:
            break;
        }
        uint8_t buf[64];
        int n = uart_read_bytes(PMS_UART, buf, sizeof buf, pdMS_TO_TICKS(100));
        for (int i = 0; i < n; i++) {
            pms_sample_t p;
            if (pms_rx_push(&rx, buf[i], &p)) pms_sched_sample(&sched, &p, now_ms());
        }
        float pm1, pm25, pm10;
        switch (pms_sched_take(&sched, &pm1, &pm25, &pm10)) {
        case PMS_RESULT_OK:
            if (faulted) {
                faulted = false;
                s_cb.health(SENSOR_PM, true);
            }
            s_cb.particles(pm1, pm25, pm10);
            break;
        case PMS_RESULT_FAULT:
            faulted = true;
            s_cb.health(SENSOR_PM, false);
            break;
        case PMS_RESULT_NONE:
            break;
        }
    }
}

void sensors_start(const sensors_cb_t *cb)
{
    s_cb = *cb;
    xTaskCreate(scd_task, "scd41", 4096, NULL, 5, NULL);
    xTaskCreate(pms_task, "pms5003", 4096, NULL, 5, NULL);
}
