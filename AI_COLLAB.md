# AI 协作记录 · 图形学大作业（A 方案）

> 按 PROJECT_RULES 的要求记录每个逻辑改动单元：时间、改动、关键文件、测试结果、后续状态。

---

## 2026-11-27 · P0 环境与骨架

### 背景与决策

原计划技术栈为 GLFW + GLAD + GLM + assimp（vcpkg 安装）。实际执行时发现：

- 代理 `127.0.0.1:7899` 已关闭（端口拒绝连接）；
- vcpkg 内置 curl 直连 GitHub 报 `CRYPT_E_NO_REVOCATION_CHECK`（证书吊销检查失败）；
- 14 个依赖包无法自动下载。

**决策**：改为**零新增依赖**——窗口用已装的 freeglut，函数加载用已装的 GLEW，
数学与 OBJ 解析自行实现。理由：不依赖网络、代码全自写（答辩可解释）、
且 freeglut 能创建 3.3 core 上下文。

### 改动

| 文件 | 说明 |
|---|---|
| `TASK.md` | §3 技术栈改为 freeglut + GLEW + 自写数学/OBJ；补充放弃 GLFW 的实测原因 |
| `PROGRESS.md` | 环境事实表更新；P0 标 ✅ |
| `CMakeLists.txt` | 新建：C++17、`/W4 /permissive- /utf-8`、链接 GLEW/GLUT/OpenGL |
| `src/main.cpp` | 新建：freeglut 3.3 core 上下文、GLEW 初始化、清屏、ESC 退出、打印 GL 信息 |

### 踩到的两个坑

1. **窗口标题乱码**：`glutCreateWindow` 按 ANSI 代码页解释 `char*`，直接传 UTF-8 中文
   变成"璁＄畻鏈?；且 `glutGetWindow()` 返回的是内部索引不是 HWND，
   `SetWindowTextW` 静默失败。最终用 `FindWindowW` 按 ASCII 标题找到真实 HWND 再改中文。
2. **stdout 丢失**：`std::cout << '\n'` 不刷新，程序被外部 terminate 时缓冲区丢失，
   自动化验证拿不到 GL 版本。改为 `std::endl`。

### 验证结果

- 构建：**0 error / 0 warning**（MSVC 19.44，`/W4`）
- 窗口：1280×720，标题「计算机图形学大作业 - OpenGL 3.3」
- 上下文：`OpenGL 3.3.0 Core Profile`，`AMD Radeon(TM) 610M`，`GLSL 4.60`
- 截图：`docs/shots/p0_window.png`（1280×720，149 KB）

### 后续状态

- P1 待做：先用程序生成的立方体验证 MVP 与深度测试，再接入自写 OBJ 解析。
- 模型选型未定：若网络恢复，优先 Khronos glTF-Sample-Models；否则用 Free3D 的 .obj。
