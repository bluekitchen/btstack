cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME stm32f4-discovery-cyw55310)

# Include toolchain file
include("cmake/gcc-arm-none-eabi.cmake")

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Set STM32F4Cube path
set(STM32F4CUBE_PATH "${CMAKE_SOURCE_DIR}/../../3rd-party/STM32CubeF4/")

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Select board
set(BSP STM32F4-Discovery)
set(BSP_COMPONENTS cs43l22 lis302dl lis3dsh)

# Include BSP
include(cmake/bsp.cmake)

# Build information
message("Build: ${CMAKE_BUILD_TYPE}\n")

# Include BTstack.
set(BTSTACK_ROOT ${CMAKE_SOURCE_DIR}/../..)
include(${BTSTACK_ROOT}/tool/cmake/BTstack.cmake)

btstack_declare_port(stm32-f4discovery-cyw55310)
include(${BTSTACK_ROOT}/platform/lwip/btstack_lwip.cmake)
btstack_declare_port_capability(CAPABILITY audio
    GROUPS platform-embedded-audio
    SOURCES port/hal_audio_f4discovery.c
    DEFINES HAVE_HAL_AUDIO
    PUBLIC_INCLUDE_DIRECTORIES
        "${CMAKE_CURRENT_SOURCE_DIR}/port"
        "${BTSTACK_ROOT}/platform/embedded")
btstack_declare_port_capability(CAPABILITY led
    PUBLIC_INCLUDE_DIRECTORIES
        "${CMAKE_CURRENT_SOURCE_DIR}/port"
        "${BTSTACK_ROOT}/platform/embedded")

# PatchRAM file for CYW55310
include(${BTSTACK_ROOT}/chipset/bcm/btstack_bcm_patchram.cmake)
include(${BTSTACK_ROOT}/tool/cmake/BTstackFirmware.cmake)
set(PATCHRAM ${BTSTACK_CYW55310_PATCHRAM_NAME})
set(PATCHRAM_FILE ${BTSTACK_CYW55310_PATCHRAM_FILE})
set(PATCHRAM_PATH ${CMAKE_CURRENT_BINARY_DIR}/${PATCHRAM_FILE})
btstack_add_firmware_download(
    TARGET cyw55310_patchram_download
    OUTPUT ${PATCHRAM_PATH}
    URL ${BTSTACK_CYW55310_PATCHRAM_URL}
    SHA256 ${BTSTACK_CYW55310_PATCHRAM_SHA256}
)

# Convert PatchRAM file into C
add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${PATCHRAM}.c
    DEPENDS ${PATCHRAM_PATH} ${BTSTACK_ROOT}/chipset/bcm/convert_hcd.py
    COMMAND ${Python3_EXECUTABLE}
    ARGS ${BTSTACK_ROOT}/chipset/bcm/convert_hcd.py ${PATCHRAM_PATH} ${CMAKE_CURRENT_BINARY_DIR}
)

set(SOURCES_PORT port/hal_flash_bank_stm32.c port/port.c ${CMAKE_CURRENT_BINARY_DIR}/${PATCHRAM}.c)

# Sources that implement this board's platform, including the generated
# PatchRAM array, are identical for every example. Build them once instead of
# adding them to each executable below.
add_custom_target(cyw55310_patchram_source DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/${PATCHRAM}.c)
add_dependencies(cyw55310_patchram_source cyw55310_patchram_download)

btstack_configure_port(CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/port/btstack_config.h")


include(${BTSTACK_ROOT}/example/requirements.cmake)
set(EXAMPLES ${btstack_declared_applications})
btstack_filter_examples_for_port(EXAMPLES
    CANDIDATES ${EXAMPLES})

set(BTSTACK_STM32_F4_BASE_GROUPS
    core ble-core le-device-db-tlv link-key-db-tlv hci-transport-h4 chipset-bcm
    third-party-micro-ecc third-party-rijndael
    platform-embedded-run-loop platform-embedded-stdin
    platform-embedded-tlv-flash-bank platform-embedded-uart-block
    platform-embedded-hci-dump-stdout)

btstack_set_port_baseline(
        GROUPS ${BTSTACK_STM32_F4_BASE_GROUPS}
        SOURCES ${SOURCES_PORT}
        # These libraries and headers are supplied by the linked CubeMX/BSP
        # targets, so they are not in the resolver's source groups.
        COMPONENTS
            3rd-party/STM32CubeF4/Drivers/CMSIS/Include
            3rd-party/STM32CubeF4/Drivers/CMSIS/Device/ST/STM32F4xx
            3rd-party/STM32CubeF4/Drivers/STM32F4xx_HAL_Driver
            3rd-party/STM32CubeF4/Drivers/BSP
            3rd-party/STM32CubeF4/Middlewares/ST/STM32_Audio/Addons/PDM
        PUBLIC_INCLUDE_DIRECTORIES
            "${CMAKE_CURRENT_SOURCE_DIR}/port"
        PRIVATE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}"
        LINK_LIBRARIES stm32cubemx bsp)

foreach(EXAMPLE IN LISTS EXAMPLES)
    btstack_add_application_library(
        TARGET btstack_${EXAMPLE}_library
        APPLICATION ${EXAMPLE})
    add_dependencies(btstack_${EXAMPLE}_library cyw55310_patchram_source)

    btstack_add_application_executable(${EXAMPLE} APPLICATION ${EXAMPLE})
    btstack_target_warnings(${EXAMPLE} STRICT)
    target_link_libraries(${EXAMPLE} btstack_${EXAMPLE}_library)
endforeach()

btstack_add_info_targets()
