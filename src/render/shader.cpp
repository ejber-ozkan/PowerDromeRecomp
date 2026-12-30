#include "render/shader.hpp"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <vector>

namespace pd {

namespace {
bool readTextFile(const std::string& path, std::string& out) {
    std::ifstream f(path);
    if (!f) {
        std::fprintf(stderr, "[Shader] Cannot open file: %s\n", path.c_str());
        return false;
    }
    std::ostringstream oss;
    oss << f.rdbuf();
    out = oss.str();
    return true;
}

GLuint compileStage(GLenum type, const std::string& src, const std::string& label) {
    GLuint s = glCreateShader(type);
    const char* cstr = src.c_str();
    glShaderSource(s, 1, &cstr, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetShaderiv(s, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log(size_t(len > 1 ? len : 1), 0);
        glGetShaderInfoLog(s, len, nullptr, log.data());
        std::fprintf(stderr, "[Shader] Compile error in %s:\n%s\n", label.c_str(), log.data());
        glDeleteShader(s);
        return 0;
    }
    return s;
}
} // namespace

ShaderProgram::~ShaderProgram() {
    destroy();
}

void ShaderProgram::destroy() {
    if (program_ != 0) {
        glDeleteProgram(program_);
        program_ = 0;
    }
}

bool ShaderProgram::loadFromFiles(const std::string& vertPath, const std::string& fragPath) {
    std::string vsrc, fsrc;
    if (!readTextFile(vertPath, vsrc) || !readTextFile(fragPath, fsrc)) return false;

    GLuint vs = compileStage(GL_VERTEX_SHADER, vsrc, vertPath);
    if (!vs) return false;
    GLuint fs = compileStage(GL_FRAGMENT_SHADER, fsrc, fragPath);
    if (!fs) { glDeleteShader(vs); return false; }

    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetProgramiv(prog, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log(size_t(len > 1 ? len : 1), 0);
        glGetProgramInfoLog(prog, len, nullptr, log.data());
        std::fprintf(stderr, "[Shader] Link error (%s + %s):\n%s\n", vertPath.c_str(), fragPath.c_str(), log.data());
        glDeleteProgram(prog);
        return false;
    }

    destroy();
    program_ = prog;
    return true;
}

void ShaderProgram::use() const {
    glUseProgram(program_);
}

void ShaderProgram::setInt(const char* name, int v) const {
    GLint loc = glGetUniformLocation(program_, name);
    if (loc >= 0) glUniform1i(loc, v);
}

void ShaderProgram::setFloat(const char* name, float v) const {
    GLint loc = glGetUniformLocation(program_, name);
    if (loc >= 0) glUniform1f(loc, v);
}

void ShaderProgram::setVec2(const char* name, float x, float y) const {
    GLint loc = glGetUniformLocation(program_, name);
    if (loc >= 0) glUniform2f(loc, x, y);
}

void ShaderProgram::setVec3(const char* name, float x, float y, float z) const {
    GLint loc = glGetUniformLocation(program_, name);
    if (loc >= 0) glUniform3f(loc, x, y, z);
}

void ShaderProgram::setVec4(const char* name, float x, float y, float z, float w) const {
    GLint loc = glGetUniformLocation(program_, name);
    if (loc >= 0) glUniform4f(loc, x, y, z, w);
}

void ShaderProgram::setMat4(const char* name, const float* mat16) const {
    GLint loc = glGetUniformLocation(program_, name);
    if (loc >= 0) glUniformMatrix4fv(loc, 1, GL_FALSE, mat16);
}

} // namespace pd
