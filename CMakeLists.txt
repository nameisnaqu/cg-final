# CMakeLists.txt
# 计算机图形学大作业 · 可交互三维渲染系统
#
# 依赖策略：零新增依赖。窗口与输入用 freeglut，OpenGL 函数加载用 GLEW，
# 二者均来自本机 vcpkg（D:\soft_wares4\vcpkg_）；数学与 OBJ 解析自行实现。
#
# 构建（注意必须用 CMake 4.4.3，系统 4.1.0 会崩）：
#   cmake -S . -B build -G "Visual Studio 17 2022" -A x64 ^
#         -DCMAKE_TOOLCHAIN_FILE=D:/soft_wares4/vcpkg_/scripts/buildsystems/vcpkg.cmake
#   cmake --build build --config Release

cmake_minimum_required(VERSION 3.16)
project(cgfinal LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(GLEW REQUIRED)
find_package(GLUT REQUIRED)
find_package(OpenGL REQUIRED)

add_executable(cgfinal
    src/main.cpp
    src/obj_loader.cpp
    src/shader.cpp
)

target_include_directories(cgfinal PRIVATE include)

target_link_libraries(cgfinal PRIVATE
    GLEW::GLEW
    GLUT::GLUT
    OpenGL::GL
)

# 着色器与资源是运行时按相对路径读取的，构建后把它们拷到可执行文件旁边，
# 这样从 build/Release 目录直接运行也能找到（减少"必须在项目根目录启动"的约束）。
add_custom_command(TARGET cgfinal POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/shaders
            $<TARGET_FILE_DIR:cgfinal>/shaders
    COMMENT "复制 shaders/ 到输出目录"
)
