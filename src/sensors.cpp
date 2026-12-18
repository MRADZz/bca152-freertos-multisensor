#include "sensors.h"

#include <stdint.h>

#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "sensors";

constexpr adc_unit_t kLdrAdcUnit = ADC_UNIT_1;
constexpr adc_channel_t kLdrAdcChannel = ADC_CHANNEL_6;  // GPIO34
constexpr int kLdrOversamples = 16;
constexpr int kAdcMaxRaw = 4095;

static adc_oneshot_unit_handle_t s_adc_handle = nullptr;
static portMUX_TYPE s_dht_mux = portMUX_INITIALIZER_UNLOCKED;

static int64_t wait_for_level(gpio_num_t pin, int level, int64_t timeout_us)
{
    const int64_t start = esp_timer_get_time();
    while (gpio_get_level(pin) == level) {
        if ((esp_timer_get_time() - start) > timeout_us) {
            return -1;
        }
    }
    return esp_timer_get_time() - start;
}

esp_err_t sensors_init(void)
{
    // Configure DHT22 data pin (idle HIGH via internal pull-up in simulation)
    gpio_config_t dht_cfg = {};
    dht_cfg.pin_bit_mask = (1ULL << static_cast<uint32_t>(kDht22Pin));
    dht_cfg.mode = GPIO_MODE_INPUT;
    dht_cfg.pull_up_en = GPIO_PULLUP_ENABLE;
    dht_cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    dht_cfg.intr_type = GPIO_INTR_DISABLE;

    esp_err_t err = gpio_config(&dht_cfg);
    if (err != ESP_OK) {
        return err;
    }

    // Configure LDR analog input on ADC1_CH6 (GPIO34)
    adc_oneshot_unit_init_cfg_t unit_cfg = {};
    unit_cfg.unit_id = kLdrAdcUnit;

    err = adc_oneshot_new_unit(&unit_cfg, &s_adc_handle);
    if (err != ESP_OK) {
        return err;
    }

    adc_oneshot_chan_cfg_t chan_cfg = {};
    chan_cfg.bitwidth = ADC_BITWIDTH_DEFAULT;
    chan_cfg.atten = ADC_ATTEN_DB_12;

    err = adc_oneshot_config_channel(s_adc_handle, kLdrAdcChannel, &chan_cfg);
    if (err != ESP_OK) {
        return err;
    }

    ESP_LOGI(TAG, "DHT22 (GPIO%d) and LDR (ADC1_CH6 / GPIO34) initialized",
             static_cast<int>(kDht22Pin));
    return ESP_OK;
}

esp_err_t sensors_read_dht22(Dht22Reading *out)
{
    if (out == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t data[5] = {0};

    // Host start pulse: pull LOW >= 1 ms, then release HIGH for 30 us
    gpio_set_direction(kDht22Pin, GPIO_MODE_OUTPUT);
    gpio_set_level(kDht22Pin, 0);
    esp_rom_delay_us(2000);
    gpio_set_level(kDht22Pin, 1);
    esp_rom_delay_us(30);
    gpio_set_direction(kDht22Pin, GPIO_MODE_INPUT);

    esp_err_t status = ESP_OK;

    taskENTER_CRITICAL(&s_dht_mux);

    // Sensor response: ~80 us LOW followed by ~80 us HIGH
    if (wait_for_level(kDht22Pin, 1, 100) < 0 ||
        wait_for_level(kDht22Pin, 0, 120) < 0 ||
        wait_for_level(kDht22Pin, 1, 120) < 0) {
        status = ESP_ERR_TIMEOUT;
    } else {
        for (int i = 0; i < 40; i++) {
            if (wait_for_level(kDht22Pin, 0, 100) < 0) {
                status = ESP_ERR_TIMEOUT;
                break;
            }
            const int64_t high_us = wait_for_level(kDht22Pin, 1, 120);
            if (high_us < 0) {
                status = ESP_ERR_TIMEOUT;
                break;
            }
            // '0' is ~26-28 us HIGH, '1' is ~70 us HIGH
            if (high_us > 45) {
                data[i / 8] |= static_cast<uint8_t>(1U << (7 - (i % 8)));
            }
        }
    }

    taskEXIT_CRITICAL(&s_dht_mux);

    if (status != ESP_OK) {
        ESP_LOGW(TAG, "DHT22 timing error (%s)", esp_err_to_name(status));
        return status;
    }

    const uint8_t checksum = static_cast<uint8_t>(data[0] + data[1] + data[2] + data[3]);
    if (checksum != data[4]) {
        ESP_LOGW(TAG, "DHT22 checksum mismatch: calc=0x%02X recv=0x%02X", checksum, data[4]);
        return ESP_ERR_INVALID_CRC;
    }

    const uint16_t raw_rh = static_cast<uint16_t>((static_cast<uint16_t>(data[0]) << 8) | data[1]);
    const uint16_t raw_t = static_cast<uint16_t>((static_cast<uint16_t>(data[2]) << 8) | data[3]);

    const float humidity = static_cast<float>(raw_rh) / 10.0f;
    float temp_c = static_cast<float>(raw_t & 0x7FFFU) / 10.0f;
    if ((raw_t & 0x8000U) != 0U) {
        temp_c = -temp_c;
    }

    if (humidity < 0.0f || humidity > 100.0f || temp_c < -40.0f || temp_c > 80.0f) {
        ESP_LOGW(TAG, "DHT22 out-of-range reading: T=%.2f C, RH=%.2f%%", temp_c, humidity);
        return ESP_ERR_INVALID_RESPONSE;
    }

    out->temperatureC = temp_c;
    out->humidityPct = humidity;
    return ESP_OK;
}

esp_err_t sensors_read_ldr(LdrReading *out)
{
    if (out == nullptr || s_adc_handle == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }

    int sum = 0;
    int valid = 0;
    for (int i = 0; i < kLdrOversamples; i++) {
        int sample = 0;
        if (adc_oneshot_read(s_adc_handle, kLdrAdcChannel, &sample) == ESP_OK) {
            sum += sample;
            valid++;
        }
    }

    if (valid == 0) {
        return ESP_FAIL;
    }

    int raw_avg = sum / valid;
    if (raw_avg < 0) {
        raw_avg = 0;
    } else if (raw_avg > kAdcMaxRaw) {
        raw_avg = kAdcMaxRaw;
    }

    // Wokwi LDR module: higher brightness -> lower resistance -> lower AO voltage.
    // Maps 12-bit ADC [4095..0] to a relative [0..100%] scale (not calibrated lux).
    const int light_pct = ((kAdcMaxRaw - raw_avg) * 100 + (kAdcMaxRaw / 2)) / kAdcMaxRaw;

    out->raw = raw_avg;
    out->lightPercent = light_pct;
    return ESP_OK;
}
