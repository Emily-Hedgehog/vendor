#include <render/model_loader.h>

#include <assimp/GltfMaterial.h>   // AI_MATKEY_GLTF_* / METALLIC / ROUGHNESS 键

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <iostream>

namespace render {

static glm::mat4 toMat4(const aiMatrix4x4& m) {
    return glm::mat4(
        m.a1, m.b1, m.c1, m.d1,
        m.a2, m.b2, m.c2, m.d2,
        m.a3, m.b3, m.c3, m.d3,
        m.a4, m.b4, m.c4, m.d4);
}

Scene ModelLoader::load(const std::string& path) {
    Assimp::Importer importer;
    const aiScene* sc = importer.ReadFile(path,
        aiProcess_Triangulate | aiProcess_GenSmoothNormals |
        aiProcess_CalcTangentSpace | aiProcess_JoinIdenticalVertices);
    if (!sc || !sc->mRootNode) {
        std::cerr << "assimp load failed: " << importer.GetErrorString() << '\n';
        return {};
    }

    Scene scene;
    scene.meshes.reserve(sc->mNumMeshes);
    scene.materials.reserve(sc->mNumMaterials);
    for (unsigned i = 0; i < sc->mNumMaterials; ++i)
        processMaterial(sc->mMaterials[i], sc, scene);

    scene.root = std::make_unique<Node>();
    processNode(sc->mRootNode, *scene.root, sc, scene);
    return scene;
}

void ModelLoader::processNode(aiNode* in, Node& out, const aiScene* sc, Scene& scene) {
    out.name = in->mName.C_Str();
    out.localTransform = toMat4(in->mTransformation);
    out.modelMatrix = out.localTransform;
    for (unsigned i = 0; i < in->mNumMeshes; ++i) {
        out.meshIndices.push_back((unsigned)scene.meshes.size());
        scene.meshes.push_back(processMesh(sc->mMeshes[in->mMeshes[i]], sc, scene));
    }
    for (unsigned i = 0; i < in->mNumChildren; ++i) {
        auto child = std::make_unique<Node>();
        processNode(in->mChildren[i], *child, sc, scene);
        out.children.push_back(std::move(child));
    }
}

Mesh ModelLoader::processMesh(const aiMesh* mesh, const aiScene* /*sc*/, Scene& /*scene*/) {
    std::vector<Vertex> verts;
    verts.reserve(mesh->mNumVertices);
    unsigned uvChannels = mesh->GetNumUVChannels();
    for (unsigned i = 0; i < mesh->mNumVertices; ++i) {
        Vertex v;
        v.position = { mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z };
        v.normal   = { mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z };
        if (mesh->HasTangentsAndBitangents()) {
            v.tangent   = { mesh->mTangents[i].x, mesh->mTangents[i].y, mesh->mTangents[i].z };
            v.bitangent = { mesh->mBitangents[i].x, mesh->mBitangents[i].y, mesh->mBitangents[i].z };
        }
        for (unsigned c = 0; c < 4 && c < uvChannels; ++c)
            v.uv[c] = { mesh->mTextureCoords[c][i].x, mesh->mTextureCoords[c][i].y };
        verts.push_back(v);
    }

    std::vector<unsigned int> inds;
    inds.reserve(mesh->mNumFaces * 3);
    for (unsigned i = 0; i < mesh->mNumFaces; ++i)
        for (unsigned j = 0; j < mesh->mFaces[i].mNumIndices; ++j)
            inds.push_back(mesh->mFaces[i].mIndices[j]);

    return Mesh(std::move(verts), std::move(inds), mesh->mMaterialIndex);
}

// aiTextureType -> (槽类型, 是否 sRGB)
static const struct { aiTextureType ai; TextureSlotType slot; bool sRGB; } kTextureKinds[] = {
    { aiTextureType_BASE_COLOR,        TextureSlotType::BaseColor,         true  },
    { aiTextureType_NORMALS,           TextureSlotType::Normal,            false },
    { aiTextureType_METALNESS,         TextureSlotType::MetallicRoughness, false },
    { aiTextureType_DIFFUSE_ROUGHNESS, TextureSlotType::MetallicRoughness, false },
    { aiTextureType_AMBIENT_OCCLUSION, TextureSlotType::AmbientOcclusion,  false },
    { aiTextureType_EMISSIVE,          TextureSlotType::Emissive,          true  },
};

void ModelLoader::processMaterial(const aiMaterial* mat, const aiScene* sc, Scene& scene) {
    Material m;
    aiColor4D c;
    if (mat->Get(AI_MATKEY_BASE_COLOR, c) == AI_SUCCESS)
        m.baseColor = { c.r, c.g, c.b, c.a };
    mat->Get(AI_MATKEY_METALLIC_FACTOR, m.metallic);
    mat->Get(AI_MATKEY_ROUGHNESS_FACTOR, m.roughness);
    if (mat->Get(AI_MATKEY_COLOR_EMISSIVE, c) == AI_SUCCESS)
        m.emissive = { c.r, c.g, c.b };

    aiString s;
    if (mat->Get(AI_MATKEY_GLTF_ALPHAMODE, s) == AI_SUCCESS) {
        std::string mode = s.C_Str();
        if (mode == "MASK")       m.alphaMode = AlphaMode::Mask;
        else if (mode == "BLEND") m.alphaMode = AlphaMode::Blend;
    }
    int twosided = 0;
    if (mat->Get(AI_MATKEY_TWOSIDED, twosided) == AI_SUCCESS)
        m.doubleSided = (twosided != 0);

    for (const auto& kind : kTextureKinds) {
        for (unsigned j = 0; j < mat->GetTextureCount(kind.ai); ++j) {
            aiString name;
            unsigned uv = 0;
            if (mat->GetTexture(kind.ai, j, &name, nullptr, &uv) != AI_SUCCESS)
                continue;
            const aiTexture* tex = sc->GetEmbeddedTexture(name.C_Str());
            if (!tex) continue;
            unsigned int idx = loadTexture(tex, name.C_Str(), kind.sRGB, scene);
            m.textures.push_back({ kind.slot, idx, uv });
        }
    }

    scene.materials.push_back(std::move(m));
}

unsigned int ModelLoader::loadTexture(const aiTexture* tex, const std::string& key,
                                      bool sRGB, Scene& scene) {
    TextureKey k{ key, sRGB };
    if (scene.textureCache.contains(k)) return scene.textureCache.get(k);

    int w = 0, h = 0, ch = 0;
    unsigned char* data = nullptr;
    bool compressed = (tex->mHeight == 0);
    if (compressed) {
        data = stbi_load_from_memory(
            reinterpret_cast<const stbi_uc*>(tex->pcData), (int)tex->mWidth,
            &w, &h, &ch, 4);  // 强制 RGBA
    } else {
        w = (int)tex->mWidth;
        h = (int)tex->mHeight;
        data = new unsigned char[w * h * 4];
        for (int i = 0; i < w * h; ++i) {
            data[i * 4 + 0] = tex->pcData[i].r;
            data[i * 4 + 1] = tex->pcData[i].g;
            data[i * 4 + 2] = tex->pcData[i].b;
            data[i * 4 + 3] = tex->pcData[i].a;
        }
    }
    if (!data) return 0;

    GLenum internal = sRGB ? GL_SRGB8_ALPHA8 : GL_RGBA8;
    Texture t = Texture::create2D(w, h, internal, GL_RGBA, GL_UNSIGNED_BYTE, data, /*mipmap*/ true);

    if (compressed) stbi_image_free(data);
    else            delete[] data;

    unsigned int idx = (unsigned)scene.textures.size();
    scene.textures.push_back(std::move(t));
    scene.textureCache.put(k, idx);
    return idx;
}

} // namespace render
