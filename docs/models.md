# 模型与贴图来源说明

> 课程要求"基于公开几何模型"。本文件逐个记录 `assets/` 下每个模型/贴图的来源、
> 许可证状态与预处理方式，供答辩与合规审查核对。

## 1 来源与许可证状态（必须如实阅读）

所有 OBJ 几何与外部贴图均拷贝自本机参考项目：

```
E:\CodexWorkspace\图形学项目\My-CG-Project\texture\
```

该参考项目是**他人的课程大作业**，仓库根目录**没有 LICENSE 文件**。按著作权法默认规则，
无许可证 = 保留所有权利（All Rights Reserved）。因此：

- 本项目**只拷贝模型/贴图文件**，**没有复制参考项目的任何代码**；
- 这些资产仅用于本次课程作业的本地演示与报告，**不用于商业用途、不再分发**；
- 提交前如需公开仓库，应把 `assets/` 中的第三方模型替换为明确授权（CC0 / CC-BY）
  的公开模型（ModelNet、Free3D、Sketchfab 的 CC 授权条目），并同步更新本文件；
- 报告与答辩中已注明"模型来自公开模型库/参考项目，仅课程演示"。

> 结论：**许可证状态 = 未明（无 LICENSE）**。这是本项目已知的合规风险，
> 在第 10 章"局限"中同样如实列出，没有写成"已授权"。

## 2 几何模型清单

| 文件 | 大小 | 顶点数 | 三角面数 | 材质数 | 用途 |
|---|---:|---:|---:|---:|---|
| `house.obj` | 13.3 MB | 414,264 | 138,088 | 9 | 乡村小屋（红瓦/粉墙/窗/玻璃/烟囱） |
| `police-car.obj` | 651 KB | 27,984 | 4,664 | 12 | 警车（车身 9 张贴图 + 黑色轮胎/红色警灯） |
| `table.obj` | 1.76 MB | 64,320 | 21,440 | 1（mtl 缺失） | 木桌，运行时用木纹贴图 |
| `chair.obj` | 1.34 MB | 45,660 | 15,220 | 1 | 木椅，`Wood1.jpg` 木纹 |
| `tree.obj` | 169 KB | 4,104 | 1,368 | 2 | 树（棕色树干 + 绿色枝叶） |
| `steve.obj` | 8 KB | 240 | 40 | 1 | Minecraft 风格人物，`Steve.png` 皮肤 |
| `ground.obj` | 377 B | 6 | 2 | — | 地面/野餐垫共用的平面 |
| `cube.obj` | 377 B | 6 | 2 | — | 早期 MVP 验证用，场景中未使用 |

所有模型在加载时都会做**包围球归一化 + 包围盒最低点贴地**，因此原始尺度差异
（tree 半径 8210、chair 半径 44、car 半径 1.4）不会影响摆放。

## 3 材质与贴图

### 3.1 MTL 材质

拷入 `assets/` 的 MTL 文件：`house.mtl`、`police-car.mtl`、`tree.mtl`、`chair.mtl`。
解析器只读取 `newmtl`、`Kd`（漫反射色）与 `map_Kd`（贴图文件名）三个字段。

- 房子：`tile` 红瓦、`walls` 粉墙、`window` 深色窗、`roof2` 黑檐、`marble`、`glass`、`chim`；
- 树：`BROWN_FABRIC` 树干（0.83, 0.54, 0.07）、`GREEN_VINES` 树叶（0.25, 0.70, 0.09）；
- 警车：车身灰、`Physical5` 黑色轮胎、`Physical7` 红色警灯；
- 椅子：`01b3_cadeira` + `Wood1.jpg`。

### 3.2 外部贴图 → PPM

项目坚持零第三方依赖，运行时无法解码 JPG/PNG（需要 libjpeg/libpng/stb_image）。
因此用 Python 的 Pillow 在构建期把贴图统一转成 **P6 PPM（≤256×256）**，
运行时由 `LoadPpmTexture()` 解析十几字节的文件头后上传 GPU：

| 原始文件 | 转换后 | 尺寸 | 用途 |
|---|---|---|---|
| `Car-Top.jpg` | `Car-Top.ppm` | 256×97 | 车顶 |
| `Car-syren-Side.jpg` | `Car-syren-Side.ppm` | 256×30 | 警灯侧面 |
| `Car-Front-Grill.jpg` | `Car-Front-Grill.ppm` | 187×50 | 前格栅 |
| `Car-Front-Light.jpg` | `Car-Front-Light.ppm` | 116×32 | 前灯 |
| `Car-Side-1.jpg` | `Car-Side-1.ppm` | 256×63 | 车身侧面/警徽 |
| `Car-siren-Top.jpg` | `Car-siren-Top.ppm` | 256×38 | 警灯顶 |
| `Cerchioni.jpg` | `Cerchioni.ppm` | 256×251 | 轮毂 |
| `images.png` | `images.ppm` | 225×225 | 车身细节 |
| `Wood1.jpg` | `Wood1.ppm` | 256×99 | 椅子/桌子木纹 |
| `Steve.png` | `Steve.ppm` | 256×119 | 人物皮肤（UV 需上下翻转） |

转换脚本是一次性工具，未纳入仓库；`docs/` 只保留本说明。PPM 为未压缩格式，
10 张合计约 0.7 MB，可直接随作业打包。

### 3.3 程序生成纹理（无版权问题）

- 草地：256×256 两层确定性哈希噪声（细颗粒 + 粗斑块），mipmap 三线性过滤；
- 棋盘格：256×256、每格 32 像素，用于野餐垫与报告中的纹理对比；
- 天空：片元着色器内 4 层 value-noise fbm 生成的静态云，无贴图文件。

## 4 预处理流程（可复现）

1. 从参考项目 `texture/` 拷贝 `.obj` 与 `.mtl` 到 `cg-final/assets/`；
2. 用 Pillow 把 MTL 中 `map_Kd` 引用的图片转成同名 `.ppm`（最长边 256）；
3. 运行 `build\Release\cgfinal.exe`，程序按 OBJ 的 `mtllib` 自动加载 MTL 与 PPM；
4. 若贴图缺失，`LoadPpmTexture()` 返回 0，该材质自动回落到 `Kd` 纯色，不会崩溃。
