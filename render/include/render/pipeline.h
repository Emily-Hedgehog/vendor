#pragma once
// ============================================================================
//  render/pipeline.h —— 场景渲染流程
//  离屏 FBO（颜色纹理 + 深度模板 RBO）+ 不透明/混合两阶段绘制 + blit 上屏。
// ============================================================================
#include <render/gl.h>
#include <render/mesh.h>
#include <render/material.h>
#include <render/shader.h>
#include <render/lighting.h>

#include <glm/glm.hpp>

namespace render {

struct Scene;

// 离屏渲染目标
class Framebuffer {
public:
    Framebuffer() = default;
    Framebuffer(int w, int h);

    void bind() const;
    static void unbind();
    void blitToScreen(int w, int h) const;

    GLuint colorTexture() const { return color_.get(); }
    int width() const { return w_; }
    int height() const { return h_; }

private:
    int w_ = 0, h_ = 0;
    FramebufferHandle fbo_;
    Texture2DHandle color_;
    RenderbufferHandle depthStencil_;
};

// 场景渲染器：把 Scene 按不透明/混合两遍画到目标 FBO，再 blit 到屏幕
class RenderPipeline {
public:
    RenderPipeline(int w, int h) : target_(w, h) {}

    void render(const Scene& scene, const glm::mat4& view, const glm::mat4& proj,
                const LightingState& lighting, Shader& shader);

private:
    void drawNode(const Node& node, const glm::mat4& parent, const Scene& scene,
                  Shader& shader, bool blend) const;
    void bindMaterial(const Material& mat, const Scene& scene, Shader& shader) const;
    void applyLighting(const LightingState& lighting, const glm::vec3& camPos,
                       Shader& shader) const;

    Framebuffer target_;
};

} // namespace render
