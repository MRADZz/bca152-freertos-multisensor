#include "display.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "driver/i2c_master.h"
#include "esp_log.h"

static const char *TAG = "display";

constexpr i2c_port_num_t kOledI2cPort = I2C_NUM_0;
constexpr uint32_t kOledI2cFreqHz = 400000;
constexpr int kI2cTimeoutMs = 100;

constexpr int kOledWidth = 128;
constexpr int kOledHeight = 64;
constexpr uint8_t kOledPages = kOledHeight / 8;

static i2c_master_bus_handle_t s_i2c_bus = nullptr;
static i2c_master_dev_handle_t s_oled_dev = nullptr;
static uint8_t s_framebuffer[kOledWidth * kOledPages] = {};

struct Glyph {
    char ch;
    uint8_t cols[5];
};

// Minimal 5x7 column-major ASCII font (LSB = top row, bit 7 = descender)
static constexpr Glyph kFont5x7[] = {
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00}},
    {'.', {0x00, 0x60, 0x60, 0x00, 0x00}},
    {':', {0x00, 0x36, 0x36, 0x00, 0x00}},
    {'-', {0x08, 0x08, 0x08, 0x08, 0x08}},
    {'/', {0x20, 0x10, 0x08, 0x04, 0x02}},
    {'%', {0x23, 0x13, 0x08, 0x64, 0x62}},
    {'!', {0x00, 0x00, 0x5F, 0x00, 0x00}},
    {'(', {0x00, 0x1C, 0x22, 0x41, 0x00}},
    {')', {0x00, 0x41, 0x22, 0x1C, 0x00}},
    {'<', {0x08, 0x14, 0x22, 0x41, 0x00}},
    {'>', {0x00, 0x41, 0x22, 0x14, 0x08}},

    {'0', {0x3E, 0x51, 0x49, 0x45, 0x3E}},
    {'1', {0x00, 0x42, 0x7F, 0x40, 0x00}},
    {'2', {0x42, 0x61, 0x51, 0x49, 0x46}},
    {'3', {0x21, 0x41, 0x45, 0x4B, 0x31}},
    {'4', {0x18, 0x14, 0x12, 0x7F, 0x10}},
    {'5', {0x27, 0x45, 0x45, 0x45, 0x39}},
    {'6', {0x3C, 0x4A, 0x49, 0x49, 0x30}},
    {'7', {0x01, 0x71, 0x09, 0x05, 0x03}},
    {'8', {0x36, 0x49, 0x49, 0x49, 0x36}},
    {'9', {0x06, 0x49, 0x49, 0x29, 0x1E}},

    {'A', {0x7E, 0x11, 0x11, 0x11, 0x7E}},
    {'B', {0x7F, 0x49, 0x49, 0x49, 0x36}},
    {'C', {0x3E, 0x41, 0x41, 0x41, 0x22}},
    {'D', {0x7F, 0x41, 0x41, 0x22, 0x1C}},
    {'E', {0x7F, 0x49, 0x49, 0x49, 0x41}},
    {'F', {0x7F, 0x09, 0x09, 0x09, 0x01}},
    {'G', {0x3E, 0x41, 0x49, 0x49, 0x7A}},
    {'H', {0x7F, 0x08, 0x08, 0x08, 0x7F}},
    {'I', {0x00, 0x41, 0x7F, 0x41, 0x00}},
    {'J', {0x20, 0x40, 0x41, 0x3F, 0x01}},
    {'K', {0x7F, 0x08, 0x14, 0x22, 0x41}},
    {'L', {0x7F, 0x40, 0x40, 0x40, 0x40}},
    {'M', {0x7F, 0x02, 0x0C, 0x02, 0x7F}},
    {'N', {0x7F, 0x04, 0x08, 0x10, 0x7F}},
    {'O', {0x3E, 0x41, 0x41, 0x41, 0x3E}},
    {'P', {0x7F, 0x09, 0x09, 0x09, 0x06}},
    {'Q', {0x3E, 0x41, 0x51, 0x21, 0x5E}},
    {'R', {0x7F, 0x09, 0x19, 0x29, 0x46}},
    {'S', {0x46, 0x49, 0x49, 0x49, 0x31}},
    {'T', {0x01, 0x01, 0x7F, 0x01, 0x01}},
    {'U', {0x3F, 0x40, 0x40, 0x40, 0x3F}},
    {'V', {0x1F, 0x20, 0x40, 0x20, 0x1F}},
    {'W', {0x3F, 0x40, 0x38, 0x40, 0x3F}},
    {'X', {0x63, 0x14, 0x08, 0x14, 0x63}},
    {'Y', {0x07, 0x08, 0x70, 0x08, 0x07}},
    {'Z', {0x61, 0x51, 0x49, 0x45, 0x43}},

    {'a', {0x20, 0x54, 0x54, 0x54, 0x78}},
    {'b', {0x7F, 0x48, 0x44, 0x44, 0x38}},
    {'c', {0x38, 0x44, 0x44, 0x44, 0x20}},
    {'d', {0x38, 0x44, 0x44, 0x48, 0x7F}},
    {'e', {0x38, 0x54, 0x54, 0x54, 0x18}},
    {'f', {0x08, 0x7E, 0x09, 0x01, 0x02}},
    {'g', {0x0C, 0x52, 0x52, 0x52, 0x3E}},
    {'h', {0x7F, 0x08, 0x04, 0x04, 0x78}},
    {'i', {0x00, 0x44, 0x7D, 0x40, 0x00}},
    {'j', {0x20, 0x40, 0x44, 0x3D, 0x00}},
    {'k', {0x7F, 0x10, 0x28, 0x44, 0x00}},
    {'l', {0x00, 0x41, 0x7F, 0x40, 0x00}},
    {'m', {0x7C, 0x04, 0x18, 0x04, 0x78}},
    {'n', {0x7C, 0x08, 0x04, 0x04, 0x78}},
    {'o', {0x38, 0x44, 0x44, 0x44, 0x38}},
    {'p', {0xFC, 0x24, 0x24, 0x24, 0x18}},
    {'q', {0x18, 0x24, 0x24, 0x18, 0xFC}},
    {'r', {0x7C, 0x08, 0x04, 0x04, 0x08}},
    {'s', {0x48, 0x54, 0x54, 0x54, 0x20}},
    {'t', {0x04, 0x3F, 0x44, 0x40, 0x20}},
    {'u', {0x3C, 0x40, 0x40, 0x20, 0x7C}},
    {'v', {0x1C, 0x20, 0x40, 0x20, 0x1C}},
    {'w', {0x3C, 0x40, 0x30, 0x40, 0x3C}},
    {'x', {0x44, 0x28, 0x10, 0x28, 0x44}},
    {'y', {0x1C, 0xA0, 0xA0, 0xA0, 0x7C}},
    {'z', {0x44, 0x64, 0x54, 0x4C, 0x44}},
};

static const uint8_t *find_glyph(char ch)
{
    for (const Glyph &g : kFont5x7) {
        if (g.ch == ch) {
            return g.cols;
        }
    }
    return kFont5x7[0].cols;  // Fallback to space
}

static esp_err_t send_cmd(uint8_t cmd)
{
    if (s_oled_dev == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    const uint8_t buf[2] = {0x00, cmd};
    return i2c_master_transmit(s_oled_dev, buf, sizeof(buf), kI2cTimeoutMs);
}

static esp_err_t send_cmds(const uint8_t *cmds, size_t len)
{
    if (s_oled_dev == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    uint8_t buf[32] = {};
    if (len >= sizeof(buf)) {
        return ESP_ERR_INVALID_SIZE;
    }
    buf[0] = 0x00;
    std::memcpy(&buf[1], cmds, len);
    return i2c_master_transmit(s_oled_dev, buf, len + 1, kI2cTimeoutMs);
}

static esp_err_t display_flush(void)
{
    if (s_oled_dev == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }

    static uint8_t tx_buf[1 + kOledWidth] = {};
    tx_buf[0] = 0x40;

    for (uint8_t page = 0; page < kOledPages; page++) {
        const uint8_t pos_cmds[3] = {
            static_cast<uint8_t>(0xB0U + page),
            0x00,
            0x10,
        };
        esp_err_t err = send_cmds(pos_cmds, sizeof(pos_cmds));
        if (err != ESP_OK) {
            return err;
        }
        std::memcpy(&tx_buf[1], &s_framebuffer[page * kOledWidth], kOledWidth);
        err = i2c_master_transmit(s_oled_dev, tx_buf, sizeof(tx_buf), kI2cTimeoutMs);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}

static void set_pixel(int x, int y, bool on)
{
    if (x < 0 || x >= kOledWidth || y < 0 || y >= kOledHeight) {
        return;
    }
    const size_t idx = static_cast<size_t>((y / 8) * kOledWidth + x);
    const uint8_t mask = static_cast<uint8_t>(1U << (y % 8));
    if (on) {
        s_framebuffer[idx] |= mask;
    } else {
        s_framebuffer[idx] &= static_cast<uint8_t>(~mask);
    }
}

static void draw_char(int x, int y, char c, int scale)
{
    const uint8_t *glyph = find_glyph(c);
    for (int col = 0; col < 5; col++) {
        const uint8_t bits = glyph[col];
        for (int row = 0; row < 8; row++) {
            if ((bits & static_cast<uint8_t>(1U << row)) != 0U) {
                for (int dx = 0; dx < scale; dx++) {
                    for (int dy = 0; dy < scale; dy++) {
                        set_pixel(x + col * scale + dx, y + row * scale + dy, true);
                    }
                }
            }
        }
    }
}

static void draw_text_centered(int y, const char *text, int scale)
{
    const size_t len = std::strlen(text);
    if (len == 0U) {
        return;
    }
    const int text_width = static_cast<int>(len) * 6 * scale - scale;
    int x = (kOledWidth - text_width) / 2;
    if (x < 0) {
        x = 0;
    }
    for (size_t i = 0; i < len; i++) {
        draw_char(x, y, text[i], scale);
        x += 6 * scale;
    }
}

esp_err_t display_init(void)
{
    i2c_master_bus_config_t bus_cfg = {};
    bus_cfg.i2c_port = kOledI2cPort;
    bus_cfg.sda_io_num = kOledSdaPin;
    bus_cfg.scl_io_num = kOledSclPin;
    bus_cfg.clk_source = I2C_CLK_SRC_DEFAULT;
    bus_cfg.glitch_ignore_cnt = 7;
    bus_cfg.flags.enable_internal_pullup = true;

    esp_err_t err = i2c_new_master_bus(&bus_cfg, &s_i2c_bus);
    if (err != ESP_OK) {
        return err;
    }

    i2c_device_config_t dev_cfg = {};
    dev_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dev_cfg.device_address = kOledI2cAddr;
    dev_cfg.scl_speed_hz = kOledI2cFreqHz;

    err = i2c_master_bus_add_device(s_i2c_bus, &dev_cfg, &s_oled_dev);
    if (err != ESP_OK) {
        return err;
    }

    static constexpr uint8_t kInitCmds[] = {
        0xAE,        // Display OFF
        0xD5, 0x80,  // Clock divide / oscillator freq
        0xA8, 0x3F,  // Multiplex ratio (64 rows)
        0xD3, 0x00,  // Display offset = 0
        0x40,        // Start line = 0
        0x8D, 0x14,  // Enable charge pump
        0x20, 0x02,  // Page addressing mode
        0xA1,        // Segment remap
        0xC8,        // COM scan direction (remapped)
        0xDA, 0x12,  // COM pins config (128x64)
        0x81, 0xCF,  // Contrast
        0xD9, 0xF1,  // Pre-charge period
        0xDB, 0x40,  // VCOMH deselect level
        0xA4,        // Display follows RAM
        0xA6,        // Normal (non-inverted) display
        0x2E,        // Deactivate scroll
        0xAF,        // Display ON
    };

    err = send_cmds(kInitCmds, sizeof(kInitCmds));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SSD1306 init failed: %s", esp_err_to_name(err));
        return err;
    }

    err = display_clear();
    if (err != ESP_OK) {
        return err;
    }

    ESP_LOGI(TAG, "SSD1306 OLED initialized (addr=0x%02X, SDA=GPIO%d, SCL=GPIO%d)",
             kOledI2cAddr,
             static_cast<int>(kOledSdaPin),
             static_cast<int>(kOledSclPin));
    return ESP_OK;
}

esp_err_t display_clear(void)
{
    std::memset(s_framebuffer, 0, sizeof(s_framebuffer));
    return display_flush();
}

esp_err_t display_set_enabled(bool enabled)
{
    return send_cmd(enabled ? 0xAF : 0xAE);
}

esp_err_t display_show_page(DisplayMode mode, const SensorData &data)
{
    std::memset(s_framebuffer, 0, sizeof(s_framebuffer));
    draw_text_centered(2, "ROOM MONITOR", 1);
    for (int x = 0; x < kOledWidth; x++) {
        set_pixel(x, 12, true);
    }

    draw_text_centered(18, displayModeName(mode), 1);

    char value_buf[16] = {};
    switch (mode) {
        case DisplayMode::TEMPERATURE:
            if (data.dhtValid) {
                std::snprintf(value_buf, sizeof(value_buf), "%.1f C",
                              static_cast<double>(data.temperature));
            } else {
                std::snprintf(value_buf, sizeof(value_buf), "--.- C");
            }
            break;

        case DisplayMode::HUMIDITY:
            if (data.dhtValid) {
                std::snprintf(value_buf, sizeof(value_buf), "%.1f %%",
                              static_cast<double>(data.humidity));
            } else {
                std::snprintf(value_buf, sizeof(value_buf), "--.- %%");
            }
            break;

        case DisplayMode::LIGHT:
            if (data.ldrValid) {
                std::snprintf(value_buf, sizeof(value_buf), "%d %%", data.lightLevel);
            } else {
                std::snprintf(value_buf, sizeof(value_buf), "-- %%");
            }
            break;

        case DisplayMode::MOTION:
            std::snprintf(value_buf, sizeof(value_buf), "%s",
                          data.motionDetected ? "DETECTED" : "NONE");
            break;

        default:
            std::snprintf(value_buf, sizeof(value_buf), "--");
            break;
    }

    draw_text_centered(33, value_buf, 2);

    char footer[12] = {};
    std::snprintf(footer, sizeof(footer), "< %d/4 >", displayModeNumber(mode));
    draw_text_centered(55, footer, 1);

    return display_flush();
}

