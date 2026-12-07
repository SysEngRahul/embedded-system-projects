cmake_minimum_required(VERSION 3.13)
project(iccm VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_options(-Wall -Wextra -Wpedantic)

find_package(PkgConfig REQUIRED)
pkg_check_modules(MOSQUITTO REQUIRED libmosquitto)
pkg_check_modules(GPIOD REQUIRED libgpiod)

include_directories(${CMAKE_SOURCE_DIR}/include)

file(GLOB_RECURSE ICCM_SOURCES CONFIGURE_DEPENDS
    src/common/*.cpp
    src/drivers/*.cpp
    src/core/*.cpp
    src/communication/*.cpp
    src/application/*.cpp
)

add_executable(iccm src/main.cpp ${ICCM_SOURCES})

target_include_directories(iccm PRIVATE ${MOSQUITTO_INCLUDE_DIRS} ${GPIOD_INCLUDE_DIRS})
target_link_libraries(iccm PRIVATE
    ${MOSQUITTO_LIBRARIES}
    ${GPIOD_LIBRARIES}
    pthread
)
target_link_directories(iccm PRIVATE ${MOSQUITTO_LIBRARY_DIRS} ${GPIOD_LIBRARY_DIRS})

install(TARGETS iccm RUNTIME DESTINATION bin)
install(FILES config/iccm.conf DESTINATION /etc/iccm RENAME iccm.conf)

# --- Optional unit tests (built only if requested) --------------------------
option(ICCM_BUILD_TESTS "Build unit tests (no hardware required)" OFF)
if(ICCM_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
