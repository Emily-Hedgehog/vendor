#pragma once
// ============================================================================
//  render/mesh.h —— 网格与场景节点
//  顶点布局与 load_cube.vs 一致：pos/normal/tangent/bitangent + 4×UV。
// ============================================================================
#include <render/gl.h>

#include <glm/glm.hpp>

#include <memory>
#include <string>
#include <vector>

namespace render {

struct Vertex {
    glm::vec3 position{0.0f};
    glm::vec3 normal{0.0f};
    glm::vec3 tangent{0.0f};
    glm::vec3 bitangent{0.0f};
    glm::vec2 uv[4]{};
};

// 网格：上传顶点/索引，持有 VAO/VBO/EBO；另有 outlineVAO 供描边
class Mesh {
public:
    Mesh() = default;
    Mesh(std::vector<Vertex> vertices, std::vector<unsigned int> indices,
         unsigned int materialIndex);

    void draw() const;          // 画本体
    void drawOutline() const;   // 画描边（复用 VBO 的 outlineVAO）

    unsigned int materialIndex() const { return materialIndex_; }
    const std::vector<Vertex>& vertices() const { return vertices_; }
    const std::vector<unsigned int>& indices() const { return indices_; }

private:
    void upload();

    std::vector<Vertex> vertices_;
    std::vector<unsigned int> indices_;
    unsigned int materialIndex_ = 0;

    VertexArrayHandle vao_, outlineVao_;
    BufferHandle vbo_, ebo_;
};

// 场景节点（组合模式）：层次 + 局部/全局矩阵 + 网格引用
class Node {
public:
    std::string name;
    glm::mat4 localTransform{1.0f};
    glm::mat4 modelMatrix{1.0f};
    std::vector<unsigned int> meshIndices;
    std::vector<std::unique_ptr<Node>> children;
};

} // namespace render
