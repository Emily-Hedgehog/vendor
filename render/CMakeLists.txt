cmake_minimum_required(VERSION 3.16)

# ============================================================================
#  render —— 渲染子系统静态库
#  模型加载 / 纹理管理 / 光照 / 着色器管理 / 场景渲染流程
#
#  依赖目标（由父项目或 find_package 提供，仓库的 third_party 已构建这些）：
#    OpenGL::GL、glad、glm::glm、assimp
#  集成方式：在仓库顶层 CMakeLists 里 add_subdirectory(render)
# ============================================================================

add_library(render STATIC
    src/shader.cpp
    src/mesh.cpp
    src/model_loader.cpp
    src/pipeline.cpp
)

target_include_directories(render PUBLIC include)

target_link_libraries(render PUBLIC
    OpenGL::GL
    glad
    glm::glm
    assimp
)

target_compile_features(render PUBLIC cxx_std_17)
