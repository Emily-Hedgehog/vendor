vendor_add_qa_suite(qa_haunt_ai_tests
    test_ghost_state.cpp
    test_ghost_route.cpp
    test_death_flow.cpp
    test_monologue.cpp
    test_language_fallback.cpp)
target_link_libraries(qa_haunt_ai_tests PRIVATE spirit_monologue)
target_include_directories(qa_haunt_ai_tests PRIVATE
    "${CMAKE_SOURCE_DIR}/opengltest/src"
    "${CMAKE_SOURCE_DIR}/gameplay/ai")
