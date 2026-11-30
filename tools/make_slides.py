"""生成答辩用 PPTX（16:9），内容与 docs/课程报告.md 对齐。

用法：python tools/make_slides.py
输出：docs/答辩演示.pptx
"""

import sys
from pathlib import Path

from pptx import Presentation
from pptx.dml.color import RGBColor
from pptx.enum.text import PP_ALIGN, MSO_ANCHOR
from pptx.util import Inches, Pt

sys.stdout.reconfigure(encoding="utf-8", errors="replace")

PROJECT = Path(__file__).resolve().parent.parent
DOCS = PROJECT / "docs"
SHOTS = DOCS / "shots"

NAVY = RGBColor(0x1B, 0x33, 0x55)
ACCENT = RGBColor(0xB0, 0x3A, 0x2E)
GREY = RGBColor(0x44, 0x4A, 0x52)
WHITE = RGBColor(0xFF, 0xFF, 0xFF)
LIGHT = RGBColor(0xF2, 0xF5, 0xF8)

prs = Presentation()
prs.slide_width = Inches(13.333)
prs.slide_height = Inches(7.5)
BLANK = prs.slide_layouts[6]


def set_font(run, size, bold=False, color=GREY):
    run.font.size = Pt(size)
    run.font.bold = bold
    run.font.color.rgb = color
    run.font.name = "Microsoft YaHei"


def new_slide():
    slide = prs.slides.add_slide(BLANK)
    background = slide.background
    background.fill.solid()
    background.fill.fore_color.rgb = WHITE
    return slide


def add_bar(slide):
    bar = slide.shapes.add_shape(1, 0, 0, prs.slide_width, Inches(0.12))
    bar.fill.solid()
    bar.fill.fore_color.rgb = NAVY
    bar.line.fill.background()


def add_title(slide, title, subtitle=""):
    add_bar(slide)
    box = slide.shapes.add_textbox(Inches(0.65), Inches(0.3), Inches(12.0), Inches(0.8))
    tf = box.text_frame
    tf.word_wrap = True
    p = tf.paragraphs[0]
    run = p.add_run()
    run.text = title
    set_font(run, 28, True, NAVY)
    if subtitle:
        box2 = slide.shapes.add_textbox(Inches(0.68), Inches(1.02), Inches(12.0), Inches(0.4))
        tf2 = box2.text_frame
        p2 = tf2.paragraphs[0]
        run2 = p2.add_run()
        run2.text = subtitle
        set_font(run2, 14, False, ACCENT)


def add_bullets(slide, items, left=0.8, top=1.5, width=6.0, height=5.4, size=18):
    box = slide.shapes.add_textbox(Inches(left), Inches(top), Inches(width), Inches(height))
    tf = box.text_frame
    tf.word_wrap = True
    first = True
    for item in items:
        p = tf.paragraphs[0] if first else tf.add_paragraph()
        first = False
        p.space_after = Pt(8)
        run = p.add_run()
        run.text = "• " + item
        set_font(run, size, False, GREY)


def add_picture_fit(slide, path, left, top, width):
    if not path.exists():
        return
    pic = slide.shapes.add_picture(str(path), Inches(left), Inches(top), width=Inches(width))
    return pic


def add_note(slide, text, left=0.8, top=6.55, width=11.8, size=12):
    box = slide.shapes.add_textbox(Inches(left), Inches(top), Inches(width), Inches(0.5))
    tf = box.text_frame
    p = tf.paragraphs[0]
    run = p.add_run()
    run.text = text
    set_font(run, size, False, RGBColor(0x77, 0x7D, 0x86))


# ---------------------------------------------------------------- 1 封面
slide = new_slide()
band = slide.shapes.add_shape(1, 0, Inches(2.35), prs.slide_width, Inches(3.0))
band.fill.solid()
band.fill.fore_color.rgb = NAVY
band.line.fill.background()
box = slide.shapes.add_textbox(Inches(0.9), Inches(2.55), Inches(11.5), Inches(1.0))
p = box.text_frame.paragraphs[0]
run = p.add_run()
run.text = "可交互三维图形渲染系统"
set_font(run, 40, True, WHITE)
box = slide.shapes.add_textbox(Inches(0.95), Inches(3.6), Inches(11.5), Inches(1.2))
p = box.text_frame.paragraphs[0]
run = p.add_run()
run.text = "计算机图形学课程项目 · 答辩演示"
set_font(run, 24, False, RGBColor(0xD9, 0xE2, 0xEC))
box = slide.shapes.add_textbox(Inches(0.95), Inches(5.7), Inches(11.5), Inches(1.2))
tf = box.text_frame
for text in ("组员：________  ________  ________", "班级：________    学号：________",
             "2026 年 11 月"):
    p = tf.paragraphs[0] if text.startswith("组员") else tf.add_paragraph()
    run = p.add_run()
    run.text = text
    set_font(run, 16, False, GREY)
add_picture_fit(slide, SHOTS / "p2_scene.png", 8.7, 0.35, 4.2)

# ---------------------------------------------------------------- 2 项目概览
slide = new_slide()
add_title(slide, "项目概览", "一个可交互的乡村庭院场景，15 个实例 / 4 类物体")
add_picture_fit(slide, SHOTS / "p2_scene.png", 0.55, 1.35, 7.6)
add_bullets(slide, [
    "建筑：红瓦乡村小屋（9 个 MTL 材质）",
    "交通：黑白警车（12 个材质 + 9 张贴图）",
    "家具：木桌 + 3 把木椅 + 野餐垫",
    "植物：6 棵树（棕干 / 绿叶双材质）",
    "人物：Minecraft Steve（皮肤贴图）",
    "渲染：Blinn-Phong + 阴影映射 + 程序云",
], left=8.45, top=1.5, width=4.4, size=16)

# ---------------------------------------------------------------- 3 要求对照
slide = new_slide()
add_title(slide, "课程要求逐条对照", "第 8 讲 p2 大作业基本要求")
rows = [
    ("课程要求", "本项目的实现"),
    ("基于公开几何模型", "自写 OBJ/MTL 解析，加载 7 种模型、15 个实例"),
    ("几何变换", "MVP 矩阵 + 包围球归一化 + 包围盒贴地"),
    ("光照明模型", "Blinn-Phong：环境光 + 点光 + 方向补光 + 阴影"),
    ("纹理映射", "程序草地/棋盘格 + 10 张 MTL map_Kd 贴图"),
    ("可交互三维系统", "轨道相机 + 8 个按键 + 3 视角预设 + 自动环绕"),
    ("直观呈现算法效果", "线框/纹理/阴影/光照实时开关，FPS HUD"),
]
table = slide.shapes.add_table(len(rows), 2, Inches(0.7), Inches(1.55), Inches(12.0), Inches(4.6)).table
table.columns[0].width = Inches(3.3)
table.columns[1].width = Inches(8.7)
for r, (left_text, right_text) in enumerate(rows):
    for c, text in enumerate((left_text, right_text)):
        cell = table.cell(r, c)
        cell.text = text
        cell.vertical_anchor = MSO_ANCHOR.MIDDLE
        p = cell.text_frame.paragraphs[0]
        for run in p.runs:
            set_font(run, 15 if r > 0 else 16, bold=(r == 0), color=WHITE if r == 0 else GREY)
        cell.fill.solid()
        cell.fill.fore_color.rgb = NAVY if r == 0 else (LIGHT if r % 2 == 0 else WHITE)
add_note(slide, "来源：2026 秋计算机图形学第 8 讲《课程大作业》p2；第 1 讲 p31 成绩评定")

# ---------------------------------------------------------------- 4 架构
slide = new_slide()
add_title(slide, "系统架构", "自写解析 + 自写矩阵 + 三组 GLSL，零新增依赖")
add_bullets(slide, [
    "main.cpp：场景装配、渲染循环、交互、截图",
    "obj_loader：OBJ 的 v/vt/vn/f + MTL 的 Kd/map_Kd",
    "shader：GLSL 编译链接与 uniform 封装",
    "math3d：列主序 Mat4 / Vec3（透视、lookAt、变换）",
], left=0.75, top=1.5, width=6.2, size=17)
add_bullets(slide, [
    "lit.vert/frag：材质 + 纹理 + 阴影 + Blinn-Phong",
    "depth.vert/frag：1024² 阴影深度图",
    "sky.vert/frag：渐变 + 4 层 fbm 积云",
    "渲染顺序：阴影 Pass → 天空 → 15 个实例 → HUD",
], left=7.0, top=1.5, width=5.7, size=17)
add_picture_fit(slide, SHOTS / "p3_wireframe.png", 0.75, 4.3, 11.8)

# ---------------------------------------------------------------- 5 几何变换
slide = new_slide()
add_title(slide, "几何变换与自动归一化", "模型空间 → 世界 → 相机 → 裁剪")
add_bullets(slide, [
    "p_clip = P · V · M · p_model（列主序，直接传 GL_FALSE）",
    "透视：fov=45°，近 0.1，远 200，aspect 自适应窗口",
    "lookAt：eye / center / up 构造正交基",
    "M = T(pos) · Ry(θ) · S(s) · T(0, bottom) · S(1/r) · T(-c)",
    "包围球归一化吸收 tree(8210) 与 car(1.4) 的尺度差",
    "bottom = -(min_y - c.y)/r：实例 y=0 时底部贴地",
], left=0.8, top=1.55, width=6.4, size=17)
add_picture_fit(slide, SHOTS / "p3_altview.png", 7.2, 1.6, 5.55)
add_note(slide, "右图：方位角 210° 的背面视角，验证模型是完整三维网格、底部贴地")

# ---------------------------------------------------------------- 6 光照与阴影
slide = new_slide()
add_title(slide, "光照明模型与阴影", "Blinn-Phong + Shadow Mapping")
add_bullets(slide, [
    "环境光：0.30 × albedo",
    "漫反射：albedo × N·L × shadow × 0.85",
    "镜面：N·H 半程向量，shininess=64，强度 0.45",
    "方向光补光：(0.20, 0.24, 0.32) × N·L2",
    "Gamma：pow(color, 1/1.8)",
    "阴影：1024² 深度图，阴影区保留 35% 直接光",
], left=0.8, top=1.55, width=6.2, size=17)
add_picture_fit(slide, SHOTS / "p3_no_shadow.png", 7.1, 1.6, 5.6)
add_note(slide, "右图：关闭阴影后的同一帧，物体与地面的接触感明显变弱")

# ---------------------------------------------------------------- 7 纹理
slide = new_slide()
add_title(slide, "纹理映射：程序纹理 + MTL 贴图", "两种程序纹理 + 10 张外部贴图")
add_bullets(slide, [
    "草地：两层确定性哈希噪声 + mipmap，近看颗粒、远看均匀",
    "棋盘格：256×256，用于野餐垫（uv_scale=0.6）",
    "MTL：读 Kd 与 map_Kd，按 usemtl 合并 SubMesh",
    "贴图：JPG/PNG 构建期转 P6 PPM，运行时零解码依赖",
    "缓存：LoadMaterialTexture 按文件名复用 GL 纹理",
    "UV 兜底：缺失时用 xz 平面投影",
], left=0.8, top=1.55, width=6.2, size=17)
add_picture_fit(slide, SHOTS / "p3_no_texture.png", 7.1, 1.6, 5.6)
add_note(slide, "右图：关闭纹理后的 Kd 纯色，可与左侧贴图效果对比")

# ---------------------------------------------------------------- 8 材质
slide = new_slide()
add_title(slide, "材质分段：让白模变成真实物体", "房子 9 段 / 警车 12 段 / 树 2 段")
add_picture_fit(slide, SHOTS / "p3_view3.png", 0.7, 1.55, 8.0)
add_bullets(slide, [
    "房子：tile 红瓦、walls 粉墙、window 深色窗",
    "警车：车身涂装 + 黑色轮胎 + 红色警灯",
    "树：BROWN_FABRIC 树干 + GREEN_VINES 树叶",
    "椅子：Wood1 木纹贴图",
    "人物：Steve.png 皮肤（UV 上下翻转）",
], left=9.0, top=1.7, width=3.9, size=16)

# ---------------------------------------------------------------- 9 双视角
slide = new_slide()
add_title(slide, "双视角：第三人称跟随 + 固定上帝视角", "按 V 切换；WASD 行走，相机跟着角色走")
add_picture_fit(slide, SHOTS / "p3_third_person.png", 0.45, 1.5, 6.2)
add_picture_fit(slide, SHOTS / "p3_third_walk.png", 6.75, 1.5, 6.2)
add_note(slide, "左：第三人称起始位置（相机在角色背后 9 单位）      右：按住 W 两秒后，角色前移 10 单位、相机同步跟随",
         top=4.95, size=13)
add_bullets(slide, [
    "第三人称：WASD 相对相机方向移动，角色自动转身，相机在背后跟随",
    "鼠标拖拽绕角色环绕、滚轮调距离，移动按 dt 积分（与帧率无关）",
    "上帝视角：轨道相机 + 1/2/3 预设 + 空格自动环绕，适合讲解全局",
], left=0.7, top=5.35, width=12.0, size=14)

# ---------------------------------------------------------------- 10 交互
slide = new_slide()
add_title(slide, "交互与答辩演示", "双视角 + 轨道相机 + 快捷键")
rows = [
    ("操作", "效果"),
    ("V", "第三人称跟随 / 固定上帝视角切换"),
    ("W A S D", "第三人称行走（相对相机，角色自动转身）"),
    ("鼠标左键拖拽", "上帝视角旋转 / 第三人称绕角色环绕"),
    ("滚轮", "上帝视角缩放 / 第三人称调整跟随距离"),
    ("1 / 2 / 3", "上帝视角预设：全景 / 庭院 / 房屋正面"),
    ("空格", "自动环绕（仅上帝视角）"),
    ("W / L / T / P", "线框 / 光照 / 纹理 / 阴影开关（W 在第三人称下用于走路）"),
    ("左下角 HUD", "当前视角 + 实时 FPS + 物体数 + 操作提示"),
]
table = slide.shapes.add_table(len(rows), 2, Inches(0.7), Inches(1.5), Inches(12.0), Inches(5.2)).table
table.columns[0].width = Inches(3.3)
table.columns[1].width = Inches(8.7)
for r, (a, b) in enumerate(rows):
    for c, text in enumerate((a, b)):
        cell = table.cell(r, c)
        cell.text = text
        cell.vertical_anchor = MSO_ANCHOR.MIDDLE
        for run in cell.text_frame.paragraphs[0].runs:
            set_font(run, 14 if r > 0 else 17, bold=(r == 0), color=WHITE if r == 0 else GREY)
        cell.fill.solid()
        cell.fill.fore_color.rgb = NAVY if r == 0 else (LIGHT if r % 2 == 0 else WHITE)

# ---------------------------------------------------------------- 10 效果对比
slide = new_slide()
add_title(slide, "运行效果：同一帧的四种模式", "实体 / 线框 / 关纹理 / 关阴影")
add_picture_fit(slide, SHOTS / "p2_scene.png", 0.45, 1.5, 6.2)
add_picture_fit(slide, SHOTS / "p3_wireframe.png", 6.75, 1.5, 6.2)
add_picture_fit(slide, SHOTS / "p3_no_texture.png", 0.45, 4.4, 6.2)
add_picture_fit(slide, SHOTS / "p3_no_shadow.png", 6.75, 4.4, 6.2)

# ---------------------------------------------------------------- 11 对比 My-CG
slide = new_slide()
add_title(slide, "与参考项目 My-CG-Project 的对比", "只参考架构思路，代码与渲染管线全部自写")
rows = [
    ("维度", "My-CG-Project", "本项目"),
    ("场景", "房子/车/机器人/桌椅树/天空盒", "15 实例：房子/警车/桌椅/Steve/6 树/野餐垫"),
    ("材质", "固定管线贴图", "MTL 的 Kd 分段 + 10 张 map_Kd 贴图"),
    ("光照", "简单光照 + 平面阴影", "Blinn-Phong + 1024² 阴影映射 + 方向补光"),
    ("天空", "6 面天空盒", "程序化 fbm 积云（零贴图）"),
    ("交互", "三视角 + 键位", "轨道相机 + 8 键 + 3 视角 + 自动环绕 + FPS HUD"),
    ("工程", "—", "0 warning、PPM 截图、报告 16 页、答辩 PPT"),
]
table = slide.shapes.add_table(len(rows), 3, Inches(0.55), Inches(1.5), Inches(12.2), Inches(4.6)).table
table.columns[0].width = Inches(1.8)
table.columns[1].width = Inches(4.6)
table.columns[2].width = Inches(5.8)
for r, row in enumerate(rows):
    for c, text in enumerate(row):
        cell = table.cell(r, c)
        cell.text = text
        cell.vertical_anchor = MSO_ANCHOR.MIDDLE
        for run in cell.text_frame.paragraphs[0].runs:
            set_font(run, 14 if r > 0 else 16, bold=(r == 0), color=WHITE if r == 0 else GREY)
        cell.fill.solid()
        cell.fill.fore_color.rgb = NAVY if r == 0 else (LIGHT if r % 2 == 0 else WHITE)
add_note(slide, "注：My-CG 为他人课程作业，仅对比功能，未复制其任何代码")

# ---------------------------------------------------------------- 12 问题
slide = new_slide()
add_title(slide, "工程问题与解决", "答辩可展开的 5 个真实 bug")
add_bullets(slide, [
    "vector<Mesh> 扩容导致 Mesh* 悬空 → unique_ptr",
    "u_uv_scale 用 SetFloat 设 vec2 → 新增 SetVec2",
    "归一化后底部在 y=-1 → bottom_offset 贴地",
    "SubMesh 区间按面数累计 → 模型只画出一部分",
    "Steve 皮肤上下颠倒 → flip_v 参数翻转 UV",
], left=0.8, top=1.55, width=7.0, size=18)
add_bullets(slide, [
    "GLSL 330 的 const 不能用 normalize()",
    "阴影因子 0.55 太亮 → 0.35 + 提高环境光",
    "构图空旷 → 相机 20→12.5，分层布置",
], left=8.0, top=1.55, width=4.8, size=18)

# ---------------------------------------------------------------- 13 性能
slide = new_slide()
add_title(slide, "性能数据", "AMD Radeon 610M 集显 / OpenGL 3.3 / 1280×720")
rows = [
    ("指标", "数值"),
    ("唯一网格顶点", "556,578（房子 41.4 万 + 桌椅 11 万）"),
    ("单帧绘制顶点", "668,424（15 个实例）"),
    ("材质分段", "房子 9 / 警车 12 / 树 2 / 椅 1 / 人物 1"),
    ("纹理", "10 张 PPM，最大 256×256"),
    ("阴影图", "1024×1024"),
    ("编译警告", "0（MSVC /W4）"),
    ("交互帧率", "HUD 实时显示（集显 60 FPS 上限）"),
]
table = slide.shapes.add_table(len(rows), 2, Inches(0.8), Inches(1.55), Inches(11.6), Inches(4.5)).table
table.columns[0].width = Inches(3.0)
table.columns[1].width = Inches(8.6)
for r, (a, b) in enumerate(rows):
    for c, text in enumerate((a, b)):
        cell = table.cell(r, c)
        cell.text = text
        cell.vertical_anchor = MSO_ANCHOR.MIDDLE
        for run in cell.text_frame.paragraphs[0].runs:
            set_font(run, 16 if r > 0 else 17, bold=(r == 0), color=WHITE if r == 0 else GREY)
        cell.fill.solid()
        cell.fill.fore_color.rgb = NAVY if r == 0 else (LIGHT if r % 2 == 0 else WHITE)

# ---------------------------------------------------------------- 14 局限与 Q&A
slide = new_slide()
add_title(slide, "局限与改进方向", "如实说明，不回避")
add_bullets(slide, [
    "模型/贴图来源无 LICENSE，公开发布前需替换为 CC0/CC-BY",
    "房子与树只有 Kd 纯色（其 MTL 无 map_Kd）",
    "仅点光源投射阴影，无 PBR / MSAA 之外的抗锯齿",
    "未做动画与物理；场景为静态摆放",
], left=0.85, top=1.6, width=7.2, size=18)
add_bullets(slide, [
    "可加：级联阴影、PBR 贴图、骨骼动画",
    "可加：后处理泛光、色调映射",
    "可加：模型热加载与场景编辑",
], left=8.2, top=1.6, width=4.6, size=18)
box = slide.shapes.add_textbox(Inches(0.85), Inches(5.4), Inches(11.5), Inches(1.0))
p = box.text_frame.paragraphs[0]
run = p.add_run()
run.text = "谢谢老师，请提问！"
set_font(run, 32, True, ACCENT)

out = DOCS / "答辩演示.pptx"
prs.save(str(out))
print("saved", out, out.stat().st_size, "slides:", len(prs.slides))
