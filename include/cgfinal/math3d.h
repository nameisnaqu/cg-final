// math3d.h
// 最小 3D 数学库：Vec3、Mat4（透视 / lookAt / 平移 / 旋转 / 缩放）。
//
// 作者: DSH Agent
// 日期: 2026-11-27
//
// 为什么不用 GLM：本机 vcpkg 无法下载新依赖（代理关闭 + 证书吊销检查失败），
// 而本工程只需要少量矩阵构造；自己实现既能满足需求，也便于在答辩时逐行解释。
//
// 矩阵采用**列主序**存储（m[column * 4 + row]），与 OpenGL / GLSL 的约定一致，
// 因此可以直接把 m.data() 交给 glUniformMatrix4fv 且 transpose 参数为 GL_FALSE。

#pragma once

#include <array>
#include <cmath>

namespace cgfinal {

constexpr float kPi = 3.14159265358979323846F;
constexpr float kDegreesToRadians = kPi / 180.0F;

/// @brief 三维向量（同时表示点与方向）。
struct Vec3 {
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
};

constexpr Vec3 operator+(const Vec3& a, const Vec3& b) {
    return Vec3{a.x + b.x, a.y + b.y, a.z + b.z};
}

constexpr Vec3 operator-(const Vec3& a, const Vec3& b) {
    return Vec3{a.x - b.x, a.y - b.y, a.z - b.z};
}

constexpr Vec3 operator*(const Vec3& v, float scale) {
    return Vec3{v.x * scale, v.y * scale, v.z * scale};
}

constexpr float Dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

constexpr Vec3 Cross(const Vec3& a, const Vec3& b) {
    return Vec3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline float Length(const Vec3& v) { return std::sqrt(Dot(v, v)); }

/// @brief 归一化；零向量返回零向量（避免除零）。
inline Vec3 Normalize(const Vec3& v) {
    const float length = Length(v);
    return length > 1e-8F ? v * (1.0F / length) : Vec3{};
}

/// @brief 4×4 矩阵，列主序：m[column * 4 + row]。
struct Mat4 {
    std::array<float, 16> m{};

    static Mat4 Identity() {
        Mat4 result;
        result.m[0] = 1.0F;
        result.m[5] = 1.0F;
        result.m[10] = 1.0F;
        result.m[15] = 1.0F;
        return result;
    }

    /// @brief 透视投影矩阵（右手系，NDC 深度范围 [-1, 1]）。
    /// @param fov_degrees 垂直视场角（度）。
    /// @param aspect      宽高比 width / height。
    static Mat4 Perspective(float fov_degrees, float aspect, float near_plane,
                            float far_plane) {
        Mat4 result;
        const float f = 1.0F / std::tan(0.5F * fov_degrees * kDegreesToRadians);
        result.m[0] = f / aspect;
        result.m[5] = f;
        result.m[10] = (far_plane + near_plane) / (near_plane - far_plane);
        result.m[11] = -1.0F;
        result.m[14] = (2.0F * far_plane * near_plane) / (near_plane - far_plane);
        return result;
    }

    /// @brief 视图矩阵：把世界坐标变换到相机坐标。
    static Mat4 LookAt(const Vec3& eye, const Vec3& center, const Vec3& up) {
        const Vec3 forward = Normalize(center - eye);
        const Vec3 side = Normalize(Cross(forward, up));
        const Vec3 true_up = Cross(side, forward);

        Mat4 result = Identity();
        result.m[0] = side.x;
        result.m[4] = side.y;
        result.m[8] = side.z;

        result.m[1] = true_up.x;
        result.m[5] = true_up.y;
        result.m[9] = true_up.z;

        result.m[2] = -forward.x;
        result.m[6] = -forward.y;
        result.m[10] = -forward.z;

        result.m[12] = -Dot(side, eye);
        result.m[13] = -Dot(true_up, eye);
        result.m[14] = Dot(forward, eye);
        return result;
    }

    static Mat4 Translate(const Vec3& t) {
        Mat4 result = Identity();
        result.m[12] = t.x;
        result.m[13] = t.y;
        result.m[14] = t.z;
        return result;
    }

    static Mat4 Scale(const Vec3& s) {
        Mat4 result = Identity();
        result.m[0] = s.x;
        result.m[5] = s.y;
        result.m[10] = s.z;
        return result;
    }

    /// @brief 绕 Y 轴旋转（角度制）。
    static Mat4 RotateY(float degrees) {
        const float radians = degrees * kDegreesToRadians;
        const float c = std::cos(radians);
        const float s = std::sin(radians);
        Mat4 result = Identity();
        result.m[0] = c;
        result.m[2] = -s;
        result.m[8] = s;
        result.m[10] = c;
        return result;
    }
};

/// @brief 矩阵乘法，结果 = a * b（先应用 b 再应用 a）。
inline Mat4 operator*(const Mat4& a, const Mat4& b) {
    Mat4 result;
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 4; ++row) {
            float sum = 0.0F;
            for (int k = 0; k < 4; ++k) {
                sum += a.m[k * 4 + row] * b.m[column * 4 + k];
            }
            result.m[column * 4 + row] = sum;
        }
    }
    return result;
}

/// @brief 取矩阵首元素地址，供 glUniformMatrix4fv 使用。
inline const float* Data(const Mat4& matrix) { return matrix.m.data(); }

}  // namespace cgfinal
