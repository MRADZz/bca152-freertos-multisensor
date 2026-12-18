#pragma once

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

constexpr UBaseType_t kSensorQueueLength = 4;

struct SensorData {
    float temperature;     // Degrees Celsius (DHT22)
    float humidity;        // Relative humidity % (DHT22)
    int lightLevel;        // Relative 0-100% scale (LDR, not calibrated lux)
    bool motionDetected;   // PIR state (populated in Part IX)
    bool dhtValid;         // Prevents failed reads from looking like 0.0 C
    bool ldrValid;         // False if LDR ADC read failed
};

extern QueueHandle_t g_display_sensor_queue;

esp_err_t rtos_objects_init(void);
