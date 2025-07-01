#if __has_include("board/esp_panel_board_private.hpp")

#include "board/esp_panel_board_private.hpp"
extern "C" {
#include "board/board.h"

bool bsp_codec_i2c_bus_skip_init() {
#if (ESP_PANEL_BOARD_TOUCH_BUS_TYPE == ESP_PANEL_BUS_TYPE_I2C) && (ESP_PANEL_BOARD_TOUCH_I2C_HOST_ID == BSP_I2C_NUM)
    return true;
#else
    return false;
#endif
}
}
#endif
