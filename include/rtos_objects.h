#pragma once

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "display_mode.h"

constexpr UBaseType_t kSensorQueueLength = 4;
constexpr UBaseType_t kModeQueueLength = 8;

struct SensorData {
    float temperature;
    float humidity;
    int lightLevel;
    bool motionDetected;
    bool dhtValid;
    bool ldrValid;
};

extern QueueHandle_t g_display_sensor_queue;
extern QueueHandle_t g_alarm_sensor_queue;
extern QueueHandle_t g_mode_queue;
extern QueueSetHandle_t g_display_queue_set;

esp_err_t rtos_objects_init(void);
