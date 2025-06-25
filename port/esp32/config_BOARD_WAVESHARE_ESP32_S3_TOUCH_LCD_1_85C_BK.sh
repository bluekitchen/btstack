#!/bin/echo "Error: This script must be sourced, not executed"

rm -rf build sdkconfig
export SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.BOARD_WAVESHARE_ESP32_S3_TOUCH_LCD_1_85C_BK"
