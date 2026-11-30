// main.cpp
// 计算机图形学大作业 · 可交互三维渲染系统
//
// 作者: DSH Agent
// 日期: 2026-11-27
//
// 功能：多物体场景（草地/乡村小屋/警车/木桌与椅子/树木/人物娃娃）、天空渐变、
// Blinn-Phong 光照、阴影映射（shadow map）、程序生成草地与棋盘格纹理、
// 轨道相机交互、自动截图。
//
// 交互：鼠标左键拖拽旋转、滚轮缩放、W 线框、L 光照、T 纹理、S 截图、ESC 退出。
// 自动截图：启动参数 --shot <path> 时，渲染 3 帧后保存 PPM 并退出（供自动化验证）。

#include <GL/glew.h>

#include <GL/freeglut.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "cgfinal/math3d.h"
#include "cgfinal/obj_loader.h"
#include "cgfinal/shader.h"

namespace {

constexpr int kShadowSize = 1024;

struct Options {
    std::string shot_path;
    int width = 1280;
    int height = 720;
    /// 截图专用开关：用于批量生成报告里的对比图，不影响正常交互。
    bool wireframe = false;
    bool no_texture = false;
    bool no_shadow = false;
    /// 相机覆盖参数（< 0 表示沿用默认值），用于生成不同视角的截图。
    float azimuth = -1.0F;
    float elevation = -1.0F;
    float distance = -1.0F;
    /// 截图时直接进入第三人称跟随视角（用于报告/答辩配图）。
    bool third_person = false;
    /// 截图时自动按住 W 前进约 2 秒，验证"走路 + 相机跟随"确实生效。
    bool demo_walk = false;
    /// 截图时自动按住 D 横移约 2 秒，验证左右方向与转身没有反向。
    bool demo_strafe = false;
    /// 截图调试用：覆盖玩家朝向 / 第三人称相机方位角（度）。
    float player_yaw = -1000.0F;
    float camera_yaw = -1000.0F;
};

/// @brief 一个材质的绘制区间（来自 OBJ 的 usemtl / MTL 的 Kd）。
struct MeshSubset {
    cgfinal::Vec3 base_color{1.0F, 1.0F, 1.0F};
    GLuint texture = 0;
    int first_vertex = 0;
    int vertex_count = 0;
};

struct Mesh {
    GLuint vao = 0;
    GLuint vbo = 0;
    int vertex_count = 0;
    cgfinal::Vec3 center{};
    float radius = 1.0F;
    /// 归一化空间里"把包围盒最低点抬到 y=0"所需的位移量。
    ///
    /// 归一化后模型中心在原点、半径为 1；若最低点为 min_y_norm，则抬升 -min_y_norm。
    /// 地面平面的 min_y_norm = 0（本身就在 y=0），不会被人为抬高。
    float bottom_offset = 0.0F;
    /// 按材质分段的绘制区间；为空表示整网格用实例 tint 绘制。
    std::vector<MeshSubset> subsets;
};

struct Instance {
    Mesh* mesh = nullptr;
    cgfinal::Vec3 position{};
    float rotation_y = 0.0F;
    float scale = 1.0F;
    cgfinal::Vec3 tint{1.0F, 1.0F, 1.0F};
    /// 0 表示纯色（只用 tint 着色）；否则采样该纹理。
    GLuint texture = 0;
    float uv_scale = 1.0F;
};

Options g_options;
cgfinal::ShaderProgram g_lit_shader;
cgfinal::ShaderProgram g_sky_shader;
cgfinal::ShaderProgram g_depth_shader;

std::vector<std::unique_ptr<Mesh>> g_meshes;
std::vector<Instance> g_instances;

GLuint g_texture = 0;
GLuint g_ground_texture = 0;
GLuint g_sky_vao = 0;
GLuint g_sky_vbo = 0;

// 阴影
GLuint g_shadow_fbo = 0;
GLuint g_shadow_tex = 0;
cgfinal::Mat4 g_light_space = cgfinal::Mat4::Identity();

int g_viewport_width = 1280;
int g_viewport_height = 720;

// 相机：参考图是贴近场景的低角度构图，18 单位时主体只占画面中间一小块，
// 前景留下大片草地。12.5 单位让桌椅/汽车/房子填满画面，树冠从两侧入画。
float g_azimuth = 36.0F;
float g_elevation = 10.0F;
float g_distance = 12.5F;
int g_last_mouse_x = 0;
int g_last_mouse_y = 0;
bool g_mouse_dragging = false;

/// 答辩用的三个视角预设（键 1/2/3）：全景、桌椅特写、房屋正面。
struct CameraPreset {
    float azimuth;
    float elevation;
    float distance;
};
constexpr CameraPreset kCameraPresets[3] = {
    {36.0F, 10.0F, 12.5F},
    {0.0F, 8.0F, 10.0F},
    {-32.0F, 13.0F, 10.0F},
};
/// 空格键切换自动环绕，答辩时不用鼠标也能展示全场景。
bool g_auto_orbit = false;
/// 帧率统计（标题栏 + 左下角 HUD），用于现场证明实时性。
double g_fps = 0.0;
#ifdef _WIN32
HWND g_window_handle = nullptr;
#endif

// ---------------------------------------------------------------- 双视角
//
// 课程/答辩要求"第三人称跟随 + 固定上帝视角"两种观察方式：
//   Orbit       —— 轨道相机，围绕场景中心旋转（原有模式，也是截图默认）；
//   ThirdPerson —— WASD 控制 Steve 行走，相机在角色背后跟随，鼠标拖拽环绕角色。
enum class ViewMode {
    Orbit,
    ThirdPerson,
};
ViewMode g_view_mode = ViewMode::Orbit;
/// 玩家（Steve）的世界位置与朝向；注视点 = 角色头部。
cgfinal::Vec3 g_player_pos{-3.0F, 0.0F, 3.2F};
float g_player_yaw = 20.0F;
/// steve.obj 的模型正面朝 +x（不是我们习惯的 +z），实测 rotation=0 时看到的是
/// 左脸/侧脸；所以渲染朝向 = 逻辑朝向 - 90°，否则人物会"侧着走"。
constexpr float kPlayerModelYawOffset = -90.0F;
/// 玩家实例在 g_instances 中的下标（场景装配时记录，-1 表示没有玩家模型）。
int g_player_index = -1;
/// 键盘按下状态：glutKeyboardFunc 置位、glutKeyboardUpFunc 清位，idle 里按 dt 移动。
bool g_keys[256] = {};
/// 第三人称相机：从角色指向相机的方位角（世界坐标，独立于角色朝向）、俯仰、距离。
/// 相机角度独立后，WASD 方向只由鼠标决定，不会因为角色转身而带着相机一起转，
/// 走路时就不会出现"人物侧着走"的反馈回路。
float g_third_camera_yaw = 0.0F;
float g_third_pitch = 16.0F;
float g_third_distance = 9.0F;
/// 相机平滑状态（全局而不是函数内 static：避免多调用点初始化顺序问题）。
cgfinal::Vec3 g_camera_pos{};
bool g_camera_ready = false;
/// 截图帧数：--demo-walk 时延长到 2 秒，让角色真的走出去一段距离。
int g_shot_frame = 3;

// 开关
bool g_wireframe = false;
bool g_lighting = true;
bool g_use_texture = true;
bool g_use_shadow = true;

int g_frame_count = 0;

Options ParseOptions(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--shot" && i + 1 < argc) {
            options.shot_path = argv[++i];
        } else if (arg == "--width" && i + 1 < argc) {
            options.width = std::atoi(argv[++i]);
        } else if (arg == "--height" && i + 1 < argc) {
            options.height = std::atoi(argv[++i]);
        } else if (arg == "--wireframe") {
            options.wireframe = true;
        } else if (arg == "--no-texture") {
            options.no_texture = true;
        } else if (arg == "--no-shadow") {
            options.no_shadow = true;
        } else if (arg == "--azimuth" && i + 1 < argc) {
            options.azimuth = static_cast<float>(std::atof(argv[++i]));
        } else if (arg == "--elevation" && i + 1 < argc) {
            options.elevation = static_cast<float>(std::atof(argv[++i]));
        } else if (arg == "--distance" && i + 1 < argc) {
            options.distance = static_cast<float>(std::atof(argv[++i]));
        } else if (arg == "--third-person") {
            options.third_person = true;
        } else if (arg == "--demo-walk") {
            options.demo_walk = true;
        } else if (arg == "--demo-strafe") {
            options.demo_strafe = true;
        } else if (arg == "--player-yaw" && i + 1 < argc) {
            options.player_yaw = static_cast<float>(std::atof(argv[++i]));
        } else if (arg == "--camera-yaw" && i + 1 < argc) {
            options.camera_yaw = static_cast<float>(std::atof(argv[++i]));
        }
    }
    return options;
}

/// @brief 程序生成的棋盘格纹理。
GLuint CreateCheckerTexture(int size, int tile, float r, float g, float b) {
    std::vector<unsigned char> pixels(static_cast<std::size_t>(size) * size * 3);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const bool dark = ((x / tile) + (y / tile)) % 2 == 0;
            const float value = dark ? 0.55F : 0.95F;
            const std::size_t index = (static_cast<std::size_t>(y) * size + x) * 3;
            pixels[index] = static_cast<unsigned char>(std::clamp(value * r, 0.0F, 1.0F) * 255.0F);
            pixels[index + 1] =
                static_cast<unsigned char>(std::clamp(value * g, 0.0F, 1.0F) * 255.0F);
            pixels[index + 2] =
                static_cast<unsigned char>(std::clamp(value * b, 0.0F, 1.0F) * 255.0F);
        }
    }
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, size, size, 0, GL_RGB, GL_UNSIGNED_BYTE,
                 pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    return texture;
}

/// @brief 程序生成的草地纹理：高频噪声 + 低频斑块。
///
/// 早期版本地面直接用棋盘格，整个画面像一块巨大的棋盘，比参考图的草地
/// 生硬得多。这里用确定性哈希生成两层噪声，近看有草叶颗粒感，远看经
/// mipmap 平均后过渡为均匀的绿色。
GLuint CreateGrassTexture(int size) {
    std::vector<unsigned char> pixels(static_cast<std::size_t>(size) * size * 3);
    const auto hash = [](unsigned int x, unsigned int y) {
        unsigned int h = x * 374761393U + y * 668265263U;
        h = (h ^ (h >> 13)) * 1274126177U;
        return static_cast<float>((h >> 8) & 0xFFU) / 255.0F;
    };
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float fine = hash(static_cast<unsigned int>(x), static_cast<unsigned int>(y));
            const float coarse = hash(static_cast<unsigned int>(x / 16),
                                      static_cast<unsigned int>(y / 16));
            // 0.62 起步的草地经 gamma 提亮后接近荧光绿；压到 0.46~0.76 并降低
            // 红色权重，得到参考图里偏冷的橄榄绿。
            const float value = 0.46F + 0.18F * fine + 0.12F * coarse;
            const std::size_t index = (static_cast<std::size_t>(y) * size + x) * 3;
            pixels[index] = static_cast<unsigned char>(std::clamp(value * 0.72F, 0.0F, 1.0F) * 255.0F);
            pixels[index + 1] = static_cast<unsigned char>(std::clamp(value * 0.84F, 0.0F, 1.0F) * 255.0F);
            pixels[index + 2] = static_cast<unsigned char>(std::clamp(value * 0.42F, 0.0F, 1.0F) * 255.0F);
        }
    }
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, size, size, 0, GL_RGB, GL_UNSIGNED_BYTE,
                 pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    return texture;
}

/// @brief 计算包围球与最低点。
void ComputeBounds(cgfinal::MeshData* mesh, cgfinal::Vec3* center, float* radius,
                   float* min_y) {
    cgfinal::Vec3 minimum{1e30F, 1e30F, 1e30F};
    cgfinal::Vec3 maximum{-1e30F, -1e30F, -1e30F};
    for (std::size_t i = 0; i + 7 < mesh->vertices.size(); i += 8) {
        minimum.x = std::fmin(minimum.x, mesh->vertices[i]);
        minimum.y = std::fmin(minimum.y, mesh->vertices[i + 1]);
        minimum.z = std::fmin(minimum.z, mesh->vertices[i + 2]);
        maximum.x = std::fmax(maximum.x, mesh->vertices[i]);
        maximum.y = std::fmax(maximum.y, mesh->vertices[i + 1]);
        maximum.z = std::fmax(maximum.z, mesh->vertices[i + 2]);
    }
    *center = (minimum + maximum) * 0.5F;
    *radius = std::fmax(cgfinal::Length((maximum - minimum) * 0.5F), 0.001F);
    *min_y = minimum.y;
}

/// @brief 若 UV 全为 0，用 xz 平面投影生成。
void EnsureUv(cgfinal::MeshData* mesh) {
    bool has_uv = false;
    for (std::size_t i = 6; i + 1 < mesh->vertices.size(); i += 8) {
        if (mesh->vertices[i] != 0.0F || mesh->vertices[i + 1] != 0.0F) {
            has_uv = true;
            break;
        }
    }
    if (has_uv) {
        return;
    }
    for (std::size_t i = 0; i + 7 < mesh->vertices.size(); i += 8) {
        mesh->vertices[i + 6] = mesh->vertices[i] * 0.5F;
        mesh->vertices[i + 7] = mesh->vertices[i + 2] * 0.5F;
    }
}

/// @brief 材质贴图缓存：同一张贴图被多个材质引用时只上传一次。
std::map<std::string, GLuint> g_material_textures;

/// @brief 读取 P6 PPM 并上传为 GL 纹理；失败返回 0。
///
/// 为什么是 PPM 而不是直接读 JPG/PNG：项目坚持零第三方依赖，而 JPG/PNG
/// 解码需要 libjpeg/libpng 或 stb_image。贴图在构建期用 Python 的 Pillow
/// 预转换为 PPM，运行时只需解析十几字节的文件头。
GLuint LoadPpmTexture(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input.is_open()) {
        std::cerr << "[跳过贴图] 无法打开 " << path << '\n';
        return 0;
    }
    std::string magic;
    int width = 0;
    int height = 0;
    int max_value = 0;
    input >> magic >> width >> height >> max_value;
    if (magic != "P6" || width <= 0 || height <= 0 || max_value != 255) {
        std::cerr << "[跳过贴图] 不是 P6/255: " << path << '\n';
        return 0;
    }
    input.get();  // 文件头与像素之间只有一个空白字符
    std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 3);
    input.read(reinterpret_cast<char*>(pixels.data()),
               static_cast<std::streamsize>(pixels.size()));
    if (input.gcount() != static_cast<std::streamsize>(pixels.size())) {
        std::cerr << "[跳过贴图] 像素数据不完整: " << path << '\n';
        return 0;
    }

    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE,
                 pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    return texture;
}

/// @brief MTL 的 map_Kd（如 "Car-Top.jpg"）→ 载入同名 PPM，带缓存。
GLuint LoadMaterialTexture(const std::string& name) {
    if (name.empty()) {
        return 0;
    }
    const auto found = g_material_textures.find(name);
    if (found != g_material_textures.end()) {
        return found->second;
    }
    std::string stem = name;
    const std::size_t dot = stem.find_last_of('.');
    if (dot != std::string::npos) {
        stem = stem.substr(0, dot);
    }
    const GLuint texture = LoadPpmTexture("assets/" + stem + ".ppm");
    g_material_textures[name] = texture;
    return texture;
}

/// @brief 加载一个 OBJ 并上传为 Mesh；失败返回 nullptr。
///
/// @param z_up 模型是否为 Z 轴向上（部分老 OBJ 的约定）。为 true 时把
///        (x, y, z) 旋转为 (x, z, -y)，法线同步旋转，使其与场景的 Y-up 一致。
/// @param flip_v 是否上下翻转 UV。个别 Blender 导出的皮肤 UV 与 OpenGL
///        纹理原点相反，不翻转会把裤子采到头上。
Mesh* LoadMesh(const std::string& path, bool z_up = false, bool flip_v = false) {
    std::string error;
    cgfinal::MeshData data;
    if (!cgfinal::LoadObj(path, &data, &error)) {
        std::cerr << "[跳过] " << path << ": " << error << '\n';
        return nullptr;
    }
    if (z_up) {
        // 绕 X 轴 -90°：z 轴向上的模型转成 y 轴向上。位置与法线都要转，
        // 否则桌面会竖着立起来、人物会躺倒（本版曾出现）。
        for (std::size_t i = 0; i + 7 < data.vertices.size(); i += 8) {
            const float y = data.vertices[i + 1];
            const float z = data.vertices[i + 2];
            data.vertices[i + 1] = z;
            data.vertices[i + 2] = -y;
            const float ny = data.vertices[i + 4];
            const float nz = data.vertices[i + 5];
            data.vertices[i + 4] = nz;
            data.vertices[i + 5] = -ny;
        }
    }
    EnsureUv(&data);
    if (flip_v) {
        for (std::size_t i = 0; i + 7 < data.vertices.size(); i += 8) {
            data.vertices[i + 7] = 1.0F - data.vertices[i + 7];
        }
    }

    // 用 unique_ptr 保存：vector 扩容会迁移元素，若直接存 Mesh 对象，
    // 之前返回的 Mesh* 会全部变成悬空指针（首版就因此只剩一个物体能画）。
    g_meshes.push_back(std::make_unique<Mesh>());
    Mesh& mesh = *g_meshes.back();
    mesh.vertex_count = static_cast<int>(data.vertex_count);
    float min_y = 0.0F;
    ComputeBounds(&data, &mesh.center, &mesh.radius, &min_y);
    // 归一化后最低点的 y = (min_y - center.y) / radius，抬到 0 需要取其相反数。
    mesh.bottom_offset = -(min_y - mesh.center.y) / mesh.radius;

    for (const cgfinal::SubMesh& source : data.submeshes) {
        MeshSubset subset;
        subset.base_color = {source.diffuse[0], source.diffuse[1], source.diffuse[2]};
        subset.texture = LoadMaterialTexture(source.texture);
        subset.first_vertex = source.first_vertex;
        subset.vertex_count = source.vertex_count;
        mesh.subsets.push_back(subset);
    }

    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(data.vertices.size() * sizeof(float)),
                 data.vertices.data(), GL_STATIC_DRAW);
    constexpr GLsizei kStride = 8 * sizeof(float);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, kStride, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, kStride,
                          reinterpret_cast<const void*>(3 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, kStride,
                          reinterpret_cast<const void*>(6 * sizeof(float)));
    glBindVertexArray(0);

    std::cout << "加载 " << path << "：" << mesh.vertex_count << " 顶点，半径 "
              << mesh.radius << std::endl;
    return &mesh;
}

/// @brief 模型变换：先平移回原点、归一化，再把底部对齐到 y=0，最后做实例变换。
///
/// 关键点：归一化后模型中心在原点、半径为 1，底部在 y = -1。若不补偿，
/// 实例 position.y 取 0 时模型会有一半埋进地面（首版截图里的"穿模"）。
/// 因此在归一化之后插入 T(0, 1, 0)，让模型底部恰好落在 position.y 上。
cgfinal::Mat4 InstanceMatrix(const Instance& instance) {
    const float normalize_scale = 1.0F / instance.mesh->radius;
    return cgfinal::Mat4::Translate(instance.position) *
           cgfinal::Mat4::RotateY(instance.rotation_y) *
           cgfinal::Mat4::Scale({instance.scale, instance.scale, instance.scale}) *
           cgfinal::Mat4::Translate({0.0F, instance.mesh->bottom_offset, 0.0F}) *
           cgfinal::Mat4::Scale({normalize_scale, normalize_scale, normalize_scale}) *
           cgfinal::Mat4::Translate({-instance.mesh->center.x, -instance.mesh->center.y,
                                     -instance.mesh->center.z});
}

void CreateShadowMap() {
    glGenFramebuffers(1, &g_shadow_fbo);
    glGenTextures(1, &g_shadow_tex);
    glBindTexture(GL_TEXTURE_2D, g_shadow_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, kShadowSize, kShadowSize, 0,
                 GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const float border[4] = {1.0F, 1.0F, 1.0F, 1.0F};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);

    glBindFramebuffer(GL_FRAMEBUFFER, g_shadow_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D,
                           g_shadow_tex, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "阴影帧缓冲不完整\n";
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void CreateSky() {
    // 两个三角形覆盖 NDC
    const float vertices[12] = {
        -1.0F, -1.0F, 1.0F, -1.0F, 1.0F, 1.0F,
        -1.0F, -1.0F, 1.0F, 1.0F, -1.0F, 1.0F,
    };
    glGenVertexArrays(1, &g_sky_vao);
    glGenBuffers(1, &g_sky_vbo);
    glBindVertexArray(g_sky_vao);
    glBindBuffer(GL_ARRAY_BUFFER, g_sky_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glBindVertexArray(0);
}

cgfinal::Vec3 OrbitCameraPosition() {
    const float azimuth = g_azimuth * cgfinal::kDegreesToRadians;
    const float elevation = g_elevation * cgfinal::kDegreesToRadians;
    return cgfinal::Vec3{
        g_distance * std::cos(elevation) * std::cos(azimuth),
        g_distance * std::sin(elevation) + 2.2F,
        g_distance * std::cos(elevation) * std::sin(azimuth)};
}

/// @brief 第三人称相机位置：沿 g_third_camera_yaw 方向、距离 dist、抬高 pitch。
///
/// 相机角度独立于角色朝向：鼠标拖拽只转相机，角色只朝移动方向转身，
/// 两者解耦后 W/A/S/D 的方向不会因为角色转身而漂移。
cgfinal::Vec3 ThirdPersonCameraPosition() {
    const float angle = g_third_camera_yaw * cgfinal::kDegreesToRadians;
    const float pitch = g_third_pitch * cgfinal::kDegreesToRadians;
    return cgfinal::Vec3{
        g_player_pos.x + std::sin(angle) * g_third_distance * std::cos(pitch),
        g_player_pos.y + 2.4F + std::sin(pitch) * g_third_distance,
        g_player_pos.z + std::cos(angle) * g_third_distance * std::cos(pitch)};
}

/// @brief 当前相机位置：返回平滑后的位置，避免切换视角/跟随移动时跳变。
cgfinal::Vec3 CameraPosition() {
    if (!g_camera_ready) {
        g_camera_pos = g_view_mode == ViewMode::ThirdPerson ? ThirdPersonCameraPosition()
                                                            : OrbitCameraPosition();
        g_camera_ready = true;
    }
    return g_camera_pos;
}

/// @brief 每帧把相机位置向目标位置做指数插值（与帧率无关）。
void UpdateCamera(float dt) {
    const cgfinal::Vec3 target = g_view_mode == ViewMode::ThirdPerson
                                     ? ThirdPersonCameraPosition()
                                     : OrbitCameraPosition();
    if (!g_camera_ready) {
        g_camera_pos = target;
        g_camera_ready = true;
        return;
    }
    const float follow = 1.0F - std::exp(-10.0F * dt);
    g_camera_pos.x += (target.x - g_camera_pos.x) * follow;
    g_camera_pos.y += (target.y - g_camera_pos.y) * follow;
    g_camera_pos.z += (target.z - g_camera_pos.z) * follow;
}

/// @brief 相机注视点：第三人称看角色头部，上帝视角看场景中心。
cgfinal::Vec3 CameraTarget() {
    if (g_view_mode == ViewMode::ThirdPerson) {
        return {g_player_pos.x, g_player_pos.y + 2.4F, g_player_pos.z};
    }
    return {0.0F, 1.5F, 0.0F};
}

void RenderShadowPass() {
    glBindFramebuffer(GL_FRAMEBUFFER, g_shadow_fbo);
    glViewport(0, 0, kShadowSize, kShadowSize);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glCullFace(GL_FRONT);  // 减少 peter-panning

    g_depth_shader.Use();
    g_depth_shader.SetMat4("u_light_space", cgfinal::Data(g_light_space));
    for (const Instance& instance : g_instances) {
        const cgfinal::Mat4 model = InstanceMatrix(instance);
        g_depth_shader.SetMat4("u_model", cgfinal::Data(model));
        glBindVertexArray(instance.mesh->vao);
        glDrawArrays(GL_TRIANGLES, 0, instance.mesh->vertex_count);
    }
    glBindVertexArray(0);
    glCullFace(GL_BACK);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

/// @brief 更新窗口标题（中文 + 当前帧率 + 物体数）。
void UpdateWindowTitle() {
#ifdef _WIN32
    if (g_window_handle != nullptr) {
        wchar_t buffer[160];
        std::swprintf(buffer, 160, L"计算机图形学大作业 - %.0f FPS | %d 个物体", g_fps,
                      static_cast<int>(g_instances.size()));
        SetWindowTextW(g_window_handle, buffer);
    }
#endif
}

/// @brief 左下角 HUD：FPS、物体数与四个开关的当前状态。
///
/// 截图模式（--shot）不画 HUD，保证交付截图干净；交互/答辩时才显示，
/// 让老师一眼看到实时帧率与功能开关。
void DrawHud() {
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, static_cast<double>(g_viewport_width), 0.0,
            static_cast<double>(g_viewport_height), -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    char line1[160];
    char line2[192];
    if (g_view_mode == ViewMode::ThirdPerson) {
        std::snprintf(line1, sizeof(line1), "view THIRD-PERSON | FPS %.0f | objects %d",
                      g_fps, static_cast<int>(g_instances.size()));
        std::snprintf(line2, sizeof(line2),
                      "WASD move | drag orbit | wheel zoom | L/T/P toggles | V to orbit | ESC quit");
    } else {
        std::snprintf(line1, sizeof(line1), "view ORBIT | FPS %.0f | objects %d",
                      g_fps, static_cast<int>(g_instances.size()));
        std::snprintf(line2, sizeof(line2),
                      "drag rotate | wheel zoom | 1/2/3 views | V third-person | W/L/T/P toggles");
    }
    glColor3f(0.08F, 0.10F, 0.12F);
    const auto draw_line = [](int x, int y, const char* text) {
        glRasterPos2i(x, y);
        for (const char* cursor = text; *cursor != '\0'; ++cursor) {
            glutBitmapCharacter(GLUT_BITMAP_9_BY_15, *cursor);
        }
    };
    draw_line(12, 32, line1);
    draw_line(12, 12, line2);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
}

/// @brief 第三人称行走：WASD 相对相机方向移动，角色转向移动方向，相机跟随。
///
/// dt 来自 glutGet(GLUT_ELAPSED_TIME)，移动量与帧率无关；角色朝向用最短角
/// 插值（处理 ±180° 环绕），避免转身时"绕远路"。玩家位置限制在 ±60，
/// 不会走出 200×200 的地面。
void UpdatePlayer(float dt) {
    if (g_view_mode != ViewMode::ThirdPerson || g_player_index < 0) {
        return;
    }
    const auto pressed = [](int key) { return g_keys[static_cast<unsigned char>(key)]; };

    float forward = 0.0F;
    float strafe = 0.0F;
    if (pressed('w') || pressed('W')) {
        forward += 1.0F;
    }
    if (pressed('s') || pressed('S')) {
        forward -= 1.0F;
    }
    if (pressed('d') || pressed('D')) {
        strafe += 1.0F;
    }
    if (pressed('a') || pressed('A')) {
        strafe -= 1.0F;
    }

    const float camera_yaw = g_third_camera_yaw * cgfinal::kDegreesToRadians;
    // 相机在角色 + (sin cy, cos cy) 方向，看向角色，所以"前"是 -(sin cy, cos cy)；
    // 屏幕右 = 前 × up = (cos cy, -sin cy)。W 朝屏幕里走，D 朝屏幕右走。
    const cgfinal::Vec3 front{-std::sin(camera_yaw), 0.0F, -std::cos(camera_yaw)};
    const cgfinal::Vec3 right{std::cos(camera_yaw), 0.0F, -std::sin(camera_yaw)};
    cgfinal::Vec3 move = front * forward + right * strafe;

    if (cgfinal::Length(move) > 0.001F) {
        move = cgfinal::Normalize(move);
        constexpr float kSpeed = 5.0F;  // 单位/秒
        g_player_pos.x += move.x * kSpeed * dt;
        g_player_pos.z += move.z * kSpeed * dt;
        g_player_pos.x = std::clamp(g_player_pos.x, -60.0F, 60.0F);
        g_player_pos.z = std::clamp(g_player_pos.z, -60.0F, 60.0F);

        float target_yaw = std::atan2(move.x, move.z) / cgfinal::kDegreesToRadians;
        float delta = target_yaw - g_player_yaw;
        while (delta > 180.0F) {
            delta -= 360.0F;
        }
        while (delta < -180.0F) {
            delta += 360.0F;
        }
        g_player_yaw += delta * std::min(1.0F, dt * 10.0F);
    }

    Instance& player = g_instances[static_cast<std::size_t>(g_player_index)];
    player.position = g_player_pos;
    player.rotation_y = g_player_yaw + kPlayerModelYawOffset;
}

void OnDisplay() {
    const cgfinal::Vec3 eye = CameraPosition();
    const float aspect = static_cast<float>(g_viewport_width) /
                         static_cast<float>(g_viewport_height);
    const cgfinal::Mat4 projection =
        cgfinal::Mat4::Perspective(45.0F, aspect, 0.1F, 200.0F);
    const cgfinal::Mat4 view = cgfinal::Mat4::LookAt(eye, CameraTarget(),
                                                     {0.0F, 1.0F, 0.0F});

    const cgfinal::Vec3 light_pos{7.0F, 11.0F, -5.0F};
    const cgfinal::Mat4 light_projection =
        cgfinal::Mat4::Perspective(70.0F, 1.0F, 0.5F, 60.0F);
    const cgfinal::Mat4 light_view =
        cgfinal::Mat4::LookAt(light_pos, {0.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F});
    g_light_space = light_projection * light_view;

    if (g_use_shadow && g_lighting) {
        RenderShadowPass();
    }

    glViewport(0, 0, g_viewport_width, g_viewport_height);
    glClearColor(0.85F, 0.90F, 0.95F, 1.0F);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // 天空（关闭深度写，最先画）
    glDepthMask(GL_FALSE);
    glDisable(GL_DEPTH_TEST);
    g_sky_shader.Use();
    glBindVertexArray(g_sky_vao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);

    if (g_wireframe) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    } else {
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }

    g_lit_shader.Use();
    g_lit_shader.SetMat4("u_view", cgfinal::Data(view));
    g_lit_shader.SetMat4("u_projection", cgfinal::Data(projection));
    g_lit_shader.SetVec3("u_eye", eye.x, eye.y, eye.z);
    g_lit_shader.SetVec3("u_light_pos", light_pos.x, light_pos.y, light_pos.z);
    g_lit_shader.SetVec3("u_light_color", 1.0F, 0.96F, 0.88F);
    g_lit_shader.SetFloat("u_ambient", g_lighting ? 0.30F : 0.85F);
    g_lit_shader.SetMat4("u_light_space", cgfinal::Data(g_light_space));
    g_lit_shader.SetInt("u_use_shadow", (g_use_shadow && g_lighting) ? 1 : 0);
    g_lit_shader.SetInt("u_texture", 0);

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, g_shadow_tex);
    g_lit_shader.SetInt("u_shadow_map", 1);

    for (const Instance& instance : g_instances) {
        const cgfinal::Mat4 model = InstanceMatrix(instance);
        g_lit_shader.SetMat4("u_model", cgfinal::Data(model));
        g_lit_shader.SetVec2("u_uv_scale", instance.uv_scale, instance.uv_scale);
        glBindVertexArray(instance.mesh->vao);

        // 有 MTL 材质区间、且实例没指定纹理时，按区间逐段设置 Kd 颜色：
        // 房子靠它区分红瓦/粉墙/深色窗，树区分棕色树干与绿色枝叶，
        // 警车区分车身/黑色轮胎/红色警灯。
        if (instance.texture == 0 && !instance.mesh->subsets.empty()) {
            for (const MeshSubset& subset : instance.mesh->subsets) {
                if (subset.texture != 0 && g_use_texture) {
                    // 有 map_Kd 的材质（警车涂装、木纹）：采样贴图，白 tint 不染色。
                    glActiveTexture(GL_TEXTURE0);
                    glBindTexture(GL_TEXTURE_2D, subset.texture);
                    g_lit_shader.SetInt("u_use_texture", 1);
                    g_lit_shader.SetVec3("u_base_color", instance.tint.x, instance.tint.y,
                                         instance.tint.z);
                } else {
                    // 纯色材质（房子瓦片/墙面/窗、树皮/树叶）：用 MTL 的 Kd。
                    g_lit_shader.SetInt("u_use_texture", 0);
                    const cgfinal::Vec3 color{instance.tint.x * subset.base_color.x,
                                              instance.tint.y * subset.base_color.y,
                                              instance.tint.z * subset.base_color.z};
                    g_lit_shader.SetVec3("u_base_color", color.x, color.y, color.z);
                }
                glDrawArrays(GL_TRIANGLES, subset.first_vertex, subset.vertex_count);
            }
            continue;
        }

        g_lit_shader.SetVec3("u_base_color", instance.tint.x, instance.tint.y,
                             instance.tint.z);
        // 逐实例决定是否采样纹理：地面用草地噪声纹理，桌椅用棋盘格；
        // 房子/车/人物/树走上面的材质分段。
        const bool textured = g_use_texture && instance.texture != 0;
        g_lit_shader.SetInt("u_use_texture", textured ? 1 : 0);
        if (textured) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, instance.texture);
        }
        glDrawArrays(GL_TRIANGLES, 0, instance.mesh->vertex_count);
    }
    glBindVertexArray(0);

    // 截图模式不画 HUD，保证交付截图干净；交互模式显示帧率/开关状态。
    if (g_options.shot_path.empty()) {
        DrawHud();
    }

    glutSwapBuffers();
    ++g_frame_count;

    // 每 500ms 统计一次帧率（标题栏 + HUD），避免数字逐帧跳动。
    static int last_fps_time = glutGet(GLUT_ELAPSED_TIME);
    static int frames_since_update = 0;
    ++frames_since_update;
    const int now = glutGet(GLUT_ELAPSED_TIME);
    if (now - last_fps_time >= 500) {
        g_fps = frames_since_update * 1000.0 / static_cast<double>(now - last_fps_time);
        last_fps_time = now;
        frames_since_update = 0;
        UpdateWindowTitle();
    }
    if (!g_options.shot_path.empty() && g_frame_count == g_shot_frame) {
        const int width = g_viewport_width;
        const int height = g_viewport_height;
        std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 3);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
        std::ofstream output(g_options.shot_path, std::ios::binary | std::ios::trunc);
        if (output.is_open()) {
            output << "P6\n" << width << ' ' << height << "\n255\n";
            for (int y = height - 1; y >= 0; --y) {
                output.write(
                    reinterpret_cast<const char*>(&pixels[static_cast<std::size_t>(y) * width * 3]),
                    static_cast<std::streamsize>(width * 3));
            }
            std::cout << "截图已保存: " << g_options.shot_path << std::endl;
        }
        glutLeaveMainLoop();
    }
}

void OnKeyboard(unsigned char key, int /*mouse_x*/, int /*mouse_y*/) {
    g_keys[static_cast<unsigned char>(key)] = true;
    switch (key) {
        case 27:
            glutLeaveMainLoop();
            break;
        case 'w':
        case 'W':
            // 上帝视角下 W 是线框开关；第三人称下 W 用来走路，不再切线框。
            if (g_view_mode == ViewMode::Orbit) {
                g_wireframe = !g_wireframe;
            }
            break;
        case 'l':
        case 'L':
            g_lighting = !g_lighting;
            break;
        case 't':
        case 'T':
            g_use_texture = !g_use_texture;
            break;
        case 'p':
        case 'P':
            g_use_shadow = !g_use_shadow;
            break;
        case '1':
        case '2':
        case '3': {
            // 答辩用视角预设：1 全景 / 2 庭院 / 3 房屋正面（自动回到上帝视角）。
            g_view_mode = ViewMode::Orbit;
            const int index = key - '1';
            g_azimuth = kCameraPresets[index].azimuth;
            g_elevation = kCameraPresets[index].elevation;
            g_distance = kCameraPresets[index].distance;
            break;
        }
        case 'v':
        case 'V':
            // V 在第三人称跟随与固定上帝视角之间切换。
            g_view_mode = (g_view_mode == ViewMode::Orbit) ? ViewMode::ThirdPerson
                                                           : ViewMode::Orbit;
            if (g_view_mode == ViewMode::ThirdPerson) {
                // 进入第三人称时把相机放到角色正后方（角色朝向 + 180°）。
                g_third_camera_yaw = g_player_yaw + 180.0F;
            }
            break;
        case ' ':
            g_auto_orbit = !g_auto_orbit;
            break;
        default:
            break;
    }
}

void OnKeyboardUp(unsigned char key, int /*mouse_x*/, int /*mouse_y*/) {
    g_keys[static_cast<unsigned char>(key)] = false;
}

void OnMouse(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON) {
        g_mouse_dragging = (state == GLUT_DOWN);
        g_last_mouse_x = x;
        g_last_mouse_y = y;
        return;
    }
    // freeglut 用 3/4 表示滚轮上/下：上帝视角调轨道距离，第三人称调跟随距离。
    if (state == GLUT_DOWN && (button == 3 || button == 4)) {
        const float step = (button == 3) ? -1.0F : 1.0F;
        if (g_view_mode == ViewMode::ThirdPerson) {
            g_third_distance = std::clamp(g_third_distance + step, 4.0F, 18.0F);
        } else {
            g_distance = std::clamp(g_distance + step * 1.2F, 5.0F, 40.0F);
        }
    }
}

void OnMotion(int x, int y) {
    if (!g_mouse_dragging) {
        return;
    }
    const float delta_x = static_cast<float>(x - g_last_mouse_x);
    const float delta_y = static_cast<float>(y - g_last_mouse_y);
    if (g_view_mode == ViewMode::ThirdPerson) {
        // 第三人称：鼠标右拖 = 视角右转，上拖 = 抬头（相机降低）。
        // 相机角度独立于角色朝向，只由鼠标改变。
        g_third_camera_yaw += delta_x * 0.35F;
        g_third_pitch = std::clamp(g_third_pitch + delta_y * 0.2F, 2.0F, 55.0F);
    } else {
        // 上帝视角：同样遵循 FPS 习惯，右拖右转、上拖抬头。
        g_azimuth += delta_x * 0.4F;
        g_elevation = std::clamp(g_elevation + delta_y * 0.3F, -10.0F, 80.0F);
    }
    g_last_mouse_x = x;
    g_last_mouse_y = y;
}

void OnReshape(int width, int height) {
    g_viewport_width = width > 0 ? width : 1;
    g_viewport_height = height > 0 ? height : 1;
}

}  // namespace

int main(int argc, char** argv) {
    g_options = ParseOptions(argc, argv);
    g_wireframe = g_options.wireframe;
    g_use_texture = !g_options.no_texture;
    g_use_shadow = !g_options.no_shadow;
    if (g_options.azimuth >= 0.0F) {
        g_azimuth = g_options.azimuth;
    }
    if (g_options.elevation >= 0.0F) {
        g_elevation = g_options.elevation;
    }
    if (g_options.distance >= 0.0F) {
        g_distance = g_options.distance;
    }
    if (g_options.third_person) {
        // 截图构图：把角色放到场景前缘、面向房子，相机在背后能看到桌椅/车/房子。
        g_view_mode = ViewMode::ThirdPerson;
        g_player_pos = {0.0F, 0.0F, 5.5F};
        g_player_yaw = 180.0F;
        g_third_camera_yaw = g_player_yaw + 180.0F;  // 相机在角色正后方
    }
    if (g_options.demo_walk) {
        // 自动按住 W 走 2 秒再截图：能直观看到角色位移与相机跟随。
        g_keys[static_cast<unsigned char>('w')] = true;
        g_shot_frame = 120;
    }
    if (g_options.demo_strafe) {
        // 自动按住 D 横移 2 秒：验证右移方向与角色转身正确。
        g_keys[static_cast<unsigned char>('d')] = true;
        g_shot_frame = 120;
    }
    if (g_options.player_yaw > -999.0F) {
        g_player_yaw = g_options.player_yaw;
        if (g_view_mode == ViewMode::ThirdPerson && g_options.camera_yaw < -999.0F) {
            g_third_camera_yaw = g_player_yaw + 180.0F;
        }
    }
    if (g_options.camera_yaw > -999.0F) {
        g_third_camera_yaw = g_options.camera_yaw;
    }
    std::cout << "视角: " << (g_view_mode == ViewMode::ThirdPerson ? "THIRD" : "ORBIT")
              << " | player_yaw=" << g_player_yaw
              << " | camera_yaw=" << g_third_camera_yaw
              << " | third_distance=" << g_third_distance << std::endl;

    glutInit(&argc, argv);
    glutInitContextVersion(3, 3);
    glutInitContextProfile(GLUT_CORE_PROFILE);
    glutInitContextFlags(GLUT_FORWARD_COMPATIBLE);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH | GLUT_MULTISAMPLE);
    glutInitWindowSize(g_options.width, g_options.height);
    glutCreateWindow("CG Final - OpenGL 3.3");
#ifdef _WIN32
    g_window_handle = FindWindowW(nullptr, L"CG Final - OpenGL 3.3");
    if (g_window_handle != nullptr) {
        SetWindowTextW(g_window_handle, L"计算机图形学大作业 - OpenGL 3.3");
    }
#endif

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cerr << "GLEW 初始化失败\n";
        return 1;
    }
    while (glGetError() != GL_NO_ERROR) {
    }

    std::string error;
    if (!g_lit_shader.LoadFromFiles("shaders/lit.vert", "shaders/lit.frag", &error)) {
        std::cerr << "lit 着色器失败: " << error << '\n';
        return 1;
    }
    if (!g_sky_shader.LoadFromFiles("shaders/sky.vert", "shaders/sky.frag", &error)) {
        std::cerr << "sky 着色器失败: " << error << '\n';
        return 1;
    }
    if (!g_depth_shader.LoadFromFiles("shaders/depth.vert", "shaders/depth.frag", &error)) {
        std::cerr << "depth 着色器失败: " << error << '\n';
        return 1;
    }

    g_texture = CreateCheckerTexture(256, 32, 1.0F, 1.0F, 1.0F);
    g_ground_texture = CreateGrassTexture(256);
    // 桌面用木纹贴图，棋盘格留给报告里的"程序纹理"章节做对比。
    const GLuint wood_texture = LoadPpmTexture("assets/Wood1.ppm");

    Mesh* ground = LoadMesh("assets/ground.obj");
    Mesh* chair = LoadMesh("assets/chair.obj");
    Mesh* tree = LoadMesh("assets/tree.obj");
    Mesh* house = LoadMesh("assets/house.obj");
    Mesh* car = LoadMesh("assets/police-car.obj");
    // table.obj 与 wawa.obj 是 Z 轴向上的老式 OBJ，直接加载会竖着/躺倒。
    Mesh* table = LoadMesh("assets/table.obj", true);
    // 人物换成 Minecraft 风格 Steve：带皮肤贴图，比原来没有五官的白色
    // 雕塑更接近参考项目的近景人物。
    Mesh* player = LoadMesh("assets/steve.obj", false, true);

    if (ground != nullptr) {
        // uv_scale 曾是 12，导致 8×8 的棋盘格被重复 96 次，肉眼看上去就是纯色。
        // 地面放大到 200×200 并把 uv_scale 同比放大，远处边缘落在远裁剪面之外，
        // 相机低角度看向远处时不会露出"世界边缘"。
        g_instances.push_back(Instance{ground, {0.0F, 0.0F, 0.0F}, 0.0F, 200.0F,
                                       {0.50F, 0.66F, 0.38F}, g_ground_texture, 12.5F});
        // 桌子旁铺一块红白格野餐垫：既保留程序棋盘格的直观展示，
        // 又给前景增加一块暖色，避免左下角只有草地。
        g_instances.push_back(Instance{ground, {2.8F, 0.015F, 3.6F}, 12.0F, 2.2F,
                                       {0.88F, 0.55F, 0.45F}, g_texture, 0.6F});
    }
    // 建筑：双坡屋顶的乡村小屋。改用 MTL 的 Kd 分段配色（红瓦/粉墙/深色窗），
    // 比整栋棋盘格更接近参考图的石屋，也让"材质"成为可见的渲染特性。
    if (house != nullptr) {
        g_instances.push_back(Instance{house, {-6.5F, 0.0F, -8.5F}, 10.0F, 5.6F,
                                       {0.90F, 0.90F, 0.90F}, 0, 1.0F});
    }
    // 交通工具：警车停在房子右侧的空地上，车头朝右、侧对相机，
    // 避开桌椅的遮挡（参考图里车也是侧面完整入画）。
    if (car != nullptr) {
        g_instances.push_back(Instance{car, {2.8F, 0.0F, -6.2F}, 180.0F, 2.6F,
                                       {1.0F, 1.0F, 1.0F}, 0, 1.0F});
    }
    // 家具：木桌 + 三把椅子，围成户外休息区（放在画面右侧，避免挡住房子）。
    if (table != nullptr) {
        g_instances.push_back(Instance{table, {7.2F, 0.0F, 0.8F}, 20.0F, 2.4F,
                                       {1.0F, 0.92F, 0.82F}, wood_texture, 3.0F});
    }
    if (chair != nullptr) {
        // 椅子改用 MTL 的 Wood1 木纹贴图（texture=0 交给材质分段），
        // 满身棋盘格会像塑料椅，木纹更接近参考图。
        g_instances.push_back(Instance{chair, {9.8F, 0.0F, 1.8F}, -80.0F, 2.2F,
                                       {0.95F, 0.88F, 0.78F}, 0, 1.0F});
        g_instances.push_back(Instance{chair, {4.6F, 0.0F, 2.6F}, 100.0F, 2.2F,
                                       {0.90F, 0.84F, 0.74F}, 0, 1.0F});
        g_instances.push_back(Instance{chair, {7.6F, 0.0F, 3.9F}, 175.0F, 2.2F,
                                       {1.0F, 0.92F, 0.82F}, 0, 1.0F});
    }
    // 人物：玩家角色，初始站在左前方；第三人称模式下由 WASD 控制行走。
    if (player != nullptr) {
        g_player_index = static_cast<int>(g_instances.size());
        g_instances.push_back(Instance{player, g_player_pos,
                                       g_player_yaw + kPlayerModelYawOffset, 2.4F,
                                       {1.0F, 1.0F, 1.0F}, 0, 1.0F});
    }
    // 植物：六棵树沿场景外围摆放，近景两棵从左右入画，远端四棵补背景。
    // tint 保持白色，树干/枝叶的棕色与绿色来自 tree.mtl 的两个材质。
    if (tree != nullptr) {
        g_instances.push_back(Instance{tree, {-11.5F, 0.0F, 0.0F}, 30.0F, 4.2F,
                                       {0.85F, 0.95F, 0.85F}, 0, 1.0F});
        g_instances.push_back(Instance{tree, {13.5F, 0.0F, -3.0F}, -40.0F, 4.0F,
                                       {0.85F, 0.95F, 0.85F}, 0, 1.0F});
        g_instances.push_back(Instance{tree, {-3.0F, 0.0F, -15.0F}, 120.0F, 4.2F,
                                       {0.85F, 0.95F, 0.85F}, 0, 1.0F});
        g_instances.push_back(Instance{tree, {9.0F, 0.0F, -13.0F}, 80.0F, 3.8F,
                                       {0.85F, 0.95F, 0.85F}, 0, 1.0F});
        g_instances.push_back(Instance{tree, {-14.0F, 0.0F, -5.0F}, 10.0F, 3.6F,
                                       {0.85F, 0.95F, 0.85F}, 0, 1.0F});
        g_instances.push_back(Instance{tree, {4.0F, 0.0F, -17.0F}, 60.0F, 4.0F,
                                       {0.85F, 0.95F, 0.85F}, 0, 1.0F});
    }

    CreateShadowMap();
    CreateSky();

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    // 4x MSAA：浏览器边缘的锯齿在近景桌椅/栏杆上很明显，开启后轮廓更干净。
    glEnable(GL_MULTISAMPLE);

    std::cout << "场景物体数: " << g_instances.size() << std::endl;

    glutDisplayFunc(OnDisplay);
    glutKeyboardFunc(OnKeyboard);
    glutKeyboardUpFunc(OnKeyboardUp);
    glutMouseFunc(OnMouse);
    glutMotionFunc(OnMotion);
    glutReshapeFunc(OnReshape);
    glutIdleFunc([]() {
        // 按真实时间推进角色移动，避免移动速度随帧率变化。
        static int last_time = glutGet(GLUT_ELAPSED_TIME);
        const int now = glutGet(GLUT_ELAPSED_TIME);
        float dt = static_cast<float>(now - last_time) / 1000.0F;
        last_time = now;
        dt = std::clamp(dt, 0.0F, 0.1F);
        UpdatePlayer(dt);
        UpdateCamera(dt);

        // 空格开启自动环绕后，每帧转 0.25°，答辩时无需鼠标也能展示全场景。
        if (g_auto_orbit && g_view_mode == ViewMode::Orbit) {
            g_azimuth += 0.25F;
            if (g_azimuth > 360.0F) {
                g_azimuth -= 360.0F;
            }
        }
        glutPostRedisplay();
    });
    glutMainLoop();

    g_lit_shader.Release();
    g_sky_shader.Release();
    g_depth_shader.Release();
    return 0;
}
