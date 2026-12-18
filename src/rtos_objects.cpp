#include "rtos_objects.h"

#include "esp_log.h"

static const char *TAG = "rtos_objects";

QueueHandle_t g_display_sensor_queue = nullptr;

esp_err_t rtos_objects_init(void)
{
    g_display_sensor_queue = xQueueCreate(kSensorQueueLength, sizeof(SensorData));
    if (g_display_sensor_queue == nullptr) {
        ESP_LOGE(TAG, "Failed to create g_display_sensor_queue");
        return ESP_ERR_NO_MEM;
    }

    ESP_LOGI(TAG, "Display sensor queue created (depth=%u, item=%u bytes)",
             static_cast<unsigned>(kSensorQueueLength),
             static_cast<unsigned>(sizeof(SensorData)));
    return ESP_OK;
}
