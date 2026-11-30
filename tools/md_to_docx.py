"""把 docs/课程报告.md 转换为排版好的 DOCX，供 LibreOffice 导出 PDF。

为什么需要这个工具：报告源文件用 Markdown 维护（便于多轮修订与 diff），
而课程要求提交 PDF；DOCX 是 LibreOffice Kit 能高质量转 PDF 的中间格式。

v2 修复（渲染检查发现）：
  1. 表格第二行是 Markdown 分隔行 `|---|`，必须跳过，否则会渲染成一整行 "---"；
  2. 表格单元格要复用富文本解析，否则 `反引号` 会原样出现在 PDF 里；
  3. 有序列表不能依赖 Word 的自动编号（跨列表会累加成 3.、4.），改为手动编号；
  4. 段落内的软换行要合并成一个段落，不能每行一段。

用法：
    <bundled-python> tools/md_to_docx.py

依赖：python-docx（仅报告生成使用，项目本体仍零依赖）。
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

from docx import Document
from docx.enum.table import WD_TABLE_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_LINE_SPACING
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Pt, RGBColor

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

PROJECT = Path(__file__).resolve().parent.parent
SOURCE = PROJECT / "docs" / "课程报告.md"
TARGET = PROJECT / "docs" / "课程报告.docx"

BODY_EAST_ASIA = "宋体"
BODY_LATIN = "Times New Roman"
HEADING_EAST_ASIA = "黑体"
CODE_FONT = "Courier New"

FONT_SIZE_BODY = Pt(10.5)
FONT_SIZE_TABLE = Pt(9)

INLINE_PATTERN = re.compile(r"(\*\*.+?\*\*|`[^`]+?`|\*[^*\n]+?\*)")


def set_run_font(run, size=None, bold=None, east_asia=BODY_EAST_ASIA,
                 latin=BODY_LATIN, color=None):
    """同时设置西文与中文字体，否则中文会回退到默认字体。"""
    run.font.name = latin
    rpr = run._element.get_or_add_rPr()
    rfonts = rpr.find(qn("w:rFonts"))
    if rfonts is None:
        rfonts = rpr.makeelement(qn("w:rFonts"), {})
        rpr.append(rfonts)
    rfonts.set(qn("w:ascii"), latin)
    rfonts.set(qn("w:hAnsi"), latin)
    rfonts.set(qn("w:eastAsia"), east_asia)
    if size is not None:
        run.font.size = size
    if bold is not None:
        run.font.bold = bold
    if color is not None:
        run.font.color.rgb = color


def add_rich_text(paragraph, text, size=FONT_SIZE_BODY):
    """处理 **粗体**、`行内代码` 与硬换行（\\n，来自 Markdown 行尾两空格）。"""
    for line_index, line in enumerate(text.split("\n")):
        if line_index > 0:
            paragraph.add_run().add_break()
        for token in INLINE_PATTERN.split(line):
            if not token:
                continue
            if token.startswith("**") and token.endswith("**") and len(token) > 4:
                run = paragraph.add_run(token[2:-2])
                set_run_font(run, size=size, bold=True)
            elif token.startswith("`") and token.endswith("`") and len(token) > 2:
                run = paragraph.add_run(token[1:-1])
                set_run_font(run, size=Pt(max(size.pt - 1.0, 7.0)),
                             latin=CODE_FONT, east_asia=CODE_FONT)
            elif token.startswith("*") and token.endswith("*") and len(token) > 2:
                # 单星号：斜体（参考文献里的书名/期刊名）。
                run = paragraph.add_run(token[1:-1])
                set_run_font(run, size=size)
                run.font.italic = True
            else:
                run = paragraph.add_run(token)
                set_run_font(run, size=size)


def add_heading(document, text, level):
    paragraph = document.add_paragraph()
    if level == 0:
        paragraph.alignment = WD_ALIGN_PARAGRAPH.CENTER
        run = paragraph.add_run(text)
        set_run_font(run, size=Pt(20), bold=True, east_asia=HEADING_EAST_ASIA)
        paragraph.paragraph_format.space_before = Pt(6)
        paragraph.paragraph_format.space_after = Pt(18)
    elif level == 1:
        run = paragraph.add_run(text)
        set_run_font(run, size=Pt(16), bold=True, east_asia=HEADING_EAST_ASIA)
        paragraph.paragraph_format.space_before = Pt(16)
        paragraph.paragraph_format.space_after = Pt(8)
    elif level == 2:
        run = paragraph.add_run(text)
        set_run_font(run, size=Pt(13), bold=True, east_asia=HEADING_EAST_ASIA)
        paragraph.paragraph_format.space_before = Pt(12)
        paragraph.paragraph_format.space_after = Pt(6)
    else:
        run = paragraph.add_run(text)
        set_run_font(run, size=Pt(11.5), bold=True, east_asia=HEADING_EAST_ASIA)
        paragraph.paragraph_format.space_before = Pt(10)
        paragraph.paragraph_format.space_after = Pt(4)


def add_body(document, text):
    paragraph = document.add_paragraph()
    # 含硬换行的短段落必须左对齐：两端对齐会把字间距撑开，
    # 首页元信息曾因此变成"课　程　：　计　算　机　图　形　学"。
    if "\n" in text:
        paragraph.alignment = WD_ALIGN_PARAGRAPH.LEFT
    else:
        paragraph.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY
    paragraph.paragraph_format.first_line_indent = Cm(0.74)
    paragraph.paragraph_format.line_spacing_rule = WD_LINE_SPACING.ONE_POINT_FIVE
    paragraph.paragraph_format.space_after = Pt(4)
    add_rich_text(paragraph, text)


def add_ordered_item(document, number, text):
    """手动编号：Word 的 List Number 会在多个列表之间连续累加，导致编号错乱。"""
    paragraph = document.add_paragraph()
    paragraph.paragraph_format.left_indent = Cm(1.0)
    paragraph.paragraph_format.first_line_indent = Cm(-0.6)
    paragraph.paragraph_format.line_spacing_rule = WD_LINE_SPACING.ONE_POINT_FIVE
    paragraph.paragraph_format.space_after = Pt(2)
    run = paragraph.add_run(f"{number}. ")
    set_run_font(run, size=FONT_SIZE_BODY)
    add_rich_text(paragraph, text)


def add_bullet_item(document, text):
    paragraph = document.add_paragraph(style="List Bullet")
    paragraph.paragraph_format.line_spacing_rule = WD_LINE_SPACING.ONE_POINT_FIVE
    add_rich_text(paragraph, text)


def add_code_block(document, lines):
    paragraph = document.add_paragraph()
    paragraph.paragraph_format.left_indent = Cm(0.8)
    paragraph.paragraph_format.space_before = Pt(4)
    paragraph.paragraph_format.space_after = Pt(8)
    paragraph.paragraph_format.line_spacing = 1.0

    # 浅灰底 + 细边框：LibreOffice 可能缺 Consolas 而回退成衬线体，
    # 只靠字体区分会导致代码块与正文混在一起（渲染检查时实际出现过）。
    p_pr = paragraph._p.get_or_add_pPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), "F5F5F5")
    p_pr.append(shd)
    p_bdr = OxmlElement("w:pBdr")
    for edge in ("top", "left", "bottom", "right"):
        element = OxmlElement(f"w:{edge}")
        element.set(qn("w:val"), "single")
        element.set(qn("w:sz"), "4")
        element.set(qn("w:space"), "4")
        element.set(qn("w:color"), "DDDDDD")
        p_bdr.append(element)
    p_pr.append(p_bdr)

    for index, line in enumerate(lines):
        run = paragraph.add_run(line)
        set_run_font(run, size=Pt(9), latin=CODE_FONT, east_asia=CODE_FONT)
        if index != len(lines) - 1:
            run.add_break()


def text_weight(text):
    """估算显示宽度：中日韩字符按 2 个西文字符计，用于按比例分配列宽。"""
    width = 0
    for char in text:
        width += 2 if ord(char) > 0x2E80 else 1
    return width


def add_table(document, rows):
    """rows[0] 是表头，rows[1] 是 Markdown 分隔行（必须跳过），其余为数据。"""
    header = [cell.strip() for cell in rows[0].strip("|").split("|")]
    data_rows = rows[2:] if len(rows) >= 2 else []
    column_count = len(header)
    if column_count == 0:
        return

    table = document.add_table(rows=1, cols=column_count)
    table.style = "Table Grid"
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    table.autofit = False

    # 按各列最长内容分配宽度：等分列宽会把长文本（如"容差 0.5 时误差 1.289（2.5×）"）
    # 挤成多行，甚至把右括号单独甩到下一行（渲染检查时出现过）。
    body_cells = [[cell.strip() for cell in row.strip("|").split("|")] for row in data_rows]
    weights = []
    for index in range(column_count):
        longest = text_weight(header[index])
        for row_cells in body_cells:
            if index < len(row_cells):
                longest = max(longest, text_weight(row_cells[index]))
        weights.append(max(longest, 4))
    total_weight = sum(weights)
    available_cm = 16.0
    for index in range(column_count):
        column_cm = available_cm * weights[index] / total_weight
        for cell in table.columns[index].cells:
            cell.width = Cm(column_cm)

    for index, text in enumerate(header):
        cell = table.rows[0].cells[index]
        cell.text = ""
        paragraph = cell.paragraphs[0]
        paragraph.alignment = WD_ALIGN_PARAGRAPH.CENTER
        add_rich_text(paragraph, text, size=FONT_SIZE_TABLE)
        for run in paragraph.runs:
            run.font.bold = True

    for row_cells in body_cells:
        cells = table.add_row().cells
        for index in range(column_count):
            text = row_cells[index] if index < len(row_cells) else ""
            cells[index].text = ""
            cells[index].width = Cm(available_cm * weights[index] / total_weight)
            paragraph = cells[index].paragraphs[0]
            paragraph.alignment = WD_ALIGN_PARAGRAPH.LEFT
            add_rich_text(paragraph, text, size=FONT_SIZE_TABLE)

    spacer = document.add_paragraph()
    spacer.paragraph_format.space_after = Pt(2)


def add_image(document, image_path, caption):
    if not image_path.is_file():
        print(f"[WARN] 图片不存在，跳过: {image_path}")
        return

    # 白底曲线图直接插入会看不出边界、四周留白过多（渲染检查时确认过），
    # 这里先裁掉纯白边距、再描一圈浅灰边框，让图在正文里有明确的视觉范围。
    from io import BytesIO

    from PIL import Image, ImageChops, ImageDraw

    image = Image.open(image_path).convert("RGB")
    white = Image.new("RGB", image.size, (255, 255, 255))
    bbox = ImageChops.difference(image, white).getbbox()
    if bbox is not None:
        left, top, right, bottom = bbox
        padding = 12
        image = image.crop((max(left - padding, 0), max(top - padding, 0),
                            min(right + padding, image.width),
                            min(bottom + padding, image.height)))
    ImageDraw.Draw(image).rectangle(
        [0, 0, image.width - 1, image.height - 1], outline=(200, 200, 200))

    stream = BytesIO()
    image.save(stream, format="PNG")
    stream.seek(0)

    paragraph = document.add_paragraph()
    paragraph.alignment = WD_ALIGN_PARAGRAPH.CENTER
    paragraph.paragraph_format.space_before = Pt(6)
    # 横向图（如采样策略对比图，宽高比 > 1.2）用 14cm，纵向图（单条曲线）用 9cm。
    # 统一用 9cm 会把横向图压得很小、细节看不清（渲染检查时确认过）。
    aspect = image.width / max(image.height, 1)
    width = Cm(14.0) if aspect > 1.2 else Cm(9.0)
    paragraph.add_run().add_picture(stream, width=width)

    if caption:
        caption_paragraph = document.add_paragraph()
        caption_paragraph.alignment = WD_ALIGN_PARAGRAPH.CENTER
        caption_paragraph.paragraph_format.space_after = Pt(10)
        run = caption_paragraph.add_run(caption)
        set_run_font(run, size=Pt(9), color=RGBColor(0x44, 0x44, 0x44))


def configure_page(document):
    section = document.sections[0]
    section.page_width = Cm(21.0)
    section.page_height = Cm(29.7)
    section.left_margin = Cm(2.5)
    section.right_margin = Cm(2.5)
    section.top_margin = Cm(2.2)
    section.bottom_margin = Cm(2.2)


def is_block_start(text):
    stripped = text.strip()
    return (stripped.startswith(("#", "|", "```", "![", "- ", ">"))
            or stripped in ("---", "***")
            or re.match(r"^\d+\.\s", stripped) is not None)


def parse_blocks(lines):
    """把 Markdown 行合并成块：连续正文行合成一个段落，列表项吸收缩进续行。"""
    blocks = []
    index = 0
    total = len(lines)
    while index < total:
        raw = lines[index]
        stripped = raw.strip()
        if not stripped:
            index += 1
            continue

        if raw.startswith("```"):
            index += 1
            code = []
            while index < total and not lines[index].startswith("```"):
                code.append(lines[index])
                index += 1
            index += 1
            blocks.append(("code", code))
            continue

        if stripped.startswith("|"):
            rows = []
            while index < total and lines[index].strip().startswith("|"):
                rows.append(lines[index].strip())
                index += 1
            blocks.append(("table", rows))
            continue

        image_match = re.match(r"!\[(.*?)\]\((.*?)\)", stripped)
        if image_match:
            blocks.append(("image", image_match.groups()))
            index += 1
            continue

        if stripped.startswith("#"):
            level = len(stripped) - len(stripped.lstrip("#"))
            blocks.append(("heading", (level - 1, stripped[level:].strip())))
            index += 1
            continue

        if stripped.startswith(">"):
            # 引用块：去掉 ">" 前缀后按普通段落渲染（保持与正文一致的排版）。
            text = stripped.lstrip(">").strip()
            index += 1
            while index < total:
                candidate = lines[index].strip()
                if not candidate or not candidate.startswith(">"):
                    break
                text += candidate.lstrip(">").strip()
                index += 1
            blocks.append(("para", text))
            continue

        if stripped in ("---", "***"):
            index += 1
            continue

        ordered_match = re.match(r"^(\d+)\.\s+(.*)$", stripped)
        if ordered_match:
            number = int(ordered_match.group(1))
            text = ordered_match.group(2)
            index += 1
            while index < total and lines[index].strip() and lines[index][:1] == " ":
                text += lines[index].strip()
                index += 1
            blocks.append(("olist", (number, text)))
            continue

        if stripped.startswith("- "):
            text = stripped[2:]
            index += 1
            while index < total and lines[index].strip() and lines[index][:1] == " ":
                text += lines[index].strip()
                index += 1
            blocks.append(("ulist", text))
            continue

        collected = [(stripped, raw.endswith("  "))]
        index += 1
        while index < total:
            candidate = lines[index]
            if not candidate.strip() or is_block_start(candidate):
                break
            collected.append((candidate.strip(), candidate.endswith("  ")))
            index += 1
        text = ""
        for piece, hard_break in collected:
            text += piece
            if hard_break:
                text += "\n"
        blocks.append(("para", text))
    return blocks


def convert():
    text = SOURCE.read_text(encoding="utf-8")
    document = Document()
    configure_page(document)

    normal = document.styles["Normal"]
    normal.font.size = FONT_SIZE_BODY
    normal.font.name = BODY_LATIN
    normal.element.rPr.rFonts.set(qn("w:eastAsia"), BODY_EAST_ASIA)

    stats = {"headings": 0, "paragraphs": 0, "tables": 0,
             "images": 0, "code_blocks": 0, "list_items": 0}

    for kind, payload in parse_blocks(text.splitlines()):
        if kind == "heading":
            level, heading_text = payload
            add_heading(document, heading_text, level)
            stats["headings"] += 1
        elif kind == "para":
            add_body(document, payload.replace("$", ""))
            stats["paragraphs"] += 1
        elif kind == "olist":
            number, item_text = payload
            add_ordered_item(document, number, item_text.replace("$", ""))
            stats["list_items"] += 1
        elif kind == "ulist":
            add_bullet_item(document, payload.replace("$", ""))
            stats["list_items"] += 1
        elif kind == "code":
            add_code_block(document, payload)
            stats["code_blocks"] += 1
        elif kind == "table":
            add_table(document, payload)
            stats["tables"] += 1
        elif kind == "image":
            caption, relative = payload
            add_image(document, (SOURCE.parent / relative).resolve(), caption)
            stats["images"] += 1

    TARGET.parent.mkdir(parents=True, exist_ok=True)
    document.save(str(TARGET))
    print(f"已生成: {TARGET}")
    print(f"统计: {stats}")
    print(f"大小: {TARGET.stat().st_size} B")


if __name__ == "__main__":
    convert()
