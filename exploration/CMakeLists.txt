cmake_minimum_required(VERSION 3.16)
project(exploration_system LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 独立领域模块：不链接 OpenGL / GLFW / Assimp / Jolt / gameEngine。
add_library(exploration STATIC src/exploration_system.cpp)
target_include_directories(exploration PUBLIC include)
if(MSVC)
    target_compile_options(exploration PRIVATE /utf-8)
endif()

enable_testing()
add_executable(exploration_tests tests/exploration_tests.cpp)
target_link_libraries(exploration_tests PRIVATE exploration)
if(MSVC)
    target_compile_options(exploration_tests PRIVATE /utf-8)
endif()
add_test(NAME exploration_unit
    COMMAND exploration_tests "${CMAKE_CURRENT_SOURCE_DIR}/config/collectibles.json")
