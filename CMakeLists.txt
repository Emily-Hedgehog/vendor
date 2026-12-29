cmake_minimum_required(VERSION 3.26)
project(vendor LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(OpenGL REQUIRED)
add_subdirectory(third_party EXCLUDE_FROM_ALL)
set(ui third_party/imgui)
add_library(imgui STATIC ${ui}/imgui.cpp ${ui}/imgui_widgets.cpp ${ui}/imgui_draw.cpp
    ${ui}/imgui_tables.cpp ${ui}/backends/imgui_impl_glfw.cpp ${ui}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui PUBLIC ${ui} ${ui}/backends)
target_link_libraries(imgui PRIVATE glfw OpenGL::GL)
enable_testing()
foreach(app opengltest jelt_test)
    file(GLOB headers CONFIGURE_DEPENDS ${app}/include/*.h)
    add_executable(${app} common/desktop.cpp ${app}/src/main.cpp ${app}/src/skybox.cpp ${headers})
    target_include_directories(${app} PRIVATE ${app}/include common)
    target_compile_definitions(${app} PRIVATE GLFW_INCLUDE_NONE NOMINMAX)
    target_link_libraries(${app} PRIVATE OpenGL::GL glad glfw glm::glm assimp Jolt)
    if(MSVC)
        target_compile_options(${app} PRIVATE /utf-8 /bigobj /Zc:__cplusplus)
    endif()
    set_target_properties(${app} PROPERTIES DEBUG_POSTFIX "_debug"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/${app}/$<0:>"
        VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:${app}>")
    add_test(NAME ${app}_smoke COMMAND ${app} --smoke-test)
    set_tests_properties(${app}_smoke PROPERTIES TIMEOUT 90 FAIL_REGULAR_EXPRESSION "ERROR::")
endforeach()
add_subdirectory(gameplay)
target_include_directories(opengltest PRIVATE "${CMAKE_SOURCE_DIR}")
target_link_libraries(opengltest PRIVATE spirit_monologue)
set(OPENAL_ROOT "${CMAKE_SOURCE_DIR}/third_party/openal")
add_library(direction STATIC direction/src/direction_system.cpp direction/src/mission.cpp)
target_include_directories(direction PUBLIC direction/include)
add_executable(direction_tests tests/direction_tests.cpp)
target_link_libraries(direction_tests PRIVATE direction)
if(MSVC)
    target_compile_options(direction PRIVATE /utf-8)
    target_compile_options(direction_tests PRIVATE /utf-8)
endif()
add_test(NAME direction_behavior COMMAND direction_tests)
add_executable(guidance_overlay_tests tests/guidance_overlay_tests.cpp)
target_include_directories(guidance_overlay_tests PRIVATE opengltest/src)
target_link_libraries(guidance_overlay_tests PRIVATE direction)
if(MSVC)
    target_compile_options(guidance_overlay_tests PRIVATE /utf-8)
endif()
add_test(NAME guidance_overlay COMMAND guidance_overlay_tests)
target_sources(opengltest PRIVATE
    opengltest/src/gameEngine.cpp
    opengltest/src/game_audio.cpp
    opengltest/src/spatial_audio_controller.cpp
    "${CMAKE_SOURCE_DIR}/exploration/src/exploration_system.cpp"
    "${CMAKE_SOURCE_DIR}/basement/src/anomaly_system.cpp"
)
target_include_directories(opengltest PRIVATE
    "${OPENAL_ROOT}/include"
    "${CMAKE_SOURCE_DIR}/exploration/include"
    "${CMAKE_SOURCE_DIR}/basement/include"
)
target_link_libraries(opengltest PRIVATE
    direction imgui
    freetype
    "${OPENAL_ROOT}/lib/Win64/OpenAL32.lib"
)
add_custom_command(TARGET opengltest POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${OPENAL_ROOT}/bin/Win64/OpenAL32.dll"
        "$<TARGET_FILE_DIR:opengltest>/OpenAL32.dll"
    COMMENT "Copy OpenAL32.dll next to opengltest"
)
target_sources(jelt_test PRIVATE jelt_test/src/file_dialog.cpp)
target_link_libraries(jelt_test PRIVATE imgui comdlg32)
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT opengltest)
add_custom_target(vendor_apps DEPENDS opengltest jelt_test)

add_executable(haunt_tests tests/haunt_tests.cpp)
target_include_directories(haunt_tests PRIVATE opengltest/src)
add_test(NAME haunt_behavior COMMAND haunt_tests)
add_test(NAME haunt_playtest COMMAND opengltest --haunt-playtest)
set_tests_properties(haunt_playtest PROPERTIES TIMEOUT 120
    PASS_REGULAR_EXPRESSION "PASS: three chapters" FAIL_REGULAR_EXPRESSION "ERROR::")
add_dependencies(vendor_apps haunt_tests monologue_test direction_tests guidance_overlay_tests)

