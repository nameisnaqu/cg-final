"""用 LibreOffice Kit CLI 把 Office 文件转成 PDF。

为什么单独一个脚本：CLI 遇到已存在的输出文件会报 EEXIST，需要先删除；
放在 Python 里还能避免 Makefile 中直接处理中文路径与带空格的绝对路径。

用法：
    python tools/export_pdf.py docs/课程报告.docx docs/课程报告.pdf
"""

import os
import subprocess
import sys
from pathlib import Path

sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_NODE = r"D:\新建文件夹 (3)\resources\runtime\primary-runtime\dependencies\node\bin\node.exe"
DEFAULT_CLI = (r"D:\新建文件夹 (3)\resources\app.asar.unpacked\dsh\node_modules"
               r"\@deepseek-ai\libreoffice-kit\lib\cli.js")


def main() -> int:
    if len(sys.argv) != 3:
        print("用法: python tools/export_pdf.py <input.docx|pptx> <output.pdf>", file=sys.stderr)
        return 2
    source = (ROOT / sys.argv[1]).resolve() if not Path(sys.argv[1]).is_absolute() else Path(sys.argv[1])
    target = (ROOT / sys.argv[2]).resolve() if not Path(sys.argv[2]).is_absolute() else Path(sys.argv[2])
    if not source.is_file():
        print(f"输入不存在: {source}", file=sys.stderr)
        return 1
    if target.exists():
        target.unlink()

    node = os.environ.get("DSH_NODE", DEFAULT_NODE)
    cli = os.environ.get("DSH_LO_CLI", DEFAULT_CLI)
    result = subprocess.run([node, cli, "convert", "--input", str(source),
                             "--output", str(target)],
                            capture_output=True, text=True, encoding="utf-8",
                            errors="replace", timeout=300)
    if result.returncode != 0 or not target.is_file():
        print(f"转换失败: {result.stdout} {result.stderr}", file=sys.stderr)
        return 1
    if target.read_bytes()[:5] != b"%PDF-":
        print("输出不是有效 PDF", file=sys.stderr)
        return 1
    print(f"已生成 {target}（{target.stat().st_size} B）")
    return 0


if __name__ == "__main__":
    sys.exit(main())
