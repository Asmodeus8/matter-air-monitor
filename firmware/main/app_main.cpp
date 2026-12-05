#include <cmath>

#include <app/server/CommissioningWindowManager.h>
#include <app/server/Server.h>
#include <button_gpio.h>
#include <esp_err.h>
#include <esp_log.h>
#include <esp_matter.h>
#include <esp_matter_ota.h>
#include <nvs_flash.h>

#include <app_openthread_config.h>
#include <app_reset.h>
#include <common_macros.h>
#include <iot_button.h>

#include "airq.h"
#include "sensors.h"
#include "status_led.h"

static const char *TAG = "air-monitor";

using namespace esp_matter;
using namespace chip::app::Clusters;

namespace co2 = cluster::carbon_dioxide_concentration_measurement;
namespace pm1 = cluster::pm1_concentration_measurement;
namespace pm25 = cluster::pm25_concentration_measurement;
namespace pm10 = cluster::pm10_concentration_measurement;

static constexpr uint32_t kMeasuredValue = CarbonDioxideConcentrationMeasurement::Attributes::MeasuredValue::Id;
static constexpr uint32_t kMinMeasured = CarbonDioxideConcentrationMeasurement::Attributes::MinMeasuredValue::Id;
static constexpr uint32_t kMaxMeasured = CarbonDioxideConcentrationMeasurement::Attributes::MaxMeasuredValue::Id;
static constexpr uint32_t kUnit = CarbonDioxideConcentrationMeasurement::Attributes::MeasurementUnit::Id;
static constexpr uint32_t kLevel = CarbonDioxideConcentrationMeasurement::Attributes::LevelValue::Id;
static constexpr uint8_t kUnitPpm = 0;
static constexpr uint8_t kUnitUgm3 = 4;

static uint16_t s_ep;
static aq_scale_t s_co2_scale, s_pm25_scale, s_pm10_scale;
static aq_level_t s_overall = AQ_UNKNOWN;

static void set(uint32_t cluster, uint32_t attr, esp_matter_attr_val_t val)
{
    attribute::update(s_ep, cluster, attr, &val);
}

static void set_float(uint32_t cluster, uint32_t attr, float v)
{
    set(cluster, attr, esp_matter_nullable_float(v));
}

static void set_null_float(uint32_t cluster, uint32_t attr)
{
    set(cluster, attr, esp_matter_nullable_float(nullable<float>()));
}

static void refresh_overall()
{
    aq_level_t level = aq_worst(s_co2_scale.level, aq_worst(s_pm25_scale.level, s_pm10_scale.level));
    if (level == s_overall) return;
    s_overall = level;
    set(AirQuality::Id, AirQuality::Attributes::AirQuality::Id, esp_matter_enum8(level));
    status_led_level(level);
    ESP_LOGI(TAG, "air quality: %s", aq_name(level));
}

static void on_climate(float co2_ppm, float temp_c, float rh)
{
    chip::DeviceLayer::SystemLayer().ScheduleLambda([co2_ppm, temp_c, rh]() {
        aq_level_t level = aq_scale_update(&s_co2_scale, co2_ppm);
        set_float(CarbonDioxideConcentrationMeasurement::Id, kMeasuredValue, co2_ppm);
        set(CarbonDioxideConcentrationMeasurement::Id, kLevel, esp_matter_enum8(aq_conc_level(level)));
        set(TemperatureMeasurement::Id, TemperatureMeasurement::Attributes::MeasuredValue::Id,
            esp_matter_nullable_int16(static_cast<int16_t>(temp_c * 100)));
        set(RelativeHumidityMeasurement::Id, RelativeHumidityMeasurement::Attributes::MeasuredValue::Id,
            esp_matter_nullable_uint16(static_cast<uint16_t>(rh * 100)));
        refresh_overall();
    });
}

static void on_particles(float v1, float v25, float v10)
{
    chip::DeviceLayer::SystemLayer().ScheduleLambda([v1, v25, v10]() {
        aq_level_t l25 = aq_scale_update(&s_pm25_scale, v25);
        aq_level_t l10 = aq_scale_update(&s_pm10_scale, v10);
        set_float(Pm1ConcentrationMeasurement::Id, kMeasuredValue, v1);
        set_float(Pm25ConcentrationMeasurement::Id, kMeasuredValue, v25);
        set(Pm25ConcentrationMeasurement::Id, kLevel, esp_matter_enum8(aq_conc_level(l25)));
        set_float(Pm10ConcentrationMeasurement::Id, kMeasuredValue, v10);
        set(Pm10ConcentrationMeasurement::Id, kLevel, esp_matter_enum8(aq_conc_level(l10)));
        refresh_overall();
    });
}

static void on_health(sensor_id_t sensor, bool ok)
{
    ESP_LOGW(TAG, "%s sensor %s", sensor == SENSOR_CO2 ? "CO2" : "PM", ok ? "recovered" : "not responding");
    if (ok) return;
    chip::DeviceLayer::SystemLayer().ScheduleLambda([sensor]() {
        if (sensor == SENSOR_CO2) {
            aq_scale_update(&s_co2_scale, NAN);
            set_null_float(CarbonDioxideConcentrationMeasurement::Id, kMeasuredValue);
            set(CarbonDioxideConcentrationMeasurement::Id, kLevel, esp_matter_enum8(CONC_UNKNOWN));
            set(TemperatureMeasurement::Id, TemperatureMeasurement::Attributes::MeasuredValue::Id,
                esp_matter_nullable_int16(nullable<int16_t>()));
            set(RelativeHumidityMeasurement::Id, RelativeHumidityMeasurement::Attributes::MeasuredValue::Id,
                esp_matter_nullable_uint16(nullable<uint16_t>()));
        } else {
            aq_scale_update(&s_pm25_scale, NAN);
            aq_scale_update(&s_pm10_scale, NAN);
            for (uint32_t id : {Pm1ConcentrationMeasurement::Id, Pm25ConcentrationMeasurement::Id,
                                Pm10ConcentrationMeasurement::Id}) {
                set_null_float(id, kMeasuredValue);
            }
            set(Pm25ConcentrationMeasurement::Id, kLevel, esp_matter_enum8(CONC_UNKNOWN));
            set(Pm10ConcentrationMeasurement::Id, kLevel, esp_matter_enum8(CONC_UNKNOWN));
        }
        refresh_overall();
    });
}

static void init_attr(cluster_t *cluster, uint32_t id, esp_matter_attr_val_t val)
{
    attribute_t *a = attribute::get(cluster, id);
    if (a) attribute::set_val(a, &val);
}

static void describe_concentration(cluster_t *cluster, uint8_t unit, float max)
{
    ABORT_APP_ON_FAILURE(cluster != nullptr, ESP_LOGE(TAG, "Failed to create concentration cluster"));
    init_attr(cluster, kUnit, esp_matter_enum8(unit));
    init_attr(cluster, kMeasuredValue, esp_matter_nullable_float(nullable<float>()));
    init_attr(cluster, kMinMeasured, esp_matter_nullable_float(0));
    init_attr(cluster, kMaxMeasured, esp_matter_nullable_float(max));
}

#define LEVELS(ns)                                                                                       \
    (ns::feature::numeric_measurement::get_id() | ns::feature::level_indication::get_id() |              \
     ns::feature::medium_level::get_id() | ns::feature::critical_level::get_id())

static void build_endpoint(node_t *node)
{
    endpoint::air_quality_sensor::config_t aq_config;
    endpoint_t *ep = endpoint::air_quality_sensor::create(node, &aq_config, ENDPOINT_FLAG_NONE, nullptr);
    ABORT_APP_ON_FAILURE(ep != nullptr, ESP_LOGE(TAG, "Failed to create air quality endpoint"));
    s_ep = endpoint::get_id(ep);

    cluster_t *aq = cluster::get(ep, AirQuality::Id);
    cluster::air_quality::feature::fair::add(aq);
    cluster::air_quality::feature::moderate::add(aq);
    cluster::air_quality::feature::very_poor::add(aq);
    cluster::air_quality::feature::extremely_poor::add(aq);

    co2::config_t co2_config;
    co2_config.feature_flags = LEVELS(co2);
    describe_concentration(co2::create(ep, &co2_config, CLUSTER_FLAG_SERVER), kUnitPpm, 40000);

    pm1::config_t pm1_config;
    pm1_config.feature_flags = pm1::feature::numeric_measurement::get_id();
    describe_concentration(pm1::create(ep, &pm1_config, CLUSTER_FLAG_SERVER), kUnitUgm3, 1000);

    pm25::config_t pm25_config;
    pm25_config.feature_flags = LEVELS(pm25);
    describe_concentration(pm25::create(ep, &pm25_config, CLUSTER_FLAG_SERVER), kUnitUgm3, 1000);

    pm10::config_t pm10_config;
    pm10_config.feature_flags = LEVELS(pm10);
    describe_concentration(pm10::create(ep, &pm10_config, CLUSTER_FLAG_SERVER), kUnitUgm3, 1000);

    cluster::temperature_measurement::config_t temp_config;
    temp_config.min_measured_value = nullable<int16_t>(-1000);
    temp_config.max_measured_value = nullable<int16_t>(6000);
    cluster::temperature_measurement::create(ep, &temp_config, CLUSTER_FLAG_SERVER);

    cluster::relative_humidity_measurement::config_t rh_config;
    rh_config.min_measured_value = nullable<uint16_t>(0);
    rh_config.max_measured_value = nullable<uint16_t>(10000);
    cluster::relative_humidity_measurement::create(ep, &rh_config, CLUSTER_FLAG_SERVER);
}

static void open_commissioning_window_if_necessary()
{
    VerifyOrReturn(chip::Server::GetInstance().GetFabricTable().FabricCount() == 0);
    chip::CommissioningWindowManager &mgr = chip::Server::GetInstance().GetCommissioningWindowManager();
    VerifyOrReturn(!mgr.IsCommissioningWindowOpen());
    CHIP_ERROR err = mgr.OpenBasicCommissioningWindow(chip::System::Clock::Seconds16(300),
                                                      chip::CommissioningWindowAdvertisement::kDnssdOnly);
    if (err != CHIP_NO_ERROR) {
        ESP_LOGE(TAG, "Failed to open commissioning window, err:%" CHIP_ERROR_FORMAT, err.Format());
    }
}

static void app_event_cb(const ChipDeviceEvent *event, intptr_t arg)
{
    switch (event->Type) {
    case chip::DeviceLayer::DeviceEventType::kCommissioningComplete:
        ESP_LOGI(TAG, "Commissioning complete");
        break;
    case chip::DeviceLayer::DeviceEventType::kFailSafeTimerExpired:
        ESP_LOGI(TAG, "Commissioning failed, fail-safe timer expired");
        break;
    case chip::DeviceLayer::DeviceEventType::kFabricRemoved:
        open_commissioning_window_if_necessary();
        break;
    default:
        break;
    }
}

static esp_err_t app_identification_cb(identification::callback_type_t type, uint16_t endpoint_id, uint8_t effect_id,
                                       uint8_t effect_variant, void *priv_data)
{
    if (type == identification::START) status_led_identify(true);
    if (type == identification::STOP) status_led_identify(false);
    return ESP_OK;
}

static esp_err_t app_attribute_update_cb(attribute::callback_type_t type, uint16_t endpoint_id, uint32_t cluster_id,
                                         uint32_t attribute_id, esp_matter_attr_val_t *val, void *priv_data)
{
    return ESP_OK;
}

static esp_err_t factory_reset_button_register()
{
    button_config_t config = {};
    config.long_press_time = 5000;
    button_gpio_config_t gpio_config = {};
    gpio_config.gpio_num = CONFIG_AM_BUTTON_GPIO;
    gpio_config.active_level = 0;
    button_handle_t button = nullptr;
    esp_err_t err = iot_button_new_gpio_device(&config, &gpio_config, &button);
    VerifyOrReturnError(err == ESP_OK, err);
    return app_reset_button_register(button);
}

extern "C" void app_main()
{
    nvs_flash_init();
    status_led_init(CONFIG_AM_LED_GPIO);

    aq_scale_init(&s_co2_scale, AQ_CO2_BOUNDS, 0.05f);
    aq_scale_init(&s_pm25_scale, AQ_PM25_BOUNDS, 0.1f);
    aq_scale_init(&s_pm10_scale, AQ_PM10_BOUNDS, 0.1f);

    esp_err_t err = factory_reset_button_register();
    ABORT_APP_ON_FAILURE(err == ESP_OK, ESP_LOGE(TAG, "Failed to initialise reset button, err:%d", err));

    node::config_t node_config;
    node_t *node = node::create(&node_config, app_attribute_update_cb, app_identification_cb);
    ABORT_APP_ON_FAILURE(node != nullptr, ESP_LOGE(TAG, "Failed to create Matter node"));
    build_endpoint(node);

#if CHIP_DEVICE_CONFIG_ENABLE_THREAD
    esp_openthread_platform_config_t config = {
        .radio_config = ESP_OPENTHREAD_DEFAULT_RADIO_CONFIG(),
        .host_config = ESP_OPENTHREAD_DEFAULT_HOST_CONFIG(),
        .port_config = ESP_OPENTHREAD_DEFAULT_PORT_CONFIG(),
    };
    set_openthread_platform_config(&config);
#endif

    err = esp_matter::start(app_event_cb);
    ABORT_APP_ON_FAILURE(err == ESP_OK, ESP_LOGE(TAG, "Failed to start Matter, err:%d", err));

    static const sensors_cb_t cb = {
        .climate = on_climate,
        .particles = on_particles,
        .health = on_health,
    };
    sensors_start(&cb);
}
