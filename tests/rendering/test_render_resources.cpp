#include <gtest/gtest.h>

#include "qa_support.h"

#include "render/gl.h"
#include "render/lighting.h"
#include "render/material.h"
#include "render/mesh.h"
#include "render/model_loader.h"
#include "render/pipeline.h"
#include "render/shader.h"
#include "render/texture.h"

#include <glm/glm.hpp>

#include <array>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

// CPU-side render resources only. Handle tests below never let a non-zero id
// reach a deleter, so no GL entry point is invoked and no context is needed.
namespace {

bool nonEmptyFile(const char* relative)
{
    std::error_code error;
    const auto path = qa::source(relative);
    if (!std::filesystem::is_regular_file(path, error))
        return false;
    const auto size = std::filesystem::file_size(path, error);
    return !error && size > 0;
}

std::string readText(const char* relative)
{
    std::ifstream input(qa::source(relative), std::ios::binary);
    std::stringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

} // namespace

TEST(RenderResources, MaterialAndTextureSlotHaveDocumentedDefaults)
{
    const render::Material material;
    EXPECT_TRUE(material.baseColor == glm::vec4(1.0f));
    EXPECT_FLOAT_EQ(material.metallic, 1.0f);
    EXPECT_FLOAT_EQ(material.roughness, 1.0f);
    EXPECT_TRUE(material.emissive == glm::vec3(0.0f));
    EXPECT_EQ(material.alphaMode, render::AlphaMode::Opaque);
    EXPECT_FLOAT_EQ(material.alphaCutoff, 0.5f);
    EXPECT_FALSE(material.doubleSided);
    EXPECT_TRUE(material.textures.empty());
    EXPECT_EQ(material.findSlot(render::TextureSlotType::BaseColor), nullptr);

    const render::TextureSlot slot;
    EXPECT_EQ(slot.type, render::TextureSlotType::BaseColor);
    EXPECT_EQ(slot.textureIndex, 0u);
    EXPECT_EQ(slot.uvIndex, 0u);
}

TEST(RenderResources, FindSlotReturnsFirstMatchAndNullWhenMissing)
{
    render::Material material;
    material.textures.push_back({render::TextureSlotType::BaseColor, 4, 0});
    material.textures.push_back({render::TextureSlotType::Normal, 7, 1});
    material.textures.push_back({render::TextureSlotType::BaseColor, 9, 2});
    const render::Material& view = material;

    const render::TextureSlot* base = view.findSlot(render::TextureSlotType::BaseColor);
    ASSERT_NE(base, nullptr);
    EXPECT_EQ(base, &material.textures.front());
    EXPECT_EQ(base->type, render::TextureSlotType::BaseColor);
    EXPECT_EQ(base->textureIndex, 4u);
    EXPECT_EQ(base->uvIndex, 0u);

    const render::TextureSlot* normal = view.findSlot(render::TextureSlotType::Normal);
    ASSERT_NE(normal, nullptr);
    EXPECT_EQ(normal, &material.textures[1]);
    EXPECT_EQ(normal->textureIndex, 7u);
    EXPECT_EQ(normal->uvIndex, 1u);

    EXPECT_EQ(view.findSlot(render::TextureSlotType::Emissive), nullptr);
    EXPECT_EQ(view.findSlot(render::TextureSlotType::MetallicRoughness), nullptr);
    EXPECT_EQ(view.findSlot(render::TextureSlotType::AmbientOcclusion), nullptr);
}

TEST(RenderResources, FindSlotCoversAllFivePbrSlotTypes)
{
    const std::array<render::TextureSlotType, 5> types = {
        render::TextureSlotType::BaseColor,
        render::TextureSlotType::Normal,
        render::TextureSlotType::MetallicRoughness,
        render::TextureSlotType::AmbientOcclusion,
        render::TextureSlotType::Emissive,
    };
    render::Material material;
    for (std::size_t i = 0; i < types.size(); ++i)
        material.textures.push_back({types[i], static_cast<unsigned>(10 + i),
                                     static_cast<unsigned>(i)});
    for (std::size_t i = 0; i < types.size(); ++i) {
        const render::TextureSlot* slot = material.findSlot(types[i]);
        ASSERT_NE(slot, nullptr);
        EXPECT_EQ(slot->type, types[i]);
        EXPECT_EQ(slot->textureIndex, 10u + static_cast<unsigned>(i));
        EXPECT_EQ(slot->uvIndex, static_cast<unsigned>(i));
    }

    const render::Material empty;
    for (const auto type : types)
        EXPECT_EQ(empty.findSlot(type), nullptr);
}

TEST(RenderResources, EnumValuesMatchPbrContract)
{
    EXPECT_EQ(static_cast<int>(render::TextureSlotType::BaseColor), 0);
    EXPECT_EQ(static_cast<int>(render::TextureSlotType::Normal), 1);
    EXPECT_EQ(static_cast<int>(render::TextureSlotType::MetallicRoughness), 2);
    EXPECT_EQ(static_cast<int>(render::TextureSlotType::AmbientOcclusion), 3);
    EXPECT_EQ(static_cast<int>(render::TextureSlotType::Emissive), 4);
    EXPECT_EQ(static_cast<int>(render::AlphaMode::Opaque), 0);
    EXPECT_EQ(static_cast<int>(render::AlphaMode::Mask), 1);
    EXPECT_EQ(static_cast<int>(render::AlphaMode::Blend), 2);
    EXPECT_EQ(static_cast<int>(render::ColorSpace::Linear), 0);
    EXPECT_EQ(static_cast<int>(render::ColorSpace::sRGB), 1);
}

TEST(RenderResources, TextureKeyEqualityCoversSourceAndColorSpace)
{
    const render::TextureKey srgb{"textures/haunt.png", true};
    const render::TextureKey srgbCopy{"textures/haunt.png", true};
    const render::TextureKey linear{"textures/haunt.png", false};
    const render::TextureKey other{"textures/container2.png", true};
    const render::TextureKey empty;

    EXPECT_TRUE(srgb == srgbCopy);
    EXPECT_FALSE(srgb == linear);
    EXPECT_FALSE(srgb == other);
    EXPECT_FALSE(linear == other);
    EXPECT_EQ(linear.source, "textures/haunt.png");
    EXPECT_FALSE(linear.sRGB);
    EXPECT_TRUE(empty.source.empty());
    EXPECT_FALSE(empty.sRGB);
    const render::TextureKey emptySrgb{"", true};
    EXPECT_FALSE(empty == emptySrgb);
}

TEST(RenderResources, TextureKeyHashIsConsistentAndUsableInContainers)
{
    const render::TextureKeyHash hash;
    const render::TextureKey srgb{"textures/haunt.png", true};
    const render::TextureKey srgbCopy{"textures/haunt.png", true};
    const render::TextureKey linear{"textures/haunt.png", false};
    const render::TextureKey other{"textures/container2.png", true};

    EXPECT_EQ(hash(srgb), hash(srgbCopy));
    std::unordered_set<render::TextureKey, render::TextureKeyHash> keys;
    keys.insert(srgb);
    keys.insert(srgbCopy);
    keys.insert(linear);
    keys.insert(other);
    EXPECT_EQ(keys.size(), 3u);
    EXPECT_EQ(keys.count(srgb), 1u);
    EXPECT_EQ(keys.count(linear), 1u);
    EXPECT_EQ(keys.count(other), 1u);

    std::unordered_map<render::TextureKey, unsigned, render::TextureKeyHash> lookup;
    lookup[srgb] = 3;
    lookup[linear] = 4;
    EXPECT_EQ(lookup.size(), 2u);
    EXPECT_EQ(lookup.at(srgbCopy), 3u);
    EXPECT_EQ(lookup.at(linear), 4u);
    EXPECT_EQ(lookup.count(other), 0u);
}

TEST(RenderResources, TextureCachePutGetContainsAndOverwrite)
{
    render::TextureCache cache;
    const render::TextureKey key{"clue_photo_childhood", true};
    EXPECT_FALSE(cache.contains(key));

    cache.put(key, 7);
    EXPECT_TRUE(cache.contains(key));
    EXPECT_EQ(cache.get(key), 7u);

    cache.put(key, 9);
    EXPECT_TRUE(cache.contains(key));
    EXPECT_EQ(cache.get(key), 9u);

    const render::TextureKey zeroIndex{"clue_paper_drawing", false};
    cache.put(zeroIndex, 0);
    EXPECT_TRUE(cache.contains(zeroIndex));
    EXPECT_EQ(cache.get(zeroIndex), 0u);
    EXPECT_NE(cache.get(key), cache.get(zeroIndex));
}

TEST(RenderResources, TextureCacheKeepsColorSpacesDistinct)
{
    render::TextureCache cache;
    const render::TextureKey srgb{"textures/container2.png", true};
    const render::TextureKey linear{"textures/container2.png", false};
    cache.put(srgb, 1);
    cache.put(linear, 2);

    EXPECT_TRUE(cache.contains(srgb));
    EXPECT_TRUE(cache.contains(linear));
    EXPECT_EQ(cache.get(srgb), 1u);
    EXPECT_EQ(cache.get(linear), 2u);

    cache.put(srgb, 5);
    EXPECT_EQ(cache.get(srgb), 5u);
    EXPECT_EQ(cache.get(linear), 2u);
}

TEST(RenderResources, TextureCacheGetMissingThrowsOutOfRange)
{
    render::TextureCache cache;
    const render::TextureKey missing{"textures/missing.png", false};
    EXPECT_THROW(cache.get(missing), std::out_of_range);
    EXPECT_FALSE(cache.contains(missing));

    const render::TextureKey presentSrgb{"textures/present.png", true};
    const render::TextureKey presentLinear{"textures/present.png", false};
    cache.put(presentSrgb, 0);
    EXPECT_THROW(cache.get(presentLinear), std::out_of_range);
    EXPECT_EQ(cache.get(presentSrgb), 0u);
    const render::TextureCache& readonly = cache;
    EXPECT_THROW(readonly.get(missing), std::out_of_range);
}

TEST(RenderResources, HandleDefaultsAndReleaseDoNotCallGl)
{
    render::Texture2DHandle texture;
    EXPECT_EQ(texture.get(), 0u);
    EXPECT_FALSE(static_cast<bool>(texture));
    EXPECT_EQ(texture.release(), 0u);
    texture.reset();
    EXPECT_EQ(texture.get(), 0u);

    render::BufferHandle buffer(11);
    EXPECT_EQ(buffer.get(), 11u);
    EXPECT_TRUE(static_cast<bool>(buffer));
    EXPECT_EQ(buffer.release(), 11u);
    EXPECT_EQ(buffer.get(), 0u);
    EXPECT_FALSE(static_cast<bool>(buffer));

    // The non-zero ids above are released before scope exit, so the deleters
    // (which call glad) are never invoked in this context-free test.
    render::ProgramHandle program(3);
    EXPECT_EQ(program.release(), 3u);
    EXPECT_EQ(program.get(), 0u);
    program.reset();
    EXPECT_EQ(program.get(), 0u);
}

TEST(RenderResources, HandlesAreMoveOnlyAndMoveTransfersOwnership)
{
    static_assert(!std::is_copy_constructible<render::Texture2DHandle>::value,
                  "GL handles must not be copy constructible");
    static_assert(!std::is_copy_assignable<render::Texture2DHandle>::value,
                  "GL handles must not be copy assignable");
    static_assert(std::is_move_constructible<render::Texture2DHandle>::value,
                  "GL handles must be move constructible");
    static_assert(std::is_move_assignable<render::Texture2DHandle>::value,
                  "GL handles must be move assignable");

    render::Texture2DHandle source(5);
    render::Texture2DHandle moved(std::move(source));
    EXPECT_EQ(source.get(), 0u);
    EXPECT_EQ(moved.get(), 5u);

    render::Texture2DHandle target;
    target = std::move(moved);
    EXPECT_EQ(moved.get(), 0u);
    EXPECT_EQ(target.get(), 5u);
    EXPECT_EQ(target.release(), 5u);
    EXPECT_EQ(target.get(), 0u);
    EXPECT_EQ(moved.get(), 0u);
    EXPECT_EQ(source.get(), 0u);
}

TEST(RenderResources, ShaderTextureLibraryAndFramebufferDefaultsAreZero)
{
    render::Shader shader;
    EXPECT_EQ(shader.id(), 0u);
    EXPECT_FALSE(static_cast<bool>(shader));

    render::Texture texture;
    EXPECT_EQ(texture.id(), 0u);

    static_assert(std::is_default_constructible<render::ShaderLibrary>::value,
                  "ShaderLibrary must be default constructible without GL");
    render::ShaderLibrary library;
    (void)library;

    render::Framebuffer framebuffer;
    EXPECT_EQ(framebuffer.width(), 0);
    EXPECT_EQ(framebuffer.height(), 0);
    EXPECT_EQ(framebuffer.colorTexture(), 0u);
}

TEST(RenderResources, LightingStateNearestKeepsClosestEnabledLights)
{
    render::LightingState state;
    EXPECT_TRUE(state.lightIntensity == glm::vec3(1.0f));
    EXPECT_FLOAT_EQ(state.ambientIntensity, 0.05f);
    EXPECT_FALSE(state.redOnly);
    EXPECT_FALSE(state.spot.enabled);
    EXPECT_FLOAT_EQ(state.spot.cutOffDeg, 12.5f);
    EXPECT_FLOAT_EQ(state.spot.outerCutOffDeg, 17.5f);

    const render::PointLight defaults;
    EXPECT_TRUE(defaults.position == glm::vec3(0.0f));
    EXPECT_FLOAT_EQ(defaults.constant, 1.0f);
    EXPECT_FLOAT_EQ(defaults.linear, 0.09f);
    EXPECT_FLOAT_EQ(defaults.quadratic, 0.032f);
    EXPECT_TRUE(defaults.diffuse == glm::vec3(1.0f));
    EXPECT_TRUE(defaults.specular == glm::vec3(1.0f));
    EXPECT_FLOAT_EQ(defaults.intensity, 1.0f);
    EXPECT_TRUE(defaults.enabled);

    state.pointLights.reserve(6);
    state.pointLights.resize(6);
    for (std::size_t i = 0; i < state.pointLights.size(); ++i) {
        state.pointLights[i].position = {0.0f, 0.0f, static_cast<float>(i + 1)};
        state.pointLights[i].enabled = true;
    }
    state.pointLights[0].enabled = false;

    const auto nearest = state.nearest({0.0f, 0.0f, 0.0f}, 4);
    ASSERT_EQ(nearest.size(), 4u);
    EXPECT_EQ(nearest[0], &state.pointLights[1]);
    EXPECT_EQ(nearest[1], &state.pointLights[2]);
    EXPECT_EQ(nearest[2], &state.pointLights[3]);
    EXPECT_EQ(nearest[3], &state.pointLights[4]);
    for (const render::PointLight* light : nearest)
        EXPECT_TRUE(light->enabled);

    const auto elsewhere = state.nearest({0.0f, 0.0f, 10.0f}, 3);
    ASSERT_EQ(elsewhere.size(), 3u);
    EXPECT_EQ(elsewhere[0], &state.pointLights[5]);
    EXPECT_EQ(elsewhere[1], &state.pointLights[4]);
    EXPECT_EQ(elsewhere[2], &state.pointLights[3]);
    EXPECT_FALSE(state.pointLights[0].enabled);
}

TEST(RenderResources, LightingStateNearestHandlesEmptyZeroAndAllRequests)
{
    render::LightingState state;
    EXPECT_TRUE(state.nearest({0.0f, 0.0f, 0.0f}, 4).empty());

    state.pointLights.resize(2);
    state.pointLights[0].position = {0.0f, 0.0f, 5.0f};
    state.pointLights[1].position = {0.0f, 0.0f, 1.0f};
    EXPECT_TRUE(state.nearest({0.0f, 0.0f, 0.0f}, 0).empty());

    const auto both = state.nearest({0.0f, 0.0f, 0.0f}, 99);
    ASSERT_EQ(both.size(), 2u);
    EXPECT_EQ(both[0], &state.pointLights[1]);
    EXPECT_EQ(both[1], &state.pointLights[0]);

    state.pointLights[0].enabled = false;
    state.pointLights[1].enabled = false;
    EXPECT_TRUE(state.nearest({0.0f, 0.0f, 0.0f}, 4).empty());

    state.pointLights[1].enabled = true;
    const auto one = state.nearest({0.0f, 0.0f, 0.0f}, 4);
    ASSERT_EQ(one.size(), 1u);
    EXPECT_EQ(one[0], &state.pointLights[1]);
}

TEST(RenderResources, MeshNodeVertexAndSceneDefaultsAreEmpty)
{
    const render::Mesh mesh;
    EXPECT_EQ(mesh.materialIndex(), 0u);
    EXPECT_TRUE(mesh.vertices().empty());
    EXPECT_TRUE(mesh.indices().empty());

    const render::Vertex vertex;
    EXPECT_TRUE(vertex.position == glm::vec3(0.0f));
    EXPECT_TRUE(vertex.normal == glm::vec3(0.0f));
    EXPECT_TRUE(vertex.tangent == glm::vec3(0.0f));
    EXPECT_TRUE(vertex.bitangent == glm::vec3(0.0f));
    for (const glm::vec2& uv : vertex.uv)
        EXPECT_TRUE(uv == glm::vec2(0.0f));

    render::Node node;
    EXPECT_TRUE(node.name.empty());
    EXPECT_TRUE(node.localTransform == glm::mat4(1.0f));
    EXPECT_TRUE(node.modelMatrix == glm::mat4(1.0f));
    EXPECT_TRUE(node.meshIndices.empty());
    EXPECT_TRUE(node.children.empty());

    render::Scene scene;
    EXPECT_EQ(scene.root, nullptr);
    EXPECT_TRUE(scene.meshes.empty());
    EXPECT_TRUE(scene.materials.empty());
    EXPECT_TRUE(scene.textures.empty());
    EXPECT_FALSE(scene.textureCache.contains({"textures/haunt.png", true}));
}

TEST(RenderResources, ShaderSourceFilesExistAndCarryVersionHeaders)
{
    const std::array<const char*, 6> sources = {
        "opengltest/glsl/ghost.vs",
        "opengltest/glsl/ghost.fs",
        "opengltest/glsl/load_cube.vs",
        "opengltest/glsl/load_cube.fs",
        "opengltest/glsl/light.vs",
        "opengltest/glsl/light.fs",
    };
    for (const char* path : sources) {
        EXPECT_TRUE(nonEmptyFile(path)) << path;
        const std::string text = readText(path);
        EXPECT_FALSE(text.empty()) << path;
        EXPECT_NE(text.find("#version"), std::string::npos) << path;
    }
    // Presence and text checks are data checks only; no shader is compiled here.
}

TEST(RenderResources, ModelAndTextureAssetsExistAsData)
{
    const std::array<const char*, 4> assets = {
        "opengltest/free_abandoned_apartment.glb",
        "opengltest/resources/textures/haunt.png",
        "opengltest/resources/textures/container2.png",
        "opengltest/resources/textures/container2_specular.png",
    };
    for (const char* path : assets) {
        EXPECT_TRUE(nonEmptyFile(path)) << path;
    }
    EXPECT_GT(std::filesystem::file_size(
                  qa::source("opengltest/free_abandoned_apartment.glb")),
              1024u);
    // These files are never imported or uploaded by this headless suite.
}

TEST(RenderResources, BLOCKED_RealShaderCompilationRequiresGlContext)
{
    GTEST_SKIP() << "BLOCKED: render::Shader::compile and shader linking call glad entry "
                    "points and need a current GL context. This headless suite only checks "
                    "shader source files as data and does not claim compilation passes.";
}

TEST(RenderResources, BLOCKED_ModelUploadAndVaoBindingRequiresGlContext)
{
    GTEST_SKIP() << "BLOCKED: Assimp import plus GPU buffer/VAO upload for the apartment "
                    "model needs a real GL context and the engine loader. No upload or draw "
                    "path is exercised here.";
}

TEST(RenderResources, BLOCKED_FramebufferRenderPassRequiresGlContext)
{
    GTEST_SKIP() << "BLOCKED: constructing render::Framebuffer for real, rendering the "
                    "opaque/blend passes or blitting to screen requires a GL context. This "
                    "suite does not imply that offscreen rendering passes.";
}
