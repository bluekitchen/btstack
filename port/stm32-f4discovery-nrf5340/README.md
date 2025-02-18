# BTstack Port for STM32 F4 Discovery Board with nRF5340

This port uses the STM32 F4 Discovery Board with an NRF5340 (Audio) Development Kit
STCubeMX was used to provide the HAL, initialize the device, and create an initial CMakeLists.txt. For easy development, Ozone project files are generated as well.

## Hardware

- [STM32 F4 Discovery Board](http://www.st.com/en/evaluation-tools/stm32f4discovery.html)
- One of these:
	- nRF5340 Audio Dev Kit
	- nRF5340 Development Kit
	- nRF54L15 Development Kit


## Software

The build system uses CMake. To build all examples, run `cmake` and `make` in the build folder. The examples are built with
    
    $ mkdir build
    $ cd build
    $ cmake ..
    $ make

All examples and the .jedbug Ozone project files are placed in the 'build' folder.

## Flash And Run The Examples

Cmake builds different versions: 
- example.elf: .elf file with all debug information
- example.bin: .bin file that can be used for flashing

There are different options to flash and debug the F4 Discovery board. The F4 Discovery boards comes with an on-board [ST-Link programmer and debugger](https://www.st.com/en/development-tools/st-link-v2.html). As an alternative, the ST-Link programmer can be replaced by an [SEGGER J-Link OB](https://www.segger.com/products/debug-probes/j-link/models/other-j-links/st-link-on-board/). Finally, the STM32 can be programmed with any ARM Cortex JTAG or SWD programmer via the SWD jumper.

## Run Example Project using Ozone

When using an external J-Link programmer or after installing J-Link OB on the F4 Discovery board, you can flash and debug using the cross-platform [SEGGER Ozone Debugger](https://www.segger.com/products/development-tools/ozone-j-link-debugger/). It is included in some J-Link programmers or can be used for free for evaluation usage.

Just start Ozone and open the .jdebug file in the build folder. When compiled with "ENABLE_SEGGER_RTT", the debug output shows up in the Terminal window of Ozone. 


## Debug output

All debug output can be either send via SEGGER RTT or via USART2. To get the console from USART2, connect PA2 (USART2 TX) of the Discovery board to an USB-2-UART adapter and open a terminal at 115200.

In src/btstack_config.h resp. in example/btstack_config.h of the generated projects, additional debug information can be enabled by uncommenting ENABLE_LOG_INFO.

Also, the full packet log can be enabled in src/port.c resp. btstack/port/stm32-f4discovery-cc256x/src/port.c by uncommenting the hci_dump_init(..) line. The console output can then be converted into .pklg files for OS X PacketLogger or WireShark by running tool/create_packet_log.py

## GATT Database
In BTstack, the GATT Database is defined via the .gatt file in the example folder. The CMakeLists.txt contains rules to update the .h file when the .gatt was modified.


## Maintainer Notes - Updating The Port

The Audio BSP is from the STM32F4Cube V1.16 firmware and not generated from STM32CubeMX. To update the HAL, run 'generate code' in CubeMX. After that, make sure to re-apply the patches to the UART and check if the hal config was changed.

## High Accuracy Audio Timing
We use TIM3 to count I2S Bit Clock ticks and use TIM2 as 1 Mhz clock with TIM2 Channel 1 Input Capture to get microsecond timestamps of the audio frames.
In addition, TIM2 Channel 2 is used to get microsecond timestamps of an external event, e.g. for Bluetooth ISO Time synchronization.

Hardware setup: connect the following pins:
- PC10 with PD2 (I2S3_CK to ETR 2 of TIM3)
- PC6 with PA15 (Channel1 Output Compare of TIM3 to TIM2 Channel 1 Input Capture)
- PA1 to the extern Bluetotoh ISO Time synchronization signal

### Pinout

Signal direction as seen from the STM32F4.

| PIN       | MCU  | Direction |
|-----------|------|-----------|
| TX        | PD8  | out       |
| RX        | PD9  | in        |
| RTS       | PD12 | out       |
| CTS       | PD11 | in        |
|-----------|------|-----------|
| Time Sync | PA1  | in        |
|-----------|------|-----------|
| I2S3_CK   | PC10 | out       |
| I2S3_SD   | PC12 | out       |
| I2S3_WS   | PA4  | out       |
| I2S3_MCK  | PC7  | out       |
|-----------|------|-----------|

