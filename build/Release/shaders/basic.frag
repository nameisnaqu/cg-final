#version 330 core

// basic.frag
// P1 阶段：不做真实光照，只用"法线与固定方向夹角"做明暗，
// 以便一眼看出立方体各面的朝向和深度关系是否正确。

in vec3 v_normal;
out vec4 frag_color;

void main() {
    // 注意：GLSL 330 不允许 const 变量用 normalize() 这种非常量表达式初始化
    // （编译会报 'non-constant initializer'），这里用普通变量。
    vec3 light_dir = normalize(vec3(0.4, 0.8, 0.6));
    float lambert = max(dot(normalize(v_normal), light_dir), 0.0);
    float shade = 0.35 + 0.65 * lambert;
    vec3 base_color = vec3(0.95, 0.55, 0.20);
    frag_color = vec4(base_color * shade, 1.0);
}
