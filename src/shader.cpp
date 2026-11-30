// shader.cpp
// ShaderProgram 的实现：读文件、编译、链接、uniform 设置。
//
// 作者: DSH Agent
// 日期: 2026-11-27

#include "cgfinal/shader.h"

#include <fstream>
#include <sstream>
#include <vector>

namespace cgfinal {
namespace {

/// 取编译/链接日志，便于把 GLSL 错误原样打印出来。
std::string GetLog(GLuint object, bool is_program) {
    GLint length = 0;
    if (is_program) {
        glGetProgramiv(object, GL_INFO_LOG_LENGTH, &length);
    } else {
        glGetShaderiv(object, GL_INFO_LOG_LENGTH, &length);
    }
    if (length <= 1) {
        return {};
    }
    std::vector<char> buffer(static_cast<std::size_t>(length));
    if (is_program) {
        glGetProgramInfoLog(object, length, nullptr, buffer.data());
    } else {
        glGetShaderInfoLog(object, length, nullptr, buffer.data());
    }
    return std::string(buffer.data());
}

}  // namespace

ShaderProgram::~ShaderProgram() { Release(); }

void ShaderProgram::Release() {
    if (m_program != 0) {
        glDeleteProgram(m_program);
        m_program = 0;
    }
}

std::string ShaderProgram::ReadFile(const std::string& path, std::string* error) {
    std::ifstream stream(path, std::ios::in | std::ios::binary);
    if (!stream.is_open()) {
        if (error != nullptr) {
            *error = "无法打开着色器文件: " + path;
        }
        return {};
    }
    std::ostringstream content;
    content << stream.rdbuf();
    return content.str();
}

GLuint ShaderProgram::Compile(GLenum type, const std::string& source, std::string* error) {
    const GLuint shader = glCreateShader(type);
    const char* raw = source.c_str();
    glShaderSource(shader, 1, &raw, nullptr);
    glCompileShader(shader);

    GLint success = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (success != GL_TRUE) {
        if (error != nullptr) {
            *error = GetLog(shader, false);
        }
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

bool ShaderProgram::LoadFromFiles(const std::string& vertex_path,
                                  const std::string& fragment_path, std::string* error) {
    const std::string vertex_source = ReadFile(vertex_path, error);
    if (vertex_source.empty()) {
        return false;
    }
    const std::string fragment_source = ReadFile(fragment_path, error);
    if (fragment_source.empty()) {
        return false;
    }

    const GLuint vertex_shader = Compile(GL_VERTEX_SHADER, vertex_source, error);
    if (vertex_shader == 0) {
        return false;
    }
    const GLuint fragment_shader = Compile(GL_FRAGMENT_SHADER, fragment_source, error);
    if (fragment_shader == 0) {
        glDeleteShader(vertex_shader);
        return false;
    }

    const GLuint program = glCreateProgram();
    glAttachShader(program, vertex_shader);
    glAttachShader(program, fragment_shader);
    glLinkProgram(program);

    // 链接后着色器对象即可删除，程序对象已持有编译结果。
    glDeleteShader(vertex_shader);
    glDeleteShader(fragment_shader);

    GLint success = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (success != GL_TRUE) {
        if (error != nullptr) {
            *error = GetLog(program, true);
        }
        glDeleteProgram(program);
        return false;
    }

    if (m_program != 0) {
        glDeleteProgram(m_program);
    }
    m_program = program;
    return true;
}

void ShaderProgram::SetMat4(const char* name, const float* data) const {
    const GLint location = glGetUniformLocation(m_program, name);
    if (location >= 0) {
        glUniformMatrix4fv(location, 1, GL_FALSE, data);
    }
}

void ShaderProgram::SetVec3(const char* name, float x, float y, float z) const {
    const GLint location = glGetUniformLocation(m_program, name);
    if (location >= 0) {
        glUniform3f(location, x, y, z);
    }
}

void ShaderProgram::SetVec2(const char* name, float x, float y) const {
    const GLint location = glGetUniformLocation(m_program, name);
    if (location >= 0) {
        glUniform2f(location, x, y);
    }
}

void ShaderProgram::SetFloat(const char* name, float value) const {
    const GLint location = glGetUniformLocation(m_program, name);
    if (location >= 0) {
        glUniform1f(location, value);
    }
}

void ShaderProgram::SetInt(const char* name, int value) const {
    const GLint location = glGetUniformLocation(m_program, name);
    if (location >= 0) {
        glUniform1i(location, value);
    }
}

}  // namespace cgfinal
