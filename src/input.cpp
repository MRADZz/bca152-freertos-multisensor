#include "input.h"

#include <cstdint>

#include "esp_attr.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char *TAG = "input";

constexpr UBaseType_t kRawQueueDepth = 32;

// Full 4-state Gray-code transition table: index = (prev_state << 2) | curr_state
// State bits: (CLK << 1) | DT
static constexpr int8_t kQuadTable[16] = {
     0, -1, +1,  0,
    +1,  0,  0, -1,
    -1,  0,  0, +1,
     0, +1, -1,  0,
};

static QueueHandle_t s_raw_enc_queue = nullptr;
static uint8_t s_last_state = 0x03;
static int8_t s_accum = 0;

static void IRAM_ATTR encoder_isr_handler(void *arg)
{
    (void)arg;
    if (s_raw_enc_queue == nullptr) {
        return;
    }

    const uint8_t state = static_cast<uint8_t>(
        (gpio_get_level(kEncoderClkPin) << 1) | gpio_get_level(kEncoderDtPin));

    BaseType_t hp_task_woken = pdFALSE;
    xQueueSendFromISR(s_raw_enc_queue, &state, &hp_task_woken);
    if (hp_task_woken == pdTRUE) {
        portYIELD_FROM_ISR();
    }
}

esp_err_t input_init(void)
{
    s_raw_enc_queue = xQueueCreate(kRawQueueDepth, sizeof(uint8_t));
    if (s_raw_enc_queue == nullptr) {
        return ESP_ERR_NO_MEM;
    }

    gpio_config_t cfg = {};
    cfg.pin_bit_mask = (1ULL << static_cast<uint32_t>(kEncoderClkPin)) |
                       (1ULL << static_cast<uint32_t>(kEncoderDtPin));
    cfg.mode = GPIO_MODE_INPUT;
    cfg.pull_up_en = GPIO_PULLUP_ENABLE;
    cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    cfg.intr_type = GPIO_INTR_ANYEDGE;

    esp_err_t err = gpio_config(&cfg);
    if (err != ESP_OK) {
        return err;
    }

    s_last_state = static_cast<uint8_t>(
        (gpio_get_level(kEncoderClkPin) << 1) | gpio_get_level(kEncoderDtPin));
    s_accum = 0;

    err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }

    err = gpio_isr_handler_add(kEncoderClkPin, encoder_isr_handler, nullptr);
    if (err != ESP_OK) {
        return err;
    }

    err = gpio_isr_handler_add(kEncoderDtPin, encoder_isr_handler, nullptr);
    if (err != ESP_OK) {
        return err;
    }

    ESP_LOGI(TAG, "Rotary encoder initialized (CLK=GPIO%d, DT=GPIO%d)",
             static_cast<int>(kEncoderClkPin),
             static_cast<int>(kEncoderDtPin));
    return ESP_OK;
}

int input_wait_detent(void)
{
    uint8_t curr_state = 0;
    for (;;) {
        if (xQueueReceive(s_raw_enc_queue, &curr_state, portMAX_DELAY) != pdPASS) {
            continue;
        }
        if (curr_state == s_last_state) {
            continue;
        }

        const uint8_t idx = static_cast<uint8_t>(((s_last_state << 2) | curr_state) & 0x0FU);
        s_accum = static_cast<int8_t>(s_accum + kQuadTable[idx]);
        s_last_state = curr_state;

        // Emit one step when the encoder returns to the idle (HIGH/HIGH) detent state
        if (curr_state == 0x03U) {
            const int8_t total = s_accum;
            s_accum = 0;
            if (total >= 2) {
                return +1;
            }
            if (total <= -2) {
                return -1;
            }
        }
    }
}
