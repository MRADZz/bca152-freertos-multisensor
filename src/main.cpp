#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "freertos_base";

static void task_a(void *arg)
{
    (void)arg;
    for (;;) {
        ESP_LOGI(TAG, "Task A running (prio=%u, core=%d)",
                 (unsigned)uxTaskPriorityGet(NULL),
                 (int)xPortGetCoreID());
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

static void task_b(void *arg)
{
    (void)arg;
    // Offset start so logs alternate cleanly every 500 ms
    vTaskDelay(pdMS_TO_TICKS(500));
    for (;;) {
        ESP_LOGI(TAG, "Task B running (prio=%u, core=%d)",
                 (unsigned)uxTaskPriorityGet(NULL),
                 (int)xPortGetCoreID());
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

extern "C" void app_main(void)
{
    ESP_LOGI(TAG, "BCA152 FreeRTOS Multisensor");
    ESP_LOGI(TAG, "System starting.");

    BaseType_t ok_a = xTaskCreate(task_a, "TaskA", 4096, NULL, 2, NULL);
    BaseType_t ok_b = xTaskCreate(task_b, "TaskB", 4096, NULL, 1, NULL);
    configASSERT(ok_a == pdPASS && ok_b == pdPASS);
}
