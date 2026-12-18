#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "display.h"
#include "rtos_objects.h"
#include "sensors.h"

static const char *TAG = "app_main";
static constexpr uint32_t kSensorPeriodMs = 2000;

static void sensor_task(void *arg)
{
    (void)arg;

    // Allow DHT22 to settle after power-up
    vTaskDelay(pdMS_TO_TICKS(1000));

    TickType_t last_wake_time = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(kSensorPeriodMs);

    for (;;) {
        SensorData sample = {};
        sample.motionDetected = false;  // Wired into MotionTask in Part IX

        Dht22Reading dht = {};
        if (sensors_read_dht22(&dht) == ESP_OK) {
            sample.temperature = dht.temperatureC;
            sample.humidity = dht.humidityPct;
            sample.dhtValid = true;
        }

        LdrReading ldr = {};
        if (sensors_read_ldr(&ldr) == ESP_OK) {
            sample.lightLevel = ldr.lightPercent;
            sample.ldrValid = true;
        }

        if (sample.dhtValid || sample.ldrValid) {
            if (xQueueSend(g_display_sensor_queue, &sample, 0) != pdPASS) {
                ESP_LOGW("SensorTask", "Display sensor queue full; dropped sample");
            }
        } else {
            ESP_LOGW("SensorTask", "No valid readings this cycle; nothing queued");
        }

        vTaskDelayUntil(&last_wake_time, period);
    }
}

static void display_task(void *arg)
{
    (void)arg;

    SensorData data = {};
    for (;;) {
        if (xQueueReceive(g_display_sensor_queue, &data, portMAX_DELAY) == pdPASS) {
            esp_err_t err = display_show_temperature(data.temperature, data.dhtValid);
            if (err != ESP_OK) {
                ESP_LOGW("DisplayTask", "OLED update failed: %s", esp_err_to_name(err));
            }

            ESP_LOGI("DisplayTask",
                     "RX << T=%s%.2f C | RH=%s%.2f %% | Light=%s%d %% | Motion=%s",
                     data.dhtValid ? "" : "INVALID/",
                     static_cast<double>(data.temperature),
                     data.dhtValid ? "" : "INVALID/",
                     static_cast<double>(data.humidity),
                     data.ldrValid ? "" : "INVALID/",
                     data.lightLevel,
                     data.motionDetected ? "YES" : "NO");
        }
    }
}

extern "C" void app_main(void)
{
    ESP_LOGI(TAG, "BCA152 FreeRTOS Multisensor");
    ESP_LOGI(TAG, "System starting.");

    ESP_ERROR_CHECK(sensors_init());
    ESP_ERROR_CHECK(display_init());
    ESP_ERROR_CHECK(rtos_objects_init());

    BaseType_t ok_sensor = xTaskCreate(sensor_task, "SensorTask", 4096, nullptr, 2, nullptr);
    BaseType_t ok_display = xTaskCreate(display_task, "DisplayTask", 4096, nullptr, 1, nullptr);
    configASSERT(ok_sensor == pdPASS && ok_display == pdPASS);
}
