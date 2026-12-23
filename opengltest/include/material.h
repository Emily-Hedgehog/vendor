#pragma once
#include<engine.h>
enum class TextureType 
{
    BaseColor,
    Normal,
    Metallic,
    Roughness,
    AmbientOcclusion,
    Emissive
};

struct Texture
{
    unsigned int id = 0;
    std::string key;
};

struct TextureSlot
{
    aiTextureType type;
    unsigned int textureIndex;
    unsigned int uvIndex;
};

struct TextureKey
{
    std::string source;
    bool isSRGB;

    TextureKey() = default;
    TextureKey(const std::string s, bool RGB):source(s),isSRGB(RGB){}

    bool operator==(const TextureKey& other) const
    {
        return source == other.source && isSRGB == other.isSRGB;
    }
};

struct TextureKeyHash  
{
    size_t operator()(const TextureKey& k)const
    {
        return std::hash<std::string>()(k.source) ^ std::hash<bool>()(k.isSRGB);
    }
};

struct TextureKeyEq 
{
    bool operator()(const TextureKey&lval, const TextureKey& rval)const
    {
        return lval== rval;
    }
};

enum AlphaMode{
    OPAQUE,
    BLEND,
    MASK
};

struct Material
{
    glm::vec4 baseColor{1.0f};
    float metallic = 1.0f;
    float roughness = 1.0f;

    glm::vec3 emissive{0.0f};

    // Alpha 属性
    AlphaMode alphaMode = AlphaMode::OPAQUE;
    float alphaCutoff = 0.5f;
    bool doubleSided = false;

    std::vector<TextureSlot> textures;

    Material() = default;

    std::optional<const TextureSlot> findTextureSlot(aiTextureType type)const
    {
        for(auto& t : textures)
        {
            if(t.type == type)return std::make_optional<const TextureSlot>(t);
        }
        return std::nullopt;
    }
};

