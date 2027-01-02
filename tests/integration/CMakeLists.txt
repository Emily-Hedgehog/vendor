vendor_add_qa_suite(qa_integration_tests
    test_save_restore.cpp
    test_performance.cpp
    test_system_integration.cpp)
target_link_libraries(qa_integration_tests PRIVATE
    qa_exploration qa_basement spirit_monologue)
target_include_directories(qa_integration_tests PRIVATE
    "${CMAKE_SOURCE_DIR}/gameplay/repairs"
    "${CMAKE_SOURCE_DIR}/gameplay/ai")

find_program(NODE_EXECUTABLE NAMES node node.exe)
if(NOT NODE_EXECUTABLE AND EXISTS "D:/node.exe")
    set(NODE_EXECUTABLE "D:/node.exe")
endif()
if(NODE_EXECUTABLE)
    if(EXISTS "${CMAKE_SOURCE_DIR}/.tools/node_modules/playwright-core/package.json")
        set(QA_NODE_MODULES "${CMAKE_SOURCE_DIR}/.tools/node_modules")
    else()
        set(QA_NODE_MODULES "${CMAKE_CURRENT_SOURCE_DIR}/ui/node_modules")
    endif()
    add_test(NAME qa_story_flow
        COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/ui/story.spec.cjs")
    set_tests_properties(qa_story_flow PROPERTIES
        TIMEOUT 120
        ENVIRONMENT "QA_REPO_ROOT=${CMAKE_SOURCE_DIR};NODE_PATH=${QA_NODE_MODULES}")
    add_test(NAME qa_ui_playwright
        COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/ui/ui.spec.cjs")
    set_tests_properties(qa_ui_playwright PROPERTIES
        TIMEOUT 240
        ENVIRONMENT "QA_REPO_ROOT=${CMAKE_SOURCE_DIR};NODE_PATH=${QA_NODE_MODULES}")
endif()
