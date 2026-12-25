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