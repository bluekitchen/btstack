# Bail if script is executed directly
(return 0 2>/dev/null) || {
  echo "Error: This script must be sourced, not executed." >&2
  exit 1
}
rm -rf build sdkconfig
export SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.BOARD_ESPRESSIF_ESP32_P4_FUNCTION_EV_BOARD"
