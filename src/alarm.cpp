#include "alarm.h"

#include <cstdint>

#include "driver/ledc.h"
#include "esp_log.h"

static const char *TAG = "alarm";

constexpr ledc_mode_t kBuzzerMode = LEDC_LOW_SPEED_MODE;
constexpr ledc_timer_t kBuzzerTimer = LEDC_TIMER_0;
constexpr ledc_channel_t kBuzzerChannel = LEDC_CHANNEL_0;
constexpr ledc_timer_bit_t kBuzzerDutyRes = LEDC_TIMER_10_BIT;

constexpr uint32_t kBuzzerDutyOn = 512;      // 50% duty cycle (10-bit max is 1023)
constexpr uint32_t kLowTempFreqHz = 1000;
constexpr uint32_t kHighTempFreqHz = 2000;

esp_err_t alarm_init(void)
{
    ledc_timer_config_t timer_cfg = {};
    timer_cfg.speed_mode = kBuzzerMode;
    timer_cfg.duty_resolution = kBuzzerDutyRes;
    timer_cfg.timer_num = kBuzzerTimer;
    timer_cfg.freq_hz = kHighTempFreqHz;
    timer_cfg.clk_cfg = LEDC_AUTO_CLK;

    esp_err_t err = ledc_timer_config(&timer_cfg);
    if (err != ESP_OK) {
        return err;
    }

    ledc_channel_config_t ch_cfg = {};
    ch_cfg.gpio_num = static_cast<int>(kBuzzerPin);
    ch_cfg.speed_mode = kBuzzerMode;
    ch_cfg.channel = kBuzzerChannel;
    ch_cfg.intr_type = LEDC_INTR_DISABLE;
    ch_cfg.timer_sel = kBuzzerTimer;
    ch_cfg.duty = 0;
    ch_cfg.hpoint = 0;

    err = ledc_channel_config(&ch_cfg);
    if (err != ESP_OK) {
        return err;
    }

    ESP_LOGI(TAG, "Buzzer initialized (GPIO%d, LEDC)", static_cast<int>(kBuzzerPin));
    return ESP_OK;
}

esp_err_t alarm_apply_state(AlarmState state)
{
    if (state == AlarmState::NORMAL) {
        esp_err_t err = ledc_set_duty(kBuzzerMode, kBuzzerChannel, 0);
        if (err != ESP_OK) {
            return err;
        }
        return ledc_update_duty(kBuzzerMode, kBuzzerChannel);
    }

    const uint32_t freq_hz = (state == AlarmState::HIGH_TEMPERATURE)
        ? kHighTempFreqHz
        : kLowTempFreqHz;

    esp_err_t err = ledc_set_freq(kBuzzerMode, kBuzzerTimer, freq_hz);
    if (err != ESP_OK) {
        return err;
    }
    err = ledc_set_duty(kBuzzerMode, kBuzzerChannel, kBuzzerDutyOn);
    if (err != ESP_OK) {
        return err;
    }
    return ledc_update_duty(kBuzzerMode, kBuzzerChannel);
}
