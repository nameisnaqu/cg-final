#version 330 core

// basic.vert
// P1 阶段的最小顶点着色器：把顶点从模型空间一路变换到裁剪空间，
// 同时把法线转到世界空间供片元着色器做简单的明暗区分。

layout (location = 0) in vec3 a_position;
layout (location = 1) in vec3 a_normal;

uniform mat4 u_model;
uniform mat4 u_view;
uniform mat4 u_projection;

out vec3 v_normal;

void main() {
    // 只做旋转/等比缩放时，mat3(model) 足以变换法线；非等比缩放需要法线矩阵，
    // 这里刻意保持简单，P2 引入光照时会正式处理。
    v_normal = mat3(u_model) * a_normal;
    gl_Position = u_projection * u_view * u_model * vec4(a_position, 1.0);
}
