#version 330 core

// lit.frag
// 场景通用片元着色器：Blinn-Phong（环境 + 点光源漫反射/高光 + 方向光补光）
// + 可选阴影（用光照空间的深度比较）+ 可选纹理。

in vec3 v_world_pos;
in vec3 v_normal;
in vec2 v_uv;

uniform vec3 u_eye;
uniform vec3 u_light_pos;
uniform vec3 u_light_color;
uniform vec3 u_base_color;
uniform sampler2D u_texture;
uniform int u_use_texture;
uniform float u_ambient;

// 阴影：光照空间矩阵 + 深度图
uniform mat4 u_light_space;
uniform sampler2D u_shadow_map;
uniform int u_use_shadow;

out vec4 frag_color;

float shadow_factor(vec3 world_pos, vec3 normal, vec3 light_dir) {
    if (u_use_shadow == 0) {
        return 1.0;
    }
    vec4 light_pos = u_light_space * vec4(world_pos + normal * 0.02, 1.0);
    vec3 proj = light_pos.xyz / light_pos.w;
    proj = proj * 0.5 + 0.5;
    if (proj.z > 1.0 || proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0) {
        return 1.0;
    }
    float closest = texture(u_shadow_map, proj.xy).r;
    // 阴影因子 0.35：阴影区保留环境光与方向光补光，但点光源贡献压到 35%。
    // 0.55 时阴影与亮面亮度只差 45%，经 gamma 提亮后几乎看不出投影。
    return (proj.z - 0.002 > closest) ? 0.35 : 1.0;
}

void main() {
    vec3 N = normalize(v_normal);
    vec3 V = normalize(u_eye - v_world_pos);

    vec3 albedo = u_base_color;
    if (u_use_texture == 1) {
        albedo = texture(u_texture, v_uv).rgb * u_base_color;
    }

    vec3 L = normalize(u_light_pos - v_world_pos);
    float diffuse = max(dot(N, L), 0.0);
    vec3 H = normalize(L + V);
    float specular = pow(max(dot(N, H), 0.0), 64.0);

    vec3 L2 = normalize(vec3(-0.4, 0.7, -0.6));
    float diffuse2 = max(dot(N, L2), 0.0);

    float shadow = shadow_factor(v_world_pos, N, L);

    vec3 ambient = u_ambient * albedo;
    vec3 color = ambient
               + albedo * u_light_color * diffuse * shadow * 0.85
               + u_light_color * specular * 0.45 * shadow
               + albedo * vec3(0.20, 0.24, 0.32) * diffuse2;

    color = pow(color, vec3(1.0 / 1.8));
    frag_color = vec4(color, 1.0);
}
