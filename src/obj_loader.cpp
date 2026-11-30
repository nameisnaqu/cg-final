// obj_loader.cpp
// OBJ 解析实现：逐行读取，收集 v/vt/vn，遇到 f 时三角化并展开成交错顶点。
//
// 作者: DSH Agent
// 日期: 2026-11-27
//
// v2：增加 MTL 材质解析。OBJ 用 `usemtl` 把面按材质分段，MTL 给每段一个
// 漫反射色 Kd（房子的红瓦/粉墙、树的棕干/绿叶都靠它区分）。渲染端按
// SubMesh 分段设置基础色，避免整栋建筑一个颜色。

#include "cgfinal/obj_loader.h"

#include <cctype>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace cgfinal {
namespace {

/// 面顶点索引（1-based，0 表示该项缺失）。
struct CornerIndex {
    int position = 0;
    int texcoord = 0;
    int normal = 0;
};

/// @brief 解析 "v"、"v/vt"、"v//vn"、"v/vt/vn" 四种形式。
///
/// 用 find('/') 手工切分而不是 std::getline，因为 "v//vn" 中间的空字段
/// 会被 getline 吃掉，导致列错位。
CornerIndex ParseCorner(const std::string& token) {
    CornerIndex corner;
    int field = 0;
    std::size_t begin = 0;
    while (begin <= token.size() && field < 3) {
        const std::size_t slash = token.find('/', begin);
        const std::size_t end = (slash == std::string::npos) ? token.size() : slash;
        if (end > begin) {
            try {
                const int value = std::stoi(token.substr(begin, end - begin));
                if (field == 0) {
                    corner.position = value;
                } else if (field == 1) {
                    corner.texcoord = value;
                } else {
                    corner.normal = value;
                }
            } catch (const std::exception&) {
                // 非数字（如注释混入）时忽略该字段。
            }
        }
        if (slash == std::string::npos) {
            break;
        }
        begin = slash + 1;
        ++field;
    }
    return corner;
}

/// @brief 取第 index 个元素（1-based）；越界返回 nullptr。
template <typename T>
const T* At(const std::vector<T>& items, int index) {
    if (index <= 0 || static_cast<std::size_t>(index) > items.size()) {
        return nullptr;
    }
    return &items[static_cast<std::size_t>(index) - 1];
}

/// @brief 去掉首尾空白（Windows 换行会留下 '\r'）。
std::string Trim(const std::string& text) {
    std::size_t begin = 0;
    while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
        ++begin;
    }
    std::size_t end = text.size();
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
        --end;
    }
    return text.substr(begin, end - begin);
}

/// @brief 取路径的目录部分（含末尾分隔符）；没有目录时返回空串。
std::string DirectoryOf(const std::string& path) {
    const std::size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? std::string() : path.substr(0, slash + 1);
}

/// MTL 中的一个材质。
struct MaterialInfo {
    float diffuse[3] = {1.0F, 1.0F, 1.0F};
    std::string texture;
};

/// @brief 读取 MTL；文件缺失或不可读时返回空表（调用方回落为白色）。
std::map<std::string, MaterialInfo> LoadMtl(const std::string& path) {
    std::map<std::string, MaterialInfo> materials;
    std::ifstream stream(path);
    if (!stream.is_open()) {
        return materials;
    }
    std::string line;
    std::string current;
    while (std::getline(stream, line)) {
        std::istringstream line_stream(line);
        std::string tag;
        line_stream >> tag;
        if (tag == "newmtl") {
            std::string name;
            line_stream >> name;
            current = Trim(name);
            materials[current] = MaterialInfo{};
        } else if (!current.empty() && tag == "Kd") {
            float r = 1.0F;
            float g = 1.0F;
            float b = 1.0F;
            if (line_stream >> r >> g >> b) {
                MaterialInfo& material = materials[current];
                material.diffuse[0] = r;
                material.diffuse[1] = g;
                material.diffuse[2] = b;
            }
        } else if (!current.empty() && tag == "map_Kd") {
            std::string name;
            std::getline(line_stream, name);
            materials[current].texture = Trim(name);
        }
    }
    return materials;
}

}  // namespace

bool LoadObj(const std::string& path, MeshData* mesh, std::string* error) {
    if (mesh == nullptr) {
        if (error != nullptr) {
            *error = "mesh 输出指针为空";
        }
        return false;
    }

    std::ifstream stream(path);
    if (!stream.is_open()) {
        if (error != nullptr) {
            *error = "无法打开 OBJ 文件: " + path;
        }
        return false;
    }

    std::vector<float> positions;  // 每 3 个一组
    std::vector<float> texcoords;  // 每 2 个一组
    std::vector<float> normals;    // 每 3 个一组

    mesh->vertices.clear();
    mesh->vertex_count = 0;
    mesh->submeshes.clear();

    const std::string directory = DirectoryOf(path);
    std::map<std::string, MaterialInfo> materials;
    std::vector<SubMesh> submeshes;
    int current_submesh = -1;

    // 确保存在一个可写的材质区间：fi 里第一个面之前也要有归属。
    const auto ensure_submesh = [&submeshes, &current_submesh]() -> int {
        if (current_submesh < 0) {
            SubMesh submesh;
            submeshes.push_back(submesh);
            current_submesh = static_cast<int>(submeshes.size()) - 1;
        }
        return current_submesh;
    };

    const auto append_corner = [&](const CornerIndex& corner) -> bool {
        const float* position = nullptr;
        if (corner.position > 0 &&
            static_cast<std::size_t>(corner.position) * 3 <= positions.size() + 2) {
            position = &positions[static_cast<std::size_t>(corner.position - 1) * 3];
        }
        if (position == nullptr) {
            return false;  // 位置缺失的面顶点直接跳过，避免生成 NaN 顶点
        }
        mesh->vertices.push_back(position[0]);
        mesh->vertices.push_back(position[1]);
        mesh->vertices.push_back(position[2]);

        const float* normal = nullptr;
        if (corner.normal > 0 &&
            static_cast<std::size_t>(corner.normal) * 3 <= normals.size() + 2) {
            normal = &normals[static_cast<std::size_t>(corner.normal - 1) * 3];
        }
        if (normal != nullptr) {
            mesh->vertices.push_back(normal[0]);
            mesh->vertices.push_back(normal[1]);
            mesh->vertices.push_back(normal[2]);
        } else {
            mesh->vertices.push_back(0.0F);
            mesh->vertices.push_back(1.0F);
            mesh->vertices.push_back(0.0F);
        }

        const float* texcoord = nullptr;
        if (corner.texcoord > 0 &&
            static_cast<std::size_t>(corner.texcoord) * 2 <= texcoords.size() + 1) {
            texcoord = &texcoords[static_cast<std::size_t>(corner.texcoord - 1) * 2];
        }
        if (texcoord != nullptr) {
            mesh->vertices.push_back(texcoord[0]);
            mesh->vertices.push_back(texcoord[1]);
        } else {
            mesh->vertices.push_back(0.0F);
            mesh->vertices.push_back(0.0F);
        }
        mesh->vertex_count += 1;
        return true;
    };

    std::string line;
    while (std::getline(stream, line)) {
        if (line.empty() || line[0] == '#') {
            continue;
        }
        std::istringstream line_stream(line);
        std::string tag;
        line_stream >> tag;

        if (tag == "v") {
            float x = 0.0F;
            float y = 0.0F;
            float z = 0.0F;
            if (line_stream >> x >> y >> z) {
                positions.push_back(x);
                positions.push_back(y);
                positions.push_back(z);
            }
        } else if (tag == "vt") {
            float u = 0.0F;
            float v = 0.0F;
            if (line_stream >> u >> v) {
                texcoords.push_back(u);
                texcoords.push_back(v);
            }
        } else if (tag == "vn") {
            float x = 0.0F;
            float y = 0.0F;
            float z = 0.0F;
            if (line_stream >> x >> y >> z) {
                normals.push_back(x);
                normals.push_back(y);
                normals.push_back(z);
            }
        } else if (tag == "mtllib") {
            std::string name;
            std::getline(line_stream, name);
            name = Trim(name);
            if (!name.empty()) {
                materials = LoadMtl(directory + name);
            }
        } else if (tag == "usemtl") {
            std::string name;
            std::getline(line_stream, name);
            name = Trim(name);
            const auto found = materials.find(name);
            if (current_submesh >= 0 &&
                submeshes[static_cast<std::size_t>(current_submesh)].vertex_count == 0) {
                // 上一个材质还没有产生任何面：直接改名，避免出现空区间。
                SubMesh& submesh = submeshes[static_cast<std::size_t>(current_submesh)];
                submesh.material = name;
                if (found != materials.end()) {
                    submesh.diffuse[0] = found->second.diffuse[0];
                    submesh.diffuse[1] = found->second.diffuse[1];
                    submesh.diffuse[2] = found->second.diffuse[2];
                    submesh.texture = found->second.texture;
                }
            } else {
                SubMesh submesh;
                submesh.material = name;
                if (found != materials.end()) {
                    submesh.diffuse[0] = found->second.diffuse[0];
                    submesh.diffuse[1] = found->second.diffuse[1];
                    submesh.diffuse[2] = found->second.diffuse[2];
                    submesh.texture = found->second.texture;
                }
                submeshes.push_back(submesh);
                current_submesh = static_cast<int>(submeshes.size()) - 1;
            }
        } else if (tag == "f") {
            std::vector<CornerIndex> corners;
            std::string token;
            while (line_stream >> token) {
                corners.push_back(ParseCorner(token));
            }
            const int submesh_index = ensure_submesh();
            // 扇形三角化：n 边形拆成 (n-2) 个三角形，适用于凸多边形
            // （OBJ 里的面通常是凸的；凹多边形会得到略微错误的三角剖分）。
            for (std::size_t i = 1; i + 1 < corners.size(); ++i) {
                const std::size_t before = mesh->vertex_count;
                append_corner(corners[0]);
                append_corner(corners[i]);
                append_corner(corners[i + 1]);
                // 区间长度按实际追加的顶点数累计（正常为 3，缺索引时更少），
                // 否则绘制区间会错位、只画出模型的一小部分。
                submeshes[static_cast<std::size_t>(submesh_index)].vertex_count +=
                    static_cast<int>(mesh->vertex_count - before);
            }
        }
    }

    if (mesh->vertex_count == 0) {
        if (error != nullptr) {
            *error = "OBJ 中没有可用面（可能只有顶点没有 f 行）: " + path;
        }
        return false;
    }

    // 丢弃空区间并重新计算起始顶点：区间顺序与 OBJ 中出现顺序一致，
    // 顶点也是按顺序追加的，所以 first_vertex 等于前面区间顶点数之和。
    int first = 0;
    for (SubMesh& submesh : submeshes) {
        submesh.first_vertex = first;
        first += submesh.vertex_count;
        if (submesh.vertex_count > 0) {
            mesh->submeshes.push_back(submesh);
        }
    }
    // 没有 usemtl 的模型（地面、桌子、娃娃）只有一个空材质区间，
    // 清空后渲染端会回落到实例 tint + 贴图。
    if (mesh->submeshes.size() <= 1 &&
        (mesh->submeshes.empty() || mesh->submeshes.front().material.empty())) {
        mesh->submeshes.clear();
    }
    return true;
}

}  // namespace cgfinal
