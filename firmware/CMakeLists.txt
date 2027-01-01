# Bytebeat firmware for the Raspberry Pi Pico 2 (RP2350, Arm cores).
#   make firmware          (from the repository root): the module, build/firmware/bytebeat.uf2
#   make firmware-hwtest   the bring-up test, build/firmware-hwtest/bytebeat_hwtest.uf2
#   make firmware-bench    bare Pico 2 timing + flash check, build/firmware-bench/bytebeat_bench.uf2
# Pico SDK: sdk/pico-sdk, else CVSpeak's copy (../CVSpeak/sdk/pico-sdk), or pass -DPICO_SDK_PATH.
# Flash: hold BOOTSEL, plug in, drag the .uf2 onto RP2350.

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

# The SDK puts a dummy block first in each .uf2 (erratum RP2350-E10), at 0x10FFFF00: the end of a 16 MB flash. On the Pico
# 2's 4 MB that wraps around to the last sector, where the settings are, so dragging the file onto the RP2350 drive erased
# the calibration. One sector lower, nothing is stored. tools/check_uf2.py checks it.
set(E10_BLOCK "--abs-block;0x10ffef00")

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
set_target_properties(bytebeat_hwtest PROPERTIES PICOTOOL_EXTRA_UF2_ARGS "${E10_BLOCK}")
pico_add_extra_outputs(bytebeat_hwtest)

# Keeps each equation operation's own jump to the next one (dsp/src/program.cpp): GCC would merge them again.
set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/../dsp/src/program.cpp PROPERTIES COMPILE_OPTIONS "-fno-gcse;-fno-crossjumping")

# 48 kHz audio with the Pico at 192 MHz (rated 150): 4000 cycles a sample, enough for the heaviest custom equations with
# every effect on. 12 MHz x 128 = 1536 MHz, / 4 / 2 = 192 MHz. Core voltage 1.15 V instead of 1.10.
set(MODULE_CLOCK BYTEBEAT_RATE=48000 SYS_CLK_HZ=192000000
    PLL_SYS_VCO_FREQ_HZ=1536000000 PLL_SYS_POSTDIV1=4 PLL_SYS_POSTDIV2=2
    SYS_CLK_VREG_VOLTAGE_AUTO_ADJUST=1 SYS_CLK_VREG_VOLTAGE_MIN=VREG_VOLTAGE_1_15)

# The module: the shared dsp/ engine (as the VCV plugin) on the panel.
set(DSP ${CMAKE_CURRENT_LIST_DIR}/../dsp)
file(GLOB DSP_SOURCES ${DSP}/src/*.cpp)
add_executable(bytebeat
    src/main.cpp
    src/controls.cpp
    src/settings.cpp
    src/mcp4822.cpp
    ${DSP_SOURCES}
)
target_include_directories(bytebeat PRIVATE src ${DSP}/include)
target_compile_options(bytebeat PRIVATE -O2 -Wall -Wextra -Wdouble-promotion -Wno-unused-parameter)
target_link_libraries(bytebeat
    hardware_exception
    pico_stdlib
    pico_multicore
    hardware_adc
    hardware_flash
    hardware_pwm
    hardware_spi
    hardware_sync
)
pico_set_binary_type(bytebeat copy_to_ram)   # required: core 1 keeps running while core 0 writes the flash
pico_enable_stdio_usb(bytebeat 1)
pico_enable_stdio_uart(bytebeat 0)
pico_set_program_name(bytebeat "Bytebeat")
target_compile_definitions(bytebeat PRIVATE ${MODULE_CLOCK})
set_target_properties(bytebeat PROPERTIES PICOTOOL_EXTRA_UF2_ARGS "${E10_BLOCK}")
pico_add_extra_outputs(bytebeat)

# Bench (bare Pico 2, no board): the module's audio loop under every equation / effect / mode, cycle counts and
# late samples over USB serial, plus a flash save / reload check. See firmware/README.md.
add_executable(bytebeat_bench
    src/bench.cpp
    src/settings.cpp
    src/mcp4822.cpp
    ${DSP_SOURCES}
)
target_compile_definitions(bytebeat_bench PRIVATE ${MODULE_CLOCK})
target_include_directories(bytebeat_bench PRIVATE src ${DSP}/include)
target_compile_options(bytebeat_bench PRIVATE -O2 -Wall -Wextra -Wdouble-promotion -Wno-unused-parameter)
target_link_libraries(bytebeat_bench
    pico_stdlib
    pico_multicore
    hardware_flash
    hardware_spi
    hardware_sync
)
pico_set_binary_type(bytebeat_bench copy_to_ram)
pico_enable_stdio_usb(bytebeat_bench 1)
pico_enable_stdio_uart(bytebeat_bench 0)
pico_set_program_name(bytebeat_bench "Bytebeat bench")
set_target_properties(bytebeat_bench PROPERTIES PICOTOOL_EXTRA_UF2_ARGS "${E10_BLOCK}")
pico_add_extra_outputs(bytebeat_bench)
