add_executable(test_calibration test_calibration.cpp
    ${CMAKE_SOURCE_DIR}/src/core/calibration.cpp)
target_include_directories(test_calibration PRIVATE ${CMAKE_SOURCE_DIR}/include)
add_test(NAME test_calibration COMMAND test_calibration)

add_executable(test_condition test_condition.cpp
    ${CMAKE_SOURCE_DIR}/src/core/condition_analyzer.cpp)
target_include_directories(test_condition PRIVATE ${CMAKE_SOURCE_DIR}/include)
add_test(NAME test_condition COMMAND test_condition)

add_executable(test_alarm test_alarm.cpp
    ${CMAKE_SOURCE_DIR}/src/core/alarm_manager.cpp)
target_include_directories(test_alarm PRIVATE ${CMAKE_SOURCE_DIR}/include)
add_test(NAME test_alarm COMMAND test_alarm)

add_executable(test_telemetry test_telemetry.cpp
    ${CMAKE_SOURCE_DIR}/src/core/telemetry_manager.cpp
    ${CMAKE_SOURCE_DIR}/src/core/calibration.cpp
    ${CMAKE_SOURCE_DIR}/src/core/condition_analyzer.cpp
    ${CMAKE_SOURCE_DIR}/src/core/alarm_manager.cpp
    ${CMAKE_SOURCE_DIR}/src/common/types.cpp)
target_include_directories(test_telemetry PRIVATE ${CMAKE_SOURCE_DIR}/include)
add_test(NAME test_telemetry COMMAND test_telemetry)
