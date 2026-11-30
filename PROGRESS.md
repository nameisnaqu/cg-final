# 进度台账 · 图形学大作业（A 方案）

> 每轮开工先读 `TASK.md`（任务合同）与本文件。
> 状态：⬜ 未开始 / 🔄 进行中 / ✅ 完成

---

## 1. 阶段状态

| 阶段 | 名称 | 状态 | 证据 | 备注 |
|---|---|---|---|---|
| P0 | 环境与骨架（窗口 + GL 上下文） | ✅ | 构建 0 error / 0 warning；窗口 1280×720；`GL 3.3.0 Core Profile`；截图 `docs/shots/p0_window.png` | 改用 freeglut + GLEW（零新增依赖） |
| P1 | 模型加载与 MVP | ✅ | OBJ 解析器 + chair.obj（45,660 顶点）+ 包围球自动缩放；截图 `docs/shots/p2_lit.png` | 模型暂用 My-CG-Project 资产，待换公开模型 |
| P2 | 光照（Blinn-Phong） | ✅ | `shaders/lit.frag`：环境光 + 点光源（半程向量高光）+ 方向光补光 + gamma | 明暗过渡正确 |
| P3 | 纹理映射 | ✅ | 程序生成 256×256 棋盘格 + mipmap；UV 缺失时用 xz 平面投影兜底 | 椅面棋盘格可见 |
| P4 | 交互（轨道相机 + 键位） | ✅ | 鼠标拖拽旋转、滚轮缩放、W/L/T/P/S 键；轨道相机代码在 `main.cpp` | 代码完成 |
| P5 | 增强（可选） | ✅ | 阴影映射（1024×1024 深度图）+ 天空渐变 + 多实例场景 | 超出最低要求 |
| P6 | 文档报告 + PDF | ✅ | `docs/课程报告.pdf`（18 页，1.09 MB，7 张截图）+ `docs/答辩演示.pptx`（15 页）/ `.pdf` / `.md` | 报告 40% + 答辩 30% |
| P7 | 打磨与打包 | ✅ | `图形学大作业_三维渲染系统.zip`（68 文件，21.19 MB，CRC 通过）+ `Makefile`（make build/run/shot/report/slides/zip 全部实测） | 含双视角、7 模型、10 贴图、12 截图、报告与答辩材料 |

---

## 2. 环境事实（已确认，不要重复探测）

| 项 | 值 |
|---|---|
| 工作目录 | `E:\CodexWorkspace\图形学项目\cg-final` |
| 编译器 | MSVC 19.44.35222（VS 2022 BuildTools） |
| CMake | **必须用** `D:\soft_wares4\vcpkg_\downloads\tools\cmake-4.4.3-windows\cmake-4.4.3-windows-x86_64\bin\cmake.exe` |
| vcpkg | `D:\soft_wares4\vcpkg_\vcpkg.exe`；**已装** freeglut 3.8.0 / glew 2.3.1 / opengl |
| 依赖策略 | **零新增依赖**：freeglut + GLEW + 自写 Vec3/Mat4 + 自写 OBJ 解析 |
| 网络 | 代理 `127.0.0.1:7899` **已关闭**；直连 github 可用（Python），但 vcpkg 的 curl 报 `CRYPT_E_NO_REVOCATION_CHECK` |
| 系统 CMake 4.1.0 | **会崩**（0xC0000409），禁用 |

---

## 3. 进度记录

| 轮次 | 时间 | 阶段 | 产出 | 备注 |
|---:|---|---|---|---|
| 0 | 2026-11-27 | — | 建立任务合同与台账 | 等待执行 |
| 1 | 2026-11-27 21:15 | P0 | 窗口骨架 + 中文标题 + GL 上下文；`src/main.cpp`、`CMakeLists.txt` | 0 error / 0 warning；GL 3.3.0 Core / AMD Radeon 610M / GLSL 4.60；截图 `docs/shots/p0_window.png` |
| 2 | 2026-11-27 22:10 | P1 | `math3d.h`（Vec3/Mat4）、`shader.h/.cpp`、`basic.vert/frag`、立方体 VAO/VBO + MVP | 0 error / 0 warning；立方体透视与三面明暗正确 |
| 3 | 2026-11-27 22:40 | P1 | `obj_loader.h/.cpp`（v/vt/vn/f + 扇形三角化）、main 改为加载 OBJ + 包围球自动缩放 | 0 error / 0 warning；`cube.obj` 解析出 6 顶点（该文件是 2 三角形的平面，数量正确） |
| 4 | 2026-11-27 23:20 | P1–P3 | `shaders/lit.vert/lit.frag`（Blinn-Phong）、棋盘格纹理、交互键位、`glReadPixels` 自动截图 | 0 error / 0 warning；chair.obj 45,660 顶点；截图 `docs/shots/p2_lit.png` 可见棋盘格与光照 |
| 5 | 2026-11-27 21:49 | P4–P7 | 场景扩到 15 实例（house/police-car/table/chair/steve/tree/野餐垫）、MTL 材质分段（红瓦/粉墙/棕干/绿叶/警灯）、JPG→PPM 贴图、草地噪声、fbm 云、相机与光照调参、报告 14 页 PDF、重新打包 | 0 error / 0 warning；截图 `docs/shots/p2_scene.png`；模型与贴图来源记录 `docs/models.md` |

---

## 4. 未决事项

1. **模型选型**：当前 OBJ 来自 `My-CG-Project/texture/`（无 LICENSE，授权未落实），
   已在 `docs/models.md` 记录来源、SHA-256 与替换建议；公开发布前须换 CC0/CC-BY 模型。
2. **组队**：课程要求 2~3 人，报告需"每人不同"——本台账只负责技术产物，
   人员分工与报告署名由用户自己确定。
3. **答辩**：留到最后阶段准备演示脚本（3 个动作）。
