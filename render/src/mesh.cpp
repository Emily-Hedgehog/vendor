#include <render/mesh.h>

#include <cstddef>

namespace render {

Mesh::Mesh(std::vector<Vertex> vertices, std::vector<unsigned int> indices,
           unsigned int materialIndex)
    : vertices_(std::move(vertices)),
      indices_(std::move(indices)),
      materialIndex_(materialIndex) {
    upload();
}

void Mesh::upload() {
    GLuint vao = 0, vbo = 0, ebo = 0, ovao = 0;
    glGenVertexArrays(1, &vao);
    glGenVertexArrays(1, &ovao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vertices_.size() * sizeof(Vertex)),
                 vertices_.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(indices_.size() * sizeof(unsigned int)),
                 indices_.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, position));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, tangent));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, bitangent));
    for (int i = 0; i < 4; ++i) {
        glEnableVertexAttribArray(4 + i);
        glVertexAttribPointer(4 + i, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              (void*)(offsetof(Vertex, uv) + i * sizeof(glm::vec2)));
    }
    glBindVertexArray(0);

    // 描边 VAO：只复用 position（location 0）
    glBindVertexArray(ovao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, position));
    glBindVertexArray(0);

    vao_.reset(vao);
    outlineVao_.reset(ovao);
    vbo_.reset(vbo);
    ebo_.reset(ebo);
}

void Mesh::draw() const {
    glBindVertexArray(vao_.get());
    glDrawElements(GL_TRIANGLES, (GLsizei)indices_.size(), GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

void Mesh::drawOutline() const {
    glBindVertexArray(outlineVao_.get());
    glDrawElements(GL_TRIANGLES, (GLsizei)indices_.size(), GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

} // namespace render
