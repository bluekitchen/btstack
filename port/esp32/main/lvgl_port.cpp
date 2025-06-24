#include "esp_check.h"
#include "esp_display_panel.hpp"
#include "esp_lib_utils.h"

#include "lvgl_v8_port.h"

#include "board/esp_panel_board_private.hpp"
#include "board/board.h"
extern "C" bool i2c_used() {
#if (ESP_PANEL_BOARD_TOUCH_BUS_TYPE == ESP_PANEL_BUS_TYPE_I2C) && (ESP_PANEL_BOARD_TOUCH_I2C_HOST_ID == BSP_I2C_NUM)
    return true;
#else
    return false;
#endif
}

static const char *TAG = "lvgl_port";

using namespace esp_panel::drivers;
using namespace esp_panel::board;

extern "C" void lvgl_port_board_init(void) {
    Board *board = new Board();
    assert(board);

    ESP_LOGI(TAG, "Initializing board");
    ESP_UTILS_CHECK_FALSE_EXIT(board->init(), "Board init failed");
#if LVGL_PORT_AVOID_TEARING_MODE
    auto lcd = board->getLCD();
    // When avoid tearing function is enabled, the frame buffer number should be set in the board driver
    lcd->configFrameBufferNumber(LVGL_PORT_DISP_BUFFER_NUM);
#if ESP_PANEL_DRIVERS_BUS_ENABLE_RGB && CONFIG_IDF_TARGET_ESP32S3
    auto lcd_bus = lcd->getBus();
    /**
     * As the anti-tearing feature typically consumes more PSRAM bandwidth, for the ESP32-S3, we need to utilize the
     * "bounce buffer" functionality to enhance the RGB data bandwidth.
     * This feature will consume `bounce_buffer_size * bytes_per_pixel * 2` of SRAM memory.
     */
    if (lcd_bus->getBasicAttributes().type == ESP_PANEL_BUS_TYPE_RGB) {
        static_cast<BusRGB *>(lcd_bus)->configRGB_BounceBufferSize(lcd->getFrameWidth() * 10);
    }
#endif
#endif
    ESP_UTILS_CHECK_FALSE_EXIT(board->begin(), "Board begin failed");

    ESP_LOGI(TAG, "Initializing LVGL");
    ESP_UTILS_CHECK_FALSE_EXIT(lvgl_port_init(board->getLCD(), board->getTouch()), "LVGL init failed");
}

