vendor_add_qa_suite(qa_player_tests
    test_player_controls.cpp
    test_interaction_bounds.cpp
    test_pickup.cpp
    test_inventory.cpp
    test_access_progress.cpp)
target_link_libraries(qa_player_tests PRIVATE qa_exploration glm::glm)
target_include_directories(qa_player_tests PRIVATE
    "${CMAKE_SOURCE_DIR}/opengltest/include"
    "${CMAKE_SOURCE_DIR}/third_party/assimp/include"
    "${CMAKE_BINARY_DIR}/third_party/assimp/include"
    "${CMAKE_SOURCE_DIR}/third_party/glad/include"
    "${CMAKE_SOURCE_DIR}/third_party/glm")
