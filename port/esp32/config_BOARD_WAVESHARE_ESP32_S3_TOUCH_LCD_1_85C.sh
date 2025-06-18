# Bail if script is executed directly
(return 0 2>/dev/null) || {
  echo "Error: This script must be sourced, not executed." >&2
  exit 1
}

rm -rf build sdkconfig
export SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.BOARD_WAVESHARE_ESP32_S3_TOUCH_LCD_1_85C"
