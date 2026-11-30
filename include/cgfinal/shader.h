// shader.h
// GLSL 着色器程序的加载、编译、链接与 uniform 设置。
//
// 作者: DSH Agent
// 日期: 2026-11-27

#pragma once

#include <GL/glew.h>

#include <string>

namespace cgfinal {

/// @brief 一个顶点 + 片元着色器程序。
///
/// 构造后需调用 LoadFromFiles 编译链接；析构时自动释放 GL 资源。
/// 禁止拷贝（GL 句柄不可复制），移动语义也暂不需要。
class ShaderProgram {
public:
    ShaderProgram() = default;
    ~ShaderProgram();

    ShaderProgram(const ShaderProgram&) = delete;
    ShaderProgram& operator=(const ShaderProgram&) = delete;

    /// @brief 从文件加载并编译链接。
    /// @param vertex_path   顶点着色器路径（相对工作目录）。
    /// @param fragment_path 片元着色器路径。
    /// @param error         失败时写入可读原因。
    /// @return 成功返回 true。
    bool LoadFromFiles(const std::string& vertex_path, const std::string& fragment_path,
                       std::string* error);

    /// @brief 绑定为当前使用的程序。
    void Use() const { glUseProgram(m_program); }

    /// @brief 设置 mat4 uniform（列主序，transpose 传 GL_FALSE）。
    void SetMat4(const char* name, const float* data) const;

    /// @brief 设置 vec3 uniform。
    void SetVec3(const char* name, float x, float y, float z) const;

    /// @brief 设置 vec2 uniform（注意：vec2 不能用 SetFloat，类型不匹配会静默失败）。
    void SetVec2(const char* name, float x, float y) const;

    /// @brief 设置 float uniform。
    void SetFloat(const char* name, float value) const;

    /// @brief 设置 int uniform（用于纹理开关等）。
    void SetInt(const char* name, int value) const;

    /// @brief 显式释放 GL 程序对象。
    ///
    /// 必须主的 glutMainLoop 返回后、进程退出前调用：ShaderProgram 是全局对象，
    /// 若等到静态析构再 glDeleteProgram，GL 上下文可能已销毁，行为未定义。
    void Release();

private:
    /// @brief 读取整个文本文件；失败返回空串并写入 error。
    static std::string ReadFile(const std::string& path, std::string* error);

    /// @brief 编译单个着色器；失败时把编译日志写入 error。
    static GLuint Compile(GLenum type, const std::string& source, std::string* error);

    GLuint m_program = 0;
};

}  // namespace cgfinal
