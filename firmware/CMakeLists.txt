# Bytebeat firmware for the Raspberry Pi Pico 2 (RP2350, Arm cores).
#   make firmware-hwtest   (from the repository root)
# Pico SDK: sdk/pico-sdk, else CVSpeak's copy (../CVSpeak/sdk/pico-sdk), or pass -DPICO_SDK_PATH.
# Output: build/firmware-hwtest/bytebeat_hwtest.uf2. Hold BOOTSEL, plug in, drag it onto RP2350.

cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico2 CACHE STRING "Board type")
set(PICO_PLATFORM rp2350-arm-s CACHE STRING "Platform")
if(NOT DEFINED PICO_SDK_PATH AND NOT DEFINED ENV{PICO_SDK_PATH})
    if(EXISTS ${CMAKE_CURRENT_LIST_DIR}/../sdk/pico-sdk)
        set(PICO_SDK_PATH ${CMAKE_CURRENT_LIST_DIR}/../sdk/pico-sdk)
    else()
        set(PICO_SDK_PATH ${CMAKE_CURRENT_LIST_DIR}/../../CVSpeak/sdk/pico-sdk)
    endif()
endif()

include(pico_sdk_import.cmake)

project(bytebeat C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

# Hardware test (bring-up): LEDs, buttons, gates, knobs, CVs, PITCH, DAC.
add_executable(bytebeat_hwtest
    src/hwtest.cpp
    src/mcp4822.cpp
)
target_include_directories(bytebeat_hwtest PRIVATE src)
target_compile_options(bytebeat_hwtest PRIVATE -O2 -Wall -Wextra -Wdouble-promotion -Wno-unused-parameter)
target_link_libraries(bytebeat_hwtest
    pico_stdlib
    pico_multicore
    hardware_adc
    hardware_spi
)
pico_set_binary_type(bytebeat_hwtest copy_to_ram)   # no flash-cache stalls in the DAC loop
pico_enable_stdio_usb(bytebeat_hwtest 1)            # debug text over USB serial
pico_enable_stdio_uart(bytebeat_hwtest 0)           # GP0/GP1 are LEDs
pico_set_program_name(bytebeat_hwtest "Bytebeat HW test")
pico_add_extra_outputs(bytebeat_hwtest)
