#pragma once
#include "shader.h"
#include <assimp/color4.h>
#include <assimp/material.h>
#include<assimp/GltfMaterial.h>
#include <assimp/mesh.h>
#include <assimp/texture.h>
#include <assimp/types.h>
#include <cstddef>
#include <glad/gl.h>
#include <glm/fwd.hpp>
#include <stdexcept>
#include<string>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include<iostream>
#include<vector>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include<memory>
#include<unordered_map>
#include<stb_image.h>
#include<algorithm>
#include<optional>
#include<zany.h>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/norm.hpp>
#include<glm/gtx/string_cast.hpp>

// Jolt includes

constexpr unsigned int SCR_WIDTH = 2000;
constexpr unsigned int SCR_HEIGHT = 1200;
constexpr unsigned int PHOTO_HEIGHT = SCR_HEIGHT * 7 / 8;
constexpr unsigned int PHOTO_WIDTH = SCR_WIDTH * 7 / 8;
constexpr GLuint SHADOW_WIDTH = 1024, SHADOW_HEIGHT = 1024;

inline bool inCloseRange(float tested, float low, float high, float eps = 1e-5)
{
    if (std::isnan(low) || std::isnan(tested) || std::isnan(high))return false;
    if (low > high)std::swap(low,high);
    auto tol = [&eps, &tested](float v){return eps * std::max({1.0f,v,tested});};
    return tested >= low + tol(low) && tested <= high + tol(high);
}

enum class ROOMTAG
{
    BEDROOM = 1,
    CORRIDOR = 2,
    OUTDOOR = 3,
    LIVINGROOM = 4,
    KITCHEN = 5,
    BATHROOM = 6,
    UNILITYROOM = 7,
    HALL = 8,
    BSMT_MAINHALL = -1,
    BSMT_CORRIDOR = -2,
    BSMT_STORAGE = -3,
    BSMT_WORKSHOP = -4,
    BSMT_ELEC = -5,
    OUTOFMAP = 0
};