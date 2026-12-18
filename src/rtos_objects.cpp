#include "rtos_objects.h"

#include "esp_log.h"

static const char *TAG = "rtos_objects";

QueueHandle_t g_display_sensor_queue = nullptr;
QueueHandle_t g_alarm_sensor_queue = nullptr;
QueueHandle_t g_mode_queue = nullptr;
QueueSetHandle_t g_display_queue_set = nullptr;

esp_err_t rtos_objects_init(void)
{
    g_display_sensor_queue = xQueueCreate(kSensorQueueLength, sizeof(SensorData));
    g_alarm_sensor_queue = xQueueCreate(kSensorQueueLength, sizeof(SensorData));
    g_mode_queue = xQueueCreate(kModeQueueLength, sizeof(DisplayMode));
    g_display_queue_set = xQueueCreateSet(kSensorQueueLength + kModeQueueLength);

    if (g_display_sensor_queue == nullptr ||
        g_alarm_sensor_queue == nullptr ||
        g_mode_queue == nullptr ||
        g_display_queue_set == nullptr) {
        ESP_LOGE(TAG, "Failed to allocate FreeRTOS queues/queue set");
        return ESP_ERR_NO_MEM;
    }

    if (xQueueAddToSet(g_display_sensor_queue, g_display_queue_set) != pdPASS ||
        xQueueAddToSet(g_mode_queue, g_display_queue_set) != pdPASS) {
        ESP_LOGE(TAG, "Failed to register queues in display queue set");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Queues ready (display_sensor=%u, alarm_sensor=%u, mode=%u)",
             static_cast<unsigned>(kSensorQueueLength),
             static_cast<unsigned>(kSensorQueueLength),
             static_cast<unsigned>(kModeQueueLength));
    return ESP_OK;
}
