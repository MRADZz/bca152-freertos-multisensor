#pragma once

#include "driver/gpio.h"
#include "esp_err.h"

constexpr gpio_num_t kDht22Pin = GPIO_NUM_4;

struct Dht22Reading {
    float temperatureC;
    float humidityPct;
};

struct LdrReading {
    int raw;
    int lightPercent;  // Relative 0-100% scale (not calibrated lux)
};

esp_err_t sensors_init(void);
esp_err_t sensors_read_dht22(Dht22Reading *out);
esp_err_t sensors_read_ldr(LdrReading *out);
