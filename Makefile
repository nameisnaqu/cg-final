# Makefile · 计算机图形学大作业（可交互三维渲染系统）
#
# 在项目根运行（Windows + GNU make：Cygwin / MSYS2 / Git Bash 自带）：
#   make            构建 Release（默认目标）
#   make run        构建并运行
#   make shot       构建 + 生成 docs/shots 下 9 张截图（PPM → PNG）
#   make report     报告 Markdown → DOCX → PDF
#   make slides     答辩 PPTX → PDF
#   make zip        打包交付 zip
#   make clean      删除 build 目录（慎用）
#
# 可用变量覆盖本机工具路径：
#   make CMAKE="C:/path/to/cmake.exe" build
#
# 注意：系统 CMake 4.1.0 在 VS 生成器下会以 0xC0000409 崩溃，
# 默认使用 vcpkg 自带的 4.4.3；换机器时请改 CMAKE 变量。

CMAKE  ?= D:/soft_wares4/vcpkg_/downloads/tools/cmake-4.4.3-windows/cmake-4.4.3-windows-x86_64/bin/cmake.exe
NODE   ?= D:/新建文件夹 (3)/resources/runtime/primary-runtime/dependencies/node/bin/node.exe
LO_CLI ?= D:/新建文件夹 (3)/resources/app.asar.unpacked/dsh/node_modules/@deepseek-ai/libreoffice-kit/lib/cli.js
PYTHON ?= python

BUILD_DIR ?= build
CONFIG    ?= Release
EXE       := $(BUILD_DIR)/$(CONFIG)/cgfinal.exe

.PHONY: all build configure run shot report slides zip clean help

all: build

help:
	@echo "make build    构建 $(CONFIG)"
	@echo "make run      构建并运行（必须在项目根）"
	@echo "make shot     构建 + 生成 docs/shots 截图"
	@echo "make report   报告 md -> docx -> pdf"
	@echo "make slides   答辩 pptx -> pdf"
	@echo "make zip      打包交付 zip"
	@echo "make clean    删除 build 目录"

$(BUILD_DIR)/CMakeCache.txt:
	"$(CMAKE)" -S . -B $(BUILD_DIR) -G "Visual Studio 17 2022" -A x64 \
		-DCMAKE_TOOLCHAIN_FILE=D:/soft_wares4/vcpkg_/scripts/buildsystems/vcpkg.cmake

configure: $(BUILD_DIR)/CMakeCache.txt

build: $(BUILD_DIR)/CMakeCache.txt
	"$(CMAKE)" --build $(BUILD_DIR) --config $(CONFIG) --parallel 8

run: build
	./$(EXE)

shot: build
	"$(PYTHON)" tools/render_shots.py

report:
	"$(PYTHON)" tools/md_to_docx.py
	"$(PYTHON)" tools/export_pdf.py docs/课程报告.docx docs/课程报告.pdf

slides:
	"$(PYTHON)" tools/make_slides.py
	"$(PYTHON)" tools/export_pdf.py docs/答辩演示.pptx docs/答辩演示.pdf

zip:
	"$(PYTHON)" tools/package_zip.py

clean:
	rm -rf $(BUILD_DIR)
