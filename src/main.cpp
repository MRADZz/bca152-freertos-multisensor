#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "sensors.h"

static const char *TAG = "app_main";
static constexpr uint32_t kSensorPeriodMs = 2000;

static void sensor_task(void *arg)
{
    (void)arg;

    // Give the DHT22 a brief settle period after power-up
    vTaskDelay(pdMS_TO_TICKS(1000));

    TickType_t last_wake_time = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(kSensorPeriodMs);

    for (;;) {
        Dht22Reading dht = {};
        if (sensors_read_dht22(&dht) == ESP_OK) {
            ESP_LOGI("SensorTask", "Temperature: %.2f C", dht.temperatureC);
            ESP_LOGI("SensorTask", "Humidity: %.2f %%", dht.humidityPct);
        }

        LdrReading ldr = {};
        if (sensors_read_ldr(&ldr) == ESP_OK) {
            ESP_LOGI("SensorTask", "Light: %d %% (raw=%d)", ldr.lightPercent, ldr.raw);
        }

        vTaskDelayUntil(&last_wake_time, period);
    }
}

extern "C" void app_main(void)
{
    ESP_LOGI(TAG, "BCA152 FreeRTOS Multisensor");
    ESP_LOGI(TAG, "System starting.");

    ESP_ERROR_CHECK(sensors_init());

    BaseType_t ok = xTaskCreate(sensor_task, "SensorTask", 4096, nullptr, 2, nullptr);
    configASSERT(ok == pdPASS);
}
