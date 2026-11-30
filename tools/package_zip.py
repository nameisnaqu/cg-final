"""打包交付 zip（不含 build 目录与临时文件）。

用法（项目根）：
    python tools/package_zip.py

输出：E:/CodexWorkspace/图形学项目/图形学大作业_三维渲染系统.zip
"""

import sys
import zipfile
from pathlib import Path

sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parent.parent
ZIP = ROOT.parent / "图形学大作业_三维渲染系统.zip"
TOP = "图形学大作业_三维渲染系统/"

INCLUDE_DIRS = ["src", "include", "shaders", "tools", "assets"]
INCLUDE_FILES = ["CMakeLists.txt", "Makefile", "README.md", "TASK.md", "PROGRESS.md",
                 "HANDOFF.md", "AI_COLLAB.md"]
DOCS_FILES = ["docs/课程报告.md", "docs/课程报告.docx", "docs/课程报告.pdf",
              "docs/models.md", "docs/答辩演示.md", "docs/答辩演示.pptx",
              "docs/答辩演示.pdf"]


def main() -> int:
    files = []
    for name in INCLUDE_FILES:
        path = ROOT / name
        if path.is_file():
            files.append(path)
    for directory in INCLUDE_DIRS:
        for path in sorted((ROOT / directory).rglob("*")):
            if path.is_file():
                files.append(path)
    for name in DOCS_FILES:
        path = ROOT / name
        if path.is_file():
            files.append(path)
    for path in sorted((ROOT / "docs" / "shots").glob("*.png")):
        files.append(path)

    if ZIP.exists():
        ZIP.unlink()
    with zipfile.ZipFile(ZIP, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for path in files:
            zf.write(path, TOP + path.relative_to(ROOT).as_posix())

    with zipfile.ZipFile(ZIP) as zf:
        names = zf.namelist()
        print(f"已生成 {ZIP}")
        print(f"文件数 {len(names)}，大小 {ZIP.stat().st_size / 1048576:.2f} MB，"
              f"CRC {'通过' if zf.testzip() is None else '失败'}")
        print(f"包含报告 PDF：{any(n.endswith('docs/课程报告.pdf') for n in names)}")
        print(f"包含答辩 PPT：{any(n.endswith('docs/答辩演示.pptx') for n in names)}")
        print(f"截图 {sum(1 for n in names if '/docs/shots/' in n)} 张，"
              f"贴图 {sum(1 for n in names if n.endswith('.ppm'))} 张")
    return 0


if __name__ == "__main__":
    sys.exit(main())
