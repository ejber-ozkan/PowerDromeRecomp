#pragma once
#include "render/gl_loader.hpp"
#include <string>

namespace pd {

class ShaderProgram {
public:
    ShaderProgram() = default;
    ~ShaderProgram();
    ShaderProgram(const ShaderProgram&) = delete;
    ShaderProgram& operator=(const ShaderProgram&) = delete;

    bool loadFromFiles(const std::string& vertPath, const std::string& fragPath);
    void destroy();
    void use() const;
    GLuint id() const { return program_; }

    void setInt(const char* name, int v) const;
    void setFloat(const char* name, float v) const;
    void setVec2(const char* name, float x, float y) const;
    void setVec3(const char* name, float x, float y, float z) const;
    void setVec4(const char* name, float x, float y, float z, float w) const;
    void setMat4(const char* name, const float* mat16) const;

private:
    GLuint program_ = 0;
};

} // namespace pd
