#pragma once

#include "driver/gpio.h"
#include "esp_err.h"

#include "alarm_logic.h"

constexpr gpio_num_t kBuzzerPin = GPIO_NUM_14;

esp_err_t alarm_init(void);
esp_err_t alarm_apply_state(AlarmState state);
