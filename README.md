# 计算机图形学课程项目 · 可交互三维渲染系统

基于 OpenGL 3.3 core 的简易三维渲染系统，实现几何变换、Blinn-Phong 光照、纹理映射、
MTL 材质、阴影映射与轨道相机交互。场景含 **15 个实例**：红瓦乡村小屋、黑白警车、
木桌与三把木椅、Steve 人物、红白格野餐垫、六棵树和草地，覆盖建筑/交通工具/家具/植物四类。

![场景总览](docs/shots/p2_scene.png)

## 依赖

| 项 | 要求 |
|---|---|
| 编译器 | MSVC 2022（VS 17 2022）或 GCC 11+ |
| CMake | ≥ 3.16（本机系统 4.1.0 会崩，用 vcpkg 自带的 4.4.3） |
| 图形库 | freeglut、GLEW、OpenGL（通过 vcpkg 安装） |

## 一键构建（Makefile）

项目根提供 `Makefile`（GNU make，Windows 下可用 Cygwin / MSYS2 / Git Bash 自带的 make）：

```bash
make            # 构建 Release
make run        # 构建并运行
make shot       # 构建 + 重新生成 docs/shots 下 9 张截图
make report     # 报告 Markdown -> DOCX -> PDF
make slides     # 答辩 PPTX -> PDF
make zip        # 打包交付 zip
```

默认使用本机 CMake 4.4.3 与 LibreOffice Kit 的绝对路径；换机器时用
`make CMAKE="C:/path/to/cmake.exe" build` 覆盖（或直接改 Makefile 顶部变量）。

## 构建

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 ^
      -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
```

## 运行

```bat
build\Release\cgfinal.exe
```

自动截图（供验证，必须在项目根目录执行，`shaders/` 与 `assets/` 是相对路径）：

```bat
build\Release\cgfinal.exe --shot out.ppm
build\Release\cgfinal.exe --shot wire.ppm --wireframe
build\Release\cgfinal.exe --shot back.ppm --azimuth 210 --elevation 12 --distance 13
```

## 操作

| 按键 | 功能 |
|---|---|
| `V` | 第三人称跟随 / 固定上帝视角切换 |
| `W` `A` `S` `D` | 第三人称下行走（相对相机方向，角色自动转身） |
| 鼠标左键拖拽 | 上帝视角旋转 / 第三人称绕角色环绕 |
| 鼠标滚轮 | 上帝视角缩放 / 第三人称调整跟随距离 |
| `1` / `2` / `3` | 上帝视角预设：全景 / 庭院 / 房屋正面 |
| 空格 | 自动环绕开关（仅上帝视角） |
| `W`（上帝视角下） | 线框 / 实体切换；第三人称下用于走路 |
| `L` / `T` / `P` | 光照 / 纹理 / 阴影开关 |
| `ESC` | 退出 |

左下角 HUD 显示当前视角、实时 FPS、物体数与操作提示（`--shot` 截图模式不显示）。

## 目录结构

```
cg-final/
├── CMakeLists.txt
├── include/cgfinal/     math3d.h / obj_loader.h / shader.h
├── src/                 main.cpp / obj_loader.cpp / shader.cpp
├── shaders/             lit / depth / sky 三组着色器（sky 含 fbm 云）
├── assets/              OBJ + MTL 模型、PPM 贴图（来源见 docs/models.md）
├── docs/                课程报告（md / docx / pdf）、运行截图、models.md
└── tools/               报告 Markdown 转 DOCX 脚本
```

## 已知限制

- 模型与贴图来自本机参考项目目录，**无明确许可证**，公开发布前应替换为 CC0/CC-BY
  模型（详见 `docs/models.md`）；
- 房子与树只有 MTL 的 `Kd` 纯色，没有贴图；警车/椅子/人物有 `map_Kd` 贴图；
- 仅点光源投射阴影，方向光不参与阴影；
- 未实现 PBR、后处理与抗锯齿。
