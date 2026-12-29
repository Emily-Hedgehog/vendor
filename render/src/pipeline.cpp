#include <render/pipeline.h>
#include <render/model_loader.h>

#include <glm/gtc/matrix_transform.hpp>

namespace render {

Framebuffer::Framebuffer(int w, int h) : w_(w), h_(h) {
    GLuint fbo = 0, col = 0, rbo = 0;
    glGenFramebuffers(1, &fbo);
    glGenTextures(1, &col);
    glGenRenderbuffers(1, &rbo);

    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glBindTexture(GL_TEXTURE_2D, col);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, col, 0);

    glBindRenderbuffer(GL_RENDERBUFFER, rbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rbo);

    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    fbo_.reset(fbo);
    color_.reset(col);
    depthStencil_.reset(rbo);
}

void Framebuffer::bind() const { glBindFramebuffer(GL_FRAMEBUFFER, fbo_.get()); }
void Framebuffer::unbind() { glBindFramebuffer(GL_FRAMEBUFFER, 0); }

void Framebuffer::blitToScreen(int w, int h) const {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo_.get());
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glBlitFramebuffer(0, 0, w_, h_, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void RenderPipeline::render(const Scene& scene, const glm::mat4& view, const glm::mat4& proj,
                            const LightingState& lighting, Shader& shader) {
    target_.bind();
    glViewport(0, 0, target_.width(), target_.height());
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    shader.use();
    shader.setMat4("view", view);
    shader.setMat4("projection", proj);

    glm::vec3 camPos = glm::vec3(glm::inverse(view)[3]);
    applyLighting(lighting, camPos, shader);

    if (!scene.root) { target_.blitToScreen(target_.width(), target_.height()); return; }

    // 1) 不透明
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    drawNode(*scene.root, glm::mat4(1.0f), scene, shader, false);

    // 2) 混合（简化：按节点序；生产可先收集 DrawItem 再按 viewdepth 从远到近排序）
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    drawNode(*scene.root, glm::mat4(1.0f), scene, shader, true);

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);

    target_.blitToScreen(target_.width(), target_.height());
}

void RenderPipeline::drawNode(const Node& node, const glm::mat4& parent, const Scene& scene,
                              Shader& shader, bool blend) const {
    glm::mat4 world = parent * node.localTransform;
    for (unsigned int mi : node.meshIndices) {
        const Mesh& mesh = scene.meshes[mi];
        const Material& mat = scene.materials[mesh.materialIndex()];
        if ((mat.alphaMode == AlphaMode::Blend) != blend) continue;
        shader.setMat4("model", world);
        bindMaterial(mat, scene, shader);
        mesh.draw();
    }
    for (const auto& c : node.children)
        drawNode(*c, world, scene, shader, blend);
}

static void bindTexture(const Material& mat, const Scene& scene, Shader& shader,
                        TextureSlotType type, const char* mapName, const char* hasName,
                        const char* uvName, int unit) {
    const TextureSlot* slot = mat.findSlot(type);
    bool ok = slot && slot->textureIndex < scene.textures.size();
    shader.setBool(hasName, ok);
    if (ok) {
        scene.textures[slot->textureIndex].bind(unit);
        shader.setInt(mapName, unit);
        shader.setInt(uvName, (int)slot->uvIndex);
    }
}

void RenderPipeline::bindMaterial(const Material& mat, const Scene& scene, Shader& shader) const {
    shader.setVec4("baseColorFactor", mat.baseColor);
    shader.setFloat("metallicFactor", mat.metallic);
    shader.setFloat("roughnessFactor", mat.roughness);
    shader.setVec3("emissiveFactor", mat.emissive);

    if (mat.doubleSided) { glDisable(GL_CULL_FACE); }
    else                 { glEnable(GL_CULL_FACE); glCullFace(GL_BACK); }

    bindTexture(mat, scene, shader, TextureSlotType::BaseColor,         "baseColorMap",         "hasBaseColorMap",         "baseColorUV",         0);
    bindTexture(mat, scene, shader, TextureSlotType::MetallicRoughness, "metallicRoughnessMap", "hasMetallicRoughnessMap", "metallicRoughnessUV", 1);
    bindTexture(mat, scene, shader, TextureSlotType::Normal,            "normalMap",            "hasNormalMap",            "normalUV",            2);
    bindTexture(mat, scene, shader, TextureSlotType::AmbientOcclusion,  "aoMap",                "hasAOMap",                "aoUV",                3);
    bindTexture(mat, scene, shader, TextureSlotType::Emissive,          "emissiveMap",          "hasEmissiveMap",          "emissiveUV",          4);
}

void RenderPipeline::applyLighting(const LightingState& lighting, const glm::vec3& camPos,
                                   Shader& shader) const {
    shader.setVec3("spotLight.position", lighting.spot.position);
    shader.setVec3("spotLight.direction", lighting.spot.direction);
    shader.setFloat("spotLight.constant", lighting.spot.constant);
    shader.setFloat("spotLight.linear", lighting.spot.linear);
    shader.setFloat("spotLight.quadratic", lighting.spot.quadratic);
    shader.setFloat("spotLight.cutOff", glm::cos(glm::radians(lighting.spot.cutOffDeg)));
    shader.setFloat("spotLight.outerCutOff", glm::cos(glm::radians(lighting.spot.outerCutOffDeg)));
    shader.setBool("spotLightEnabled", lighting.spot.enabled);

    shader.setVec3("camPos", camPos);
    shader.setVec3("lightIntensity", lighting.lightIntensity);
    shader.setFloat("amblightIntensity", lighting.ambientIntensity);
    shader.setBool("red_only", lighting.redOnly);

    auto nearest = lighting.nearest(camPos, 4);
    for (int i = 0; i < 4; ++i) {
        std::string p = "pointLights[" + std::to_string(i) + "]";
        if (i < (int)nearest.size()) {
            const PointLight* l = nearest[i];
            shader.setVec3(p + ".position", l->position);
            shader.setFloat(p + ".constant", l->constant);
            shader.setFloat(p + ".linear", l->linear);
            shader.setFloat(p + ".quadratic", l->quadratic);
            shader.setVec3(p + ".ambient", l->ambient);
            shader.setVec3(p + ".diffuse", l->diffuse);
            shader.setVec3(p + ".specular", l->specular);
            shader.setFloat(p + ".intensity", l->intensity);
            shader.setBool(p + ".is_open", true);
        } else {
            shader.setBool(p + ".is_open", false);
        }
    }
}

} // namespace render
