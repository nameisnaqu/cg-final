#version 330 core

// depth.vert
// 阴影贴图专用：只写光照空间的位置，不需要法线与 UV。

layout (location = 0) in vec3 a_position;

uniform mat4 u_light_space;
uniform mat4 u_model;

void main() {
    gl_Position = u_light_space * u_model * vec4(a_position, 1.0);
}
