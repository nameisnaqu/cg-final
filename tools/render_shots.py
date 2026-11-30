"""批量生成 docs/shots 下的运行截图（PPM → PNG）。

用法（项目根）：
    python tools/render_shots.py

前置：已构建 build/Release/cgfinal.exe；程序必须在项目根运行，
因为 shaders/ 与 assets/ 是相对路径。
"""

import subprocess
import sys
from pathlib import Path

from PIL import Image

sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parent.parent
SHOTS = ROOT / "docs" / "shots"
EXE = ROOT / "build" / "Release" / "cgfinal.exe"

# (文件名, 额外参数)
JOBS = [
    ("p2_scene", []),
    ("p3_third_person", ["--third-person"]),
    ("p3_third_walk", ["--third-person", "--demo-walk"]),
    ("p3_wireframe", ["--wireframe"]),
    ("p3_no_texture", ["--no-texture"]),
    ("p3_no_shadow", ["--no-shadow"]),
    ("p3_altview", ["--azimuth", "210", "--elevation", "12", "--distance", "13"]),
    ("p3_view2", ["--azimuth", "0", "--elevation", "8", "--distance", "10"]),
    ("p3_view3", ["--azimuth", "-32", "--elevation", "13", "--distance", "10"]),
]


def main() -> int:
    if not EXE.is_file():
        print(f"找不到可执行文件：{EXE}\n请先运行 make build", file=sys.stderr)
        return 1
    SHOTS.mkdir(parents=True, exist_ok=True)
    for name, extra in JOBS:
        ppm = SHOTS / f"{name}.ppm"
        result = subprocess.run([str(EXE), "--shot", str(ppm), *extra],
                                cwd=str(ROOT), capture_output=True, text=True,
                                encoding="utf-8", errors="replace", timeout=180)
        if result.returncode != 0 or not ppm.is_file():
            print(f"[失败] {name}: {result.stderr}", file=sys.stderr)
            return 1
        png = ppm.with_suffix(".png")
        Image.open(ppm).save(png)
        ppm.unlink()
        print(f"  {png.relative_to(ROOT)}  {png.stat().st_size} B")
    print(f"共 {len(JOBS)} 张截图，已写入 {SHOTS.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
