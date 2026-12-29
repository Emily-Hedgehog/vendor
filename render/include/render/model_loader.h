#pragma once
// ============================================================================
//  render/model_loader.h —— 模型加载
//  assimp 导入 glTF/glb → 节点树 / 网格 / 材质 / 纹理缓存。
// ============================================================================
#include <render/mesh.h>
#include <render/material.h>
#include <render/texture.h>

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#include <string>
#include <vector>

namespace render {

// 一个加载完成的场景：节点树 + 网格/材质数组 + 纹理缓存
struct Scene {
    std::unique_ptr<Node> root;
    std::vector<Mesh> meshes;
    std::vector<Material> materials;
    std::vector<Texture> textures;   // 纹理缓存（下标即 textureIndex）
    TextureCache textureCache;       // TextureKey -> textures 下标
};

// 模型加载器：把 .glb/.gltf 解析成 Scene
class ModelLoader {
public:
    static Scene load(const std::string& path);

private:
    static void processNode(aiNode* in, Node& out, const aiScene* sc, Scene& scene);
    static Mesh processMesh(const aiMesh* mesh, const aiScene* sc, Scene& scene);
    static void processMaterial(const aiMaterial* mat, const aiScene* sc, Scene& scene);
    static unsigned int loadTexture(const aiTexture* tex, const std::string& key,
                                    bool sRGB, Scene& scene);
};

} // namespace render
