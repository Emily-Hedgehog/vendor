#include <render/shader.h>

#include <fstream>
#include <sstream>
#include <iostream>

namespace render {

bool Shader::compileStage(GLenum type, const std::string& src, GLuint& out) {
    out = glCreateShader(type);
    const char* c = src.c_str();
    glShaderSource(out, 1, &c, nullptr);
    glCompileShader(out);

    GLint ok = GL_FALSE;
    glGetShaderiv(out, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(out, 1024, nullptr, log);
        std::cerr << "Shader compile error:\n" << log << std::endl;
        glDeleteShader(out);
        out = 0;
        return false;
    }
    return true;
}

bool Shader::compile(const std::string& vsSrc, const std::string& fsSrc,
                     const std::string& gsSrc) {
    GLuint vs = 0, fs = 0, gs = 0;
    if (!compileStage(GL_VERTEX_SHADER, vsSrc, vs)) return false;
    if (!compileStage(GL_FRAGMENT_SHADER, fsSrc, fs)) return false;
    if (!gsSrc.empty() && !compileStage(GL_GEOMETRY_SHADER, gsSrc, gs)) return false;

    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    if (gs) glAttachShader(prog, gs);
    glLinkProgram(prog);

    glDeleteShader(vs);
    glDeleteShader(fs);
    if (gs) glDeleteShader(gs);

    GLint ok = GL_FALSE;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(prog, 1024, nullptr, log);
        std::cerr << "Program link error:\n" << log << std::endl;
        glDeleteProgram(prog);
        return false;
    }
    program_.reset(prog);
    return true;
}

void Shader::setInt(const std::string& n, int v) const {
    glUniform1i(glGetUniformLocation(program_.get(), n.c_str()), v);
}
void Shader::setFloat(const std::string& n, float v) const {
    glUniform1f(glGetUniformLocation(program_.get(), n.c_str()), v);
}
void Shader::setBool(const std::string& n, bool v) const {
    setInt(n, v ? 1 : 0);
}
void Shader::setVec3(const std::string& n, const glm::vec3& v) const {
    glUniform3fv(glGetUniformLocation(program_.get(), n.c_str()), 1, &v[0]);
}
void Shader::setVec4(const std::string& n, const glm::vec4& v) const {
    glUniform4fv(glGetUniformLocation(program_.get(), n.c_str()), 1, &v[0]);
}
void Shader::setMat4(const std::string& n, const glm::mat4& m) const {
    glUniformMatrix4fv(glGetUniformLocation(program_.get(), n.c_str()), 1, GL_FALSE, glm::value_ptr(m));
}

static std::string readFile(const std::string& path) {
    std::ifstream f(path);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

Shader& ShaderLibrary::load(const std::string& name, const std::string& vsPath,
                            const std::string& fsPath, const std::string& gsPath) {
    Shader s;
    s.compile(readFile(vsPath), readFile(fsPath), gsPath.empty() ? "" : readFile(gsPath));
    auto it = shaders_.emplace(name, std::move(s));
    return it.first->second;
}

Shader* ShaderLibrary::get(const std::string& name) {
    auto it = shaders_.find(name);
    return it == shaders_.end() ? nullptr : &it->second;
}

} // namespace render
