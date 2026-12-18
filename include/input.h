#pragma once

#include "driver/gpio.h"
#include "esp_err.h"

constexpr gpio_num_t kEncoderClkPin = GPIO_NUM_25;
constexpr gpio_num_t kEncoderDtPin = GPIO_NUM_26;

esp_err_t input_init(void);
int input_wait_detent(void);  // Blocks until one step: returns +1 (CW) or -1 (CCW)
