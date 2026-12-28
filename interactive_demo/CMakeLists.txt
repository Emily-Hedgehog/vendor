cmake_minimum_required(VERSION 3.16)
project(vendor_interactive_demo LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(OpenGL REQUIRED)
set(TP "${CMAKE_CURRENT_SOURCE_DIR}/../third_party")

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
add_subdirectory("${TP}/glfw" "${CMAKE_CURRENT_BINARY_DIR}/glfw" EXCLUDE_FROM_ALL)

add_library(demo_glad STATIC "${TP}/glad/src/gl.c")
target_include_directories(demo_glad PUBLIC "${TP}/glad/include")

add_library(demo_imgui STATIC
    "${TP}/imgui/imgui.cpp"
    "${TP}/imgui/imgui_widgets.cpp"
    "${TP}/imgui/imgui_draw.cpp"
    "${TP}/imgui/imgui_tables.cpp"
    "${TP}/imgui/backends/imgui_impl_glfw.cpp"
    "${TP}/imgui/backends/imgui_impl_opengl3.cpp"
)
target_include_directories(demo_imgui PUBLIC "${TP}/imgui" "${TP}/imgui/backends")
target_link_libraries(demo_imgui PUBLIC demo_glad glfw OpenGL::GL)
if(MSVC)
    target_compile_options(demo_imgui PRIVATE /utf-8)
endif()

add_executable(interactive_demo
    src/demo.cpp
    "${CMAKE_CURRENT_SOURCE_DIR}/../exploration/src/exploration_system.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../basement/src/anomaly_system.cpp"
)
target_include_directories(interactive_demo PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../exploration/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../basement/include"
)
target_compile_definitions(interactive_demo PRIVATE
    GLFW_INCLUDE_NONE
    DEMO_SOURCE_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/.."
)
target_link_libraries(interactive_demo PRIVATE
    demo_imgui
)
if(MSVC)
    target_compile_options(interactive_demo PRIVATE /utf-8)
endif()
set_target_properties(interactive_demo PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/bin"
)
