#pragma once
// ============================================================================
//  render/shader.h —— 着色器管理
//  RAII Shader（程序对象析构自动 glDeleteProgram）+ 编译/链接/uniform 封装，
//  以及按名字缓存的 ShaderLibrary。
// ============================================================================
#include <render/gl.h>

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <string>
#include <unordered_map>

namespace render {

class Shader {
public:
    Shader() = default;

    // 从源码编译（gsSrc 为空则无几何着色器）；失败返回 false 并输出日志
    bool compile(const std::string& vsSrc, const std::string& fsSrc,
                 const std::string& gsSrc = {});

    void use() const { glUseProgram(program_.get()); }
    GLuint id() const { return program_.get(); }
    explicit operator bool() const { return static_cast<bool>(program_); }

    // uniform 便捷封装（按名字查 location）
    void setInt(const std::string& n, int v) const;
    void setFloat(const std::string& n, float v) const;
    void setBool(const std::string& n, bool v) const;
    void setVec3(const std::string& n, const glm::vec3& v) const;
    void setVec4(const std::string& n, const glm::vec4& v) const;
    void setMat4(const std::string& n, const glm::mat4& m) const;

private:
    static bool compileStage(GLenum type, const std::string& src, GLuint& out);
    ProgramHandle program_;
};

// 按名字缓存的着色器集合
class ShaderLibrary {
public:
    // 从文件读取并编译，缓存到 name 下；返回引用
    Shader& load(const std::string& name,
                 const std::string& vsPath,
                 const std::string& fsPath,
                 const std::string& gsPath = {});
    Shader* get(const std::string& name);

private:
    std::unordered_map<std::string, Shader> shaders_;
};

} // namespace render
