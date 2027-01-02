vendor_add_qa_suite(qa_basement_tests
    test_anomaly_events.cpp
    test_repair_flow.cpp
    test_sound_memory.cpp
    test_puzzle_rules.cpp
    test_config_editor.cpp)
target_link_libraries(qa_basement_tests PRIVATE qa_basement qa_exploration)
target_include_directories(qa_basement_tests PRIVATE
    "${CMAKE_SOURCE_DIR}/gameplay/repairs")
