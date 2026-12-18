#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "display.h"
#include "display_mode.h"
#include "input.h"
#include "rtos_objects.h"
#include "sensors.h"

static const char *TAG = "app_main";
static constexpr uint32_t kSensorPeriodMs = 2000;

static void sensor_task(void *arg)
{
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(1000));

    TickType_t last_wake_time = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(kSensorPeriodMs);

    for (;;) {
        SensorData sample = {};
        sample.motionDetected = false;  // Wired to PIR / MotionTask in Part IX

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

static void input_task(void *arg)
{
    (void)arg;
    DisplayMode current_mode = DisplayMode::TEMPERATURE;

    for (;;) {
        const int dir = input_wait_detent();
        current_mode = (dir > 0)
            ? nextDisplayMode(current_mode)
            : previousDisplayMode(current_mode);

        ESP_LOGI("InputTask", "Encoder %s -> %s (%d/4)",
                 (dir > 0) ? "CW" : "CCW",
                 displayModeName(current_mode),
                 displayModeNumber(current_mode));

        if (xQueueSend(g_mode_queue, &current_mode, 0) != pdPASS) {
            ESP_LOGW("InputTask", "Mode queue full; dropped navigation event");
        }
    }
}

static void display_task(void *arg)
{
    (void)arg;
    DisplayMode current_mode = DisplayMode::TEMPERATURE;
    SensorData latest_data = {};

    (void)display_show_page(current_mode, latest_data);

    for (;;) {
        QueueSetMemberHandle_t active = xQueueSelectFromSet(g_display_queue_set, portMAX_DELAY);

        if (active == g_display_sensor_queue) {
            if (xQueueReceive(g_display_sensor_queue, &latest_data, 0) == pdPASS) {
                ESP_LOGI("DisplayTask",
                         "RX << T=%.2f C | RH=%.2f %% | Light=%d %% | Motion=%s",
                         static_cast<double>(latest_data.temperature),
                         static_cast<double>(latest_data.humidity),
                         latest_data.lightLevel,
                         latest_data.motionDetected ? "YES" : "NO");
            }
        } else if (active == g_mode_queue) {
            if (xQueueReceive(g_mode_queue, &current_mode, 0) != pdPASS) {
                continue;
            }
        } else {
            continue;
        }

        esp_err_t err = display_show_page(current_mode, latest_data);
        if (err != ESP_OK) {
            ESP_LOGW("DisplayTask", "OLED update failed: %s", esp_err_to_name(err));
        }
    }
}

extern "C" void app_main(void)
{
    ESP_LOGI(TAG, "BCA152 FreeRTOS Multisensor");
    ESP_LOGI(TAG, "System starting.");

    ESP_ERROR_CHECK(sensors_init());
    ESP_ERROR_CHECK(display_init());
    ESP_ERROR_CHECK(input_init());
    ESP_ERROR_CHECK(rtos_objects_init());

    BaseType_t ok_sensor = xTaskCreate(sensor_task, "SensorTask", 4096, nullptr, 2, nullptr);
    BaseType_t ok_display = xTaskCreate(display_task, "DisplayTask", 4096, nullptr, 1, nullptr);
    BaseType_t ok_input = xTaskCreate(input_task, "InputTask", 4096, nullptr, 3, nullptr);
    configASSERT(ok_sensor == pdPASS && ok_display == pdPASS && ok_input == pdPASS);
}
