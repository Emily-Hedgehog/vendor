vendor_add_qa_suite(qa_rendering_tests
    test_photo_chain.cpp
    test_ghost_visibility.cpp
    test_dynamic_light.cpp
    test_render_resources.cpp
    test_camera.cpp)
target_link_libraries(qa_rendering_tests PRIVATE
    qa_exploration qa_basement spirit_monologue glad glm::glm)
target_include_directories(qa_rendering_tests PRIVATE
    "${CMAKE_SOURCE_DIR}/render/include"
    "${CMAKE_SOURCE_DIR}/opengltest/include"
    "${CMAKE_SOURCE_DIR}/opengltest/src"
    "${CMAKE_SOURCE_DIR}/third_party/assimp/include"
    "${CMAKE_BINARY_DIR}/third_party/assimp/include"
    "${CMAKE_SOURCE_DIR}/third_party/glad/include"
    "${CMAKE_SOURCE_DIR}/third_party/glm")
