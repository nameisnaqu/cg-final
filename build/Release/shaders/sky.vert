#version 330 core

// sky.vert
// 全屏渐变天空：只输出 NDC 位置与按高度插值的颜色。

layout (location = 0) in vec2 a_position;  // NDC [-1, 1]

out vec3 v_color;
out vec2 v_ndc;

void main() {
    // 上蓝下白，模拟天空
    vec3 top = vec3(0.30, 0.52, 0.85);
    vec3 bottom = vec3(0.80, 0.88, 0.96);
    float t = clamp(a_position.y * 0.5 + 0.5, 0.0, 1.0);
    v_color = mix(bottom, top, t);
    v_ndc = a_position;
    gl_Position = vec4(a_position, 0.999999, 1.0);
}
