#!/bin/echo "Error: This script must be sourced, not executed"

rm -rf build sdkconfig
export SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.BOARD_GENERIC_ESP32_2432S028R"
