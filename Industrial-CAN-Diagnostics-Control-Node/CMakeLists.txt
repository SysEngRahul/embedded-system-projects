cmake_minimum_required(VERSION 3.13)

# ---------------------------------------------------------------------
# Pull in the Pico SDK. Requires the PICO_SDK_PATH environment variable
# to point at a checkout of https://github.com/raspberrypi/pico-sdk,
# or pico_sdk_import.cmake to be placed alongside this file (copy it
# from $PICO_SDK_PATH/external/pico_sdk_import.cmake).
# ---------------------------------------------------------------------
include(pico_sdk_import.cmake)

project(industrial_can_node C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# Target board: Raspberry Pi Pico 2 (RP2350). Override with
# `cmake -DPICO_BOARD=pico2 ..` if not picked up automatically.
set(PICO_BOARD pico2 CACHE STRING "Board type")

pico_sdk_init()

# Build a second-node firmware image with `cmake -DNODE_ID=2 ..`
set(NODE_ID 1 CACHE STRING "CAN node identity (1..254), unique per physical board")

add_executable(industrial_can_node
    src/main.c
    src/app/application.c
    src/app/node_state.c
    src/drivers/spi.c
    src/drivers/mcp2515.c
    src/can/can_manager.c
    src/can/can_protocol.c
    src/can/can_diagnostics.c
    src/services/heartbeat.c
    src/services/telemetry.c
    src/services/fault_manager.c
    src/services/watchdog.c
)

target_include_directories(industrial_can_node PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/include
)

target_compile_definitions(industrial_can_node PRIVATE
    BOARD_NODE_ID=${NODE_ID}
)

target_link_libraries(industrial_can_node
    pico_stdlib
    hardware_spi
    hardware_gpio
    hardware_adc
    hardware_watchdog
)

# USB serial for the printf() debug log in application.c; disable UART
# since GP16-GP20 are used by the MCP2515 SPI wiring.
pico_enable_stdio_usb(industrial_can_node 1)
pico_enable_stdio_uart(industrial_can_node 0)

pico_add_extra_outputs(industrial_can_node)

# ---------------------------------------------------------------------
# Optional: host-side unit tests for the pure protocol encode/decode
# logic (no Pico SDK / hardware dependency). Build with:
#   cmake -S tests -B build-tests && cmake --build build-tests && ctest --test-dir build-tests
# See tests/CMakeLists.txt.
# ---------------------------------------------------------------------
