#pragma once
// ============================================================================
//  render/material.h —— 材质与纹理槽（PBR）
// ============================================================================
#include <glm/glm.hpp>

#include <vector>

namespace render {

// 材质支持的纹理槽类型（与 glTF 的 PBR 通道对应）
enum class TextureSlotType {
    BaseColor,
    Normal,
    MetallicRoughness,
    AmbientOcclusion,
    Emissive,
};

// 一个纹理槽：类型 + 纹理缓存下标 + UV 通道
struct TextureSlot {
    TextureSlotType type = TextureSlotType::BaseColor;
    unsigned int textureIndex = 0;   // 指向 Scene.textures 的下标
    unsigned int uvIndex = 0;
};

enum class AlphaMode { Opaque, Mask, Blend };

struct Material {
    glm::vec4 baseColor{1.0f};
    float metallic = 1.0f;
    float roughness = 1.0f;
    glm::vec3 emissive{0.0f};

    AlphaMode alphaMode = AlphaMode::Opaque;
    float alphaCutoff = 0.5f;
    bool doubleSided = false;

    std::vector<TextureSlot> textures;

    // 查找指定类型的纹理槽
    const TextureSlot* findSlot(TextureSlotType type) const {
        for (const auto& s : textures)
            if (s.type == type) return &s;
        return nullptr;
    }
};

} // namespace render
