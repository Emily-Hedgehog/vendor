add_library(qa_common INTERFACE)
target_include_directories(qa_common INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_SOURCE_DIR}/exploration/include")
target_compile_definitions(qa_common INTERFACE
    VENDOR_QA_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
    VENDOR_QA_BINARY_DIR="${CMAKE_BINARY_DIR}")
if(MSVC)
    target_compile_options(qa_common INTERFACE /utf-8 /Zc:__cplusplus)
endif()

function(vendor_add_qa_suite target)
    add_executable(${target} ${ARGN})
    target_link_libraries(${target} PRIVATE GTest::gtest_main qa_common)
    # This repository lives under a non-ASCII Windows path. GoogleTest's
    # post-build discovery re-encodes that path and cannot open its JSON
    # result file, so register one CTest entry per executable instead. The
    # executable still reports and runs every TEST/TEST_F case individually.
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES TIMEOUT 180)
endfunction()
