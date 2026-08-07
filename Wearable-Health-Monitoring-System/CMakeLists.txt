cmake_minimum_required(VERSION 3.13)

# Set board type to Pico 2
set(PICO_BOARD pico2 CACHE STRING "Board type")

include(pico_sdk_import.cmake)

project(max30100 C CXX ASM)

pico_sdk_init()

add_executable(max30100 main.c)

# USB ENABLED, UART DISABLED
pico_enable_stdio_uart(max30100 0)
pico_enable_stdio_usb(max30100 1)

target_link_libraries(max30100 
    pico_stdlib 
    hardware_i2c 
    hardware_spi
    pico_stdio_usb # critical: added now for usb serial support
    m              # added now for math functions
)

target_include_directories(max30100 PRIVATE ${CMAKE_CURRENT_LIST_DIR})

pico_add_extra_outputs(max30100)
