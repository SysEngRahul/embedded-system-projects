cmake_minimum_required(VERSION 3.13)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.2.0)
set(toolchainVersion RISCV_ZCB_RPI_2_2_0_2)
set(picotoolVersion 2.2.0-a4)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================

# Set board type to Pico 2
set(PICO_BOARD pico2 CACHE STRING "Board type")

include(pico_sdk_import.cmake)

project(data_acq_v5 C CXX ASM)

pico_sdk_init()

add_executable(data_acq_v5 main.c
    ds3231.c
    adxl345.c
    dht11.c
    ads1115.c
    w25qxx.c
    frame.c
    ssd1306.c)

# USB ENABLED, UART DISABLED
pico_enable_stdio_uart(data_acq_v5 0)
pico_enable_stdio_usb(data_acq_v5 1)

target_link_libraries(data_acq_v5 
     pico_stdlib
    hardware_spi
    hardware_i2c
    hardware_gpio             # added now for math functions
)

target_include_directories(data_acq_v5 PRIVATE ${CMAKE_CURRENT_LIST_DIR})

pico_add_extra_outputs(data_acq_v5)
