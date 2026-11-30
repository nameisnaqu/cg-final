// obj_loader.h
// 最小 OBJ 模型解析器：读取 v / vt / vn / f，三角化后输出交错顶点数据。
//
// 作者: DSH Agent
// 日期: 2026-11-27
//
// 为什么自己写：本机无法安装 assimp（代理关闭、vcpkg 下载失败），
// 而 OBJ 是最简单的文本模型格式，作业所需的功能（顶点/法线/UV/面）两百行内可控。
// 只支持正索引与三角/多边形面；负索引与自由曲面（curv/bezier）不支持，遇到时跳过。

#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace cgfinal {

/// @brief 一个材质的绘制区间。
///
/// OBJ 用 `usemtl` 把面按材质分组，配套的 MTL 文件给每个材质一个漫反射色
/// `Kd`。渲染时逐段设置基础色，房子就能呈现"红瓦 / 粉墙 / 深色窗"的分色，
/// 而不是整栋一个颜色；树木也能区分棕色树干与绿色枝叶。
struct SubMesh {
    int first_vertex = 0;
    int vertex_count = 0;
    std::string material;
    float diffuse[3] = {1.0F, 1.0F, 1.0F};
    /// MTL 里的 `map_Kd`（相对 OBJ 所在目录）；为空表示纯色。
    std::string texture;
};

/// @brief 解析后的网格数据。
///
/// 顶点按 position(3) + normal(3) + uv(2) 交错排列，可直接上传到 VBO；
/// 缺少法线时填 (0, 1, 0)，缺少 UV 时填 (0, 0)。
struct MeshData {
    std::vector<float> vertices;
    std::size_t vertex_count = 0;
    /// 按材质顺序排列的绘制区间；没有 `usemtl` 时为空。
    std::vector<SubMesh> submeshes;
};

/// @brief 从 OBJ 文件加载网格。
/// @param path  OBJ 文件路径（相对工作目录）。
/// @param mesh  输出：交错顶点数据。
/// @param error 失败时写入可读原因。
/// @return 成功返回 true。
bool LoadObj(const std::string& path, MeshData* mesh, std::string* error);

}  // namespace cgfinal
