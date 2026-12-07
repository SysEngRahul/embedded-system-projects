cmake_minimum_required(VERSION 3.13)
project(industrial_can_node_tests C)

set(CMAKE_C_STANDARD 11)

set(SRC ${CMAKE_CURRENT_LIST_DIR}/..)

# 1) Pure application-layer protocol encode/decode - zero dependencies.
add_executable(test_can_protocol
    test_can_protocol.c
    ${SRC}/src/can/can_protocol.c
)
target_include_directories(test_can_protocol PRIVATE ${SRC}/include)

# 2) MCP2515 driver, linked against a register-level SPI mock instead of
#    the real Pico SDK SPI peripheral.
add_executable(test_mcp2515
    test_mcp2515.c
    mocks/spi_mock.c
    ${SRC}/src/drivers/mcp2515.c
)
target_include_directories(test_mcp2515 PRIVATE ${SRC}/include)

# 3) fault_manager, linked against a can_manager stub so bus-off/recovery
#    backoff behaviour can be driven deterministically.
add_executable(test_fault_manager
    test_fault_manager.c
    mocks/can_manager_stub.c
    ${SRC}/src/services/fault_manager.c
    ${SRC}/src/can/can_protocol.c
)
target_include_directories(test_fault_manager PRIVATE ${SRC}/include)

enable_testing()
add_test(NAME can_protocol   COMMAND test_can_protocol)
add_test(NAME mcp2515        COMMAND test_mcp2515)
add_test(NAME fault_manager  COMMAND test_fault_manager)
