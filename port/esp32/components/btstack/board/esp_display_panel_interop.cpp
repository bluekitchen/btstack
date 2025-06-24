#include "esp_display_panel.hpp"
#include "board.h"

extern "C" bool i2s_used() {
#if (ESP_PANEL_BOARD_TOUCH_BUT_TYPE == ESP_PANEL_BUS_TYPE_I2C) && (ESP_PANEL_BOARD_TOUCH_I2C_HOST_ID == BSP_I2C_NUM)
    return true;
#else
    return false;
#endif
}
