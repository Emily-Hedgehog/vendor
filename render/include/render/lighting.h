#pragma once
// ============================================================================
//  render/lighting.h —— 光照数据与 CPU 侧裁剪
//  光源结构与"取最近 N 盏"的 CPU 侧裁剪；GPU 侧 BRDF 见 glsl/load_cube.fs。
// ============================================================================
#include <glm/glm.hpp>

#include <algorithm>
#include <cstddef>
#include <vector>

namespace render {

struct PointLight {
    glm::vec3 position{0.0f};
    float constant = 1.0f;
    float linear = 0.09f;
    float quadratic = 0.032f;
    glm::vec3 ambient{0.0f};
    glm::vec3 diffuse{1.0f};
    glm::vec3 specular{1.0f};
    float intensity = 1.0f;
    bool enabled = true;
};

struct SpotLight {
    glm::vec3 position{0.0f};
    glm::vec3 direction{0.0f, 0.0f, -1.0f};
    float constant = 1.0f;
    float linear = 0.09f;
    float quadratic = 0.032f;
    float cutOffDeg = 12.5f;
    float outerCutOffDeg = 17.5f;
    bool enabled = false;
};

// 一帧的光照状态：点光源列表 + 聚光灯 + 全局强度
struct LightingState {
    std::vector<PointLight> pointLights;
    SpotLight spot;
    glm::vec3 lightIntensity{1.0f};
    float ambientIntensity = 0.05f;
    bool redOnly = false;

    // 取距离相机最近的 n 个已启用点光源（CPU 侧裁剪，传给 shader）
    std::vector<const PointLight*> nearest(const glm::vec3& camPos, std::size_t n = 4) const {
        std::vector<const PointLight*> on;
        on.reserve(pointLights.size());
        for (const auto& l : pointLights)
            if (l.enabled) on.push_back(&l);
        std::sort(on.begin(), on.end(), [&](const PointLight* a, const PointLight* b) {
            glm::vec3 da = a->position - camPos;
            glm::vec3 db = b->position - camPos;
            return glm::dot(da, da) < glm::dot(db, db);
        });
        if (on.size() > n) on.resize(n);
        return on;
    }
};

} // namespace render
