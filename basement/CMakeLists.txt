cmake_minimum_required(VERSION 3.16)
project(basement_anomaly_system LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 复用任务一探索模块（奖励回收），仍然不链接任何底层引擎库。
add_library(exploration_for_basement STATIC
    ../exploration/src/exploration_system.cpp)
target_include_directories(exploration_for_basement PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../exploration/include)

add_library(basement_anomaly STATIC src/anomaly_system.cpp)
target_include_directories(basement_anomaly PUBLIC include)
target_link_libraries(basement_anomaly PUBLIC exploration_for_basement)
if(MSVC)
    target_compile_options(exploration_for_basement PRIVATE /utf-8)
    target_compile_options(basement_anomaly PRIVATE /utf-8)
endif()

enable_testing()
add_executable(anomaly_tests tests/anomaly_tests.cpp)
target_link_libraries(anomaly_tests PRIVATE basement_anomaly)
if(MSVC)
    target_compile_options(anomaly_tests PRIVATE /utf-8)
endif()
add_test(NAME basement_anomaly_unit
    COMMAND anomaly_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/config/anomalies.json"
        "${CMAKE_CURRENT_SOURCE_DIR}/../exploration/config/collectibles.json")
