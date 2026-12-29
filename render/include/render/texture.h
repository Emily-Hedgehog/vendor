#pragma once
// ============================================================================
//  render/texture.h —— 纹理管理
//  2D 纹理的创建 / 上传 / 采样参数，以及按 (来源, 色彩空间) 去重的纹理缓存。
// ============================================================================
#include <render/gl.h>

#include <functional>
#include <string>
#include <unordered_map>

namespace render {

// 纹理色彩空间：决定 GL 内部格式（sRGB8 或 RGBA8）
enum class ColorSpace { Linear, sRGB };

class Texture {
public:
    Texture() = default;
    explicit Texture(GLuint id) : handle_(id) {}

    // 创建一个 2D 纹理并上传数据（data 可为 nullptr 仅分配）
    static Texture create2D(int w, int h, GLenum internalFormat, GLenum format,
                            GLenum type, const void* data, bool mipmap) {
        GLuint id = 0;
        glGenTextures(1, &id);
        Texture t(id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, format, type, data);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                        mipmap ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        if (mipmap) glGenerateMipmap(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, 0);
        return t;
    }

    void bind(unsigned unit) const {
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, handle_.get());
    }

    GLuint id() const { return handle_.get(); }

private:
    Texture2DHandle handle_;
};

// 纹理缓存键：同一来源 + 同一色彩空间只解码/上传一次
struct TextureKey {
    std::string source;
    bool sRGB = false;

    bool operator==(const TextureKey& o) const {
        return source == o.source && sRGB == o.sRGB;
    }
};

struct TextureKeyHash {
    std::size_t operator()(const TextureKey& k) const {
        return std::hash<std::string>{}(k.source) ^ std::hash<bool>{}(k.sRGB);
    }
};

// 纹理缓存：key -> 纹理在 Scene.textures 中的下标（或 GL id）
class TextureCache {
public:
    bool contains(const TextureKey& key) const { return map_.count(key) != 0; }
    unsigned int get(const TextureKey& key) const { return map_.at(key); }
    void put(const TextureKey& key, unsigned int index) { map_[key] = index; }

private:
    std::unordered_map<TextureKey, unsigned int, TextureKeyHash> map_;
};

} // namespace render
