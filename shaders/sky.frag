#version 330 core

// sky.frag
// 全屏渐变天空 + 程序化云层。参考图里有明显的积云，纯渐变天空会显得
// 像"没有背景的建模练习"；这里用 value noise 的 4 层 fbm 生成静态云，
// 不依赖任何贴图文件。

in vec3 v_color;
in vec2 v_ndc;
out vec4 frag_color;

float Hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float ValueNoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(Hash(i), Hash(i + vec2(1.0, 0.0)), u.x),
               mix(Hash(i + vec2(0.0, 1.0)), Hash(i + vec2(1.0, 1.0)), u.x), u.y);
}

float Fbm(vec2 p) {
    float sum = 0.0;
    float amp = 0.5;
    for (int i = 0; i < 4; ++i) {
        sum += amp * ValueNoise(p);
        p *= 2.07;
        amp *= 0.5;
    }
    return sum;
}

void main() {
    vec2 uv = v_ndc * vec2(1.6, 3.2) + vec2(3.0, 1.0);
    float cloud = smoothstep(0.52, 0.75, Fbm(uv * 1.15));
    // 地平线附近淡出，云只压在上半部分，避免盖住地面。
    cloud *= smoothstep(-0.05, 0.30, v_ndc.y);
    vec3 color = mix(v_color, vec3(1.0, 0.99, 0.96), cloud * 0.8);
    frag_color = vec4(color, 1.0);
}
