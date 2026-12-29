add_library(spirit_monologue STATIC
    ai/monologue.cpp ai/ollama.cpp ai/backend.cpp ai/subtitles.cpp)
target_include_directories(spirit_monologue
    PRIVATE "${PROJECT_SOURCE_DIR}/third_party/assimp/contrib/rapidjson/include")
target_compile_definitions(spirit_monologue PRIVATE NOMINMAX)
target_link_libraries(spirit_monologue PRIVATE winhttp gdi32 user32)

add_executable(monologue_test tests/monologue_test.cpp)
target_include_directories(monologue_test PRIVATE ai)
target_link_libraries(monologue_test PRIVATE spirit_monologue)
if(MSVC)
    target_compile_options(spirit_monologue PRIVATE /utf-8)
    target_compile_options(monologue_test PRIVATE /utf-8)
endif()
add_test(NAME monologue_unit COMMAND monologue_test)
set_tests_properties(monologue_unit PROPERTIES TIMEOUT 30)
find_package(Python3 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME monologue_endpoint
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_endpoint.py"
                "$<TARGET_FILE:monologue_test>")
    set_tests_properties(monologue_endpoint PROPERTIES TIMEOUT 45)
endif()
