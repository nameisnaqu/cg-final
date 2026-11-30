#version 330 core

// lit.vert
// 场景通用顶点着色器：输出世界坐标、世界法线与 UV。

layout (location = 0) in vec3 a_position;
layout (location = 1) in vec3 a_normal;
layout (location = 2) in vec2 a_uv;

uniform mat4 u_model;
uniform mat4 u_view;
uniform mat4 u_projection;
uniform vec2 u_uv_scale;

out vec3 v_world_pos;
out vec3 v_normal;
out vec2 v_uv;

void main() {
    vec4 world = u_model * vec4(a_position, 1.0);
    v_world_pos = world.xyz;
    v_normal = normalize(mat3(u_model) * a_normal);
    v_uv = a_uv * u_uv_scale;
    gl_Position = u_projection * u_view * world;
}
