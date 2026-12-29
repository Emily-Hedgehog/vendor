#pragma once
// ============================================================================
//  render/gl.h —— GL 资源 RAII 句柄
//  所有 GL 对象都用 move-only 句柄管理，析构时自动调用 glDelete*，
//  解决原实现中 Shader / 纹理 / VAO 不释放的生命周期问题。
// ============================================================================
#include <glad/gl.h>

namespace render {

// 不可复制、可移动的 GL 句柄（RAII）
template <typename Deleter>
class Handle {
public:
    Handle() = default;
    explicit Handle(GLuint id) : id_(id) {}
    ~Handle() { reset(); }

    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;

    Handle(Handle&& o) noexcept : id_(o.release()) {}
    Handle& operator=(Handle&& o) noexcept {
        if (this != &o) reset(o.release());
        return *this;
    }

    GLuint get() const { return id_; }
    explicit operator bool() const { return id_ != 0; }

    GLuint release() { GLuint t = id_; id_ = 0; return t; }
    void reset(GLuint id = 0) {
        if (id_) Deleter{}(id_);
        id_ = id;
    }

private:
    GLuint id_ = 0;
};

struct DelTexture      { void operator()(GLuint id) const { glDeleteTextures(1, &id); } };
struct DelBuffer       { void operator()(GLuint id) const { glDeleteBuffers(1, &id); } };
struct DelVertexArray  { void operator()(GLuint id) const { glDeleteVertexArrays(1, &id); } };
struct DelProgram      { void operator()(GLuint id) const { glDeleteProgram(id); } };
struct DelFramebuffer  { void operator()(GLuint id) const { glDeleteFramebuffers(1, &id); } };
struct DelRenderbuffer { void operator()(GLuint id) const { glDeleteRenderbuffers(1, &id); } };

using Texture2DHandle    = Handle<DelTexture>;
using BufferHandle       = Handle<DelBuffer>;
using VertexArrayHandle  = Handle<DelVertexArray>;
using ProgramHandle      = Handle<DelProgram>;
using FramebufferHandle  = Handle<DelFramebuffer>;
using RenderbufferHandle = Handle<DelRenderbuffer>;

} // namespace render
