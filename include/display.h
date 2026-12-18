#pragma once

#include "driver/gpio.h"
#include "esp_err.h"

#include "display_mode.h"
#include "rtos_objects.h"

constexpr gpio_num_t kOledSdaPin = GPIO_NUM_21;
constexpr gpio_num_t kOledSclPin = GPIO_NUM_22;
constexpr uint8_t kOledI2cAddr = 0x3C;

esp_err_t display_init(void);
esp_err_t display_clear(void);
esp_err_t display_set_enabled(bool enabled);
esp_err_t display_show_page(DisplayMode mode, const SensorData &data);
