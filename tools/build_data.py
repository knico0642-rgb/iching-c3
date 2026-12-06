"""把 data/yijing.tsv 和思源宋体转换成固件用的 C++ 数据。

生成：
    src/generated/yijing_data.cpp   卦名、卦辞爻辞、断辞、白话
    src/generated/font_data.cpp     只包含用到的字的点阵字库（4 位灰度，抗锯齿）

用法（在仓库根目录）：
    python tools/build_data.py                    # 正常生成，需要 Pillow
    python tools/build_data.py --font <字体路径>   # 指定字体文件
    python tools/build_data.py --blank            # 不画字形（全空白），只用于没有 Pillow 时测试编译

字体：默认使用 Windows 自带的 C:/Windows/Fonts/NotoSerifSC-VF.ttf（思源宋体，SIL OFL 1.1）。
"""
import argparse
import csv
import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(ROOT, "src", "generated")
DEFAULT_FONT = "C:/Windows/Fonts/NotoSerifSC-VF.ttf"

PUNCT = "，。；：、！？“”‘’"
SPLIT_RE = re.compile("[" + PUNCT + "]")

# 断辞关键词 → 颜色类别（顺序：长的在前，保证“无咎”不会被当成“咎”）
KEYWORDS = [
    ("元吉", 0), ("大吉", 0),
    ("无大咎", 2), ("无咎", 2), ("匪咎", 2), ("何咎", 2), ("悔亡", 2), ("无悔", 2),
    ("吉", 1), ("咎", 3), ("悔", 3), ("吝", 3), ("厉", 4), ("凶", 5),
]
KW_RE = re.compile("|".join(k for k, _ in KEYWORDS))
KW_CLASS = dict(KEYWORDS)
CLASS_NONE = 6  # 无断辞

# ---- 版面参数：必须和 ui.cpp 中的数值一致 ----
COL_SIZES = [24, 19, 15]       # 竖排原文可选字号（从大到小）
COL_AREA_W = 187               # 原文列区宽度
COL_AREA_H = 156               # 原文列区可用高度
HEAD_SIZES = [26, 22]          # 断辞字号
HEAD_AREA_W = 206              # 断辞可用宽度
SMALL_SIZE = 13                # 白话、卦题
BAIHUA_W = 220
BAIHUA_LINES = 4
UI_SIZE = 22                   # 起卦、卦象画面


def split_phrases(text):
    return [p for p in SPLIT_RE.split(text) if p]


def auto_duanci(jingwen):
    out = []
    for p in split_phrases(jingwen):
        hits = list(KW_RE.finditer(p))
        if hits:
            out.append((p, KW_CLASS[hits[-1].group(0)]))
    return out


def parse_duanci(row):
    """duanci 列为空：自动摘取；填“-”：无断辞；否则用“|”分隔的人工指定短语。"""
    manual = row["duanci"].strip()
    if manual == "-":
        return []
    if manual:
        out = []
        for p in manual.split("|"):
            hits = list(KW_RE.finditer(p))
            out.append((p, KW_CLASS[hits[-1].group(0)] if hits else CLASS_NONE))
        return out
    return auto_duanci(row["jingwen"])


def layout_columns(phrases):
    """与 ui.cpp 相同的竖排算法：返回 (字号, 列列表) 或 None。"""
    for s in COL_SIZES:
        per_col = COL_AREA_H // s
        cols = []
        for p in phrases:
            for i in range(0, len(p), per_col):
                cols.append(p[i:i + per_col])
        if COL_AREA_W / len(cols) >= s + 4:
            return s, cols
    return None


def baihua_lines(text, size=SMALL_SIZE, width=BAIHUA_W):
    """与 ui.cpp 相同的白话换行：标点可以悬挂在行尾。"""
    per_line = width // size
    lines, cur = [], ""
    for ch in text:
        if len(cur) >= per_line and ch not in PUNCT:
            lines.append(cur)
            cur = ""
        cur += ch
    if cur:
        lines.append(cur)
    return lines


def c_str(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def firmware_chars():
    chars = set()
    for path in glob.glob(os.path.join(ROOT, "*.ino")) + glob.glob(os.path.join(ROOT, "*.cpp")) + glob.glob(os.path.join(ROOT, "*.h")):
        src = open(path, encoding="utf-8").read()
        for lit in re.findall(r'"((?:[^"\\\n]|\\.)*)"', src):
            chars.update(c for c in lit if ord(c) > 0x7F)
    return chars


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--font", default=DEFAULT_FONT)
    ap.add_argument("--blank", action="store_true")
    args = ap.parse_args()

    rows = list(csv.DictReader(open(os.path.join(ROOT, "data", "yijing.tsv"), encoding="utf-8"), delimiter="\t"))
    assert len(rows) == 450, len(rows)
    named = {int(r["bits"], 2): r["name"] for r in rows}
    assert named[0b010001] == "屯" and named[0b100010] == "蒙", "卦的位序不对"

    table = {}      # (gua, pos) -> dict
    names = {}
    warnings = []
    for r in rows:
        gua = int(r["bits"], 2)  # bits 从上爻写到初爻，所以最后一位（第 0 位）是初爻
        pos = int(r["pos"])
        names[gua] = r["name"]
        # 自检：爻题的“九/六”必须和这一位的阴阳一致（防止位序弄反）
        if 1 <= pos <= 6:
            yang = bool(gua >> (pos - 1) & 1)
            assert ("九" in r["title"]) == yang, f"阴阳不符：{r['title']} {r['bits']}"
        phrases = split_phrases(r["jingwen"])
        lay = layout_columns(phrases)
        if lay is None:
            warnings.append(f"{r['title']}: 原文竖排放不下")
            lay = (COL_SIZES[-1], phrases)
        head = parse_duanci(r)
        head_len = sum(len(p) for p, _ in head) + max(0, len(head) - 1)
        if head_len * HEAD_SIZES[-1] > HEAD_AREA_W:
            warnings.append(f"{r['title']}: 断辞太长（{head_len} 字）")
        if len(baihua_lines(r["baihua"])) > BAIHUA_LINES:
            warnings.append(f"{r['title']}: 白话超过 {BAIHUA_LINES} 行")
        table[(gua, pos)] = dict(title=r["title"], cols="|".join(phrases), head=head, baihua=r["baihua"])

    # ---------- yijing_data.cpp ----------
    def ci_init(d):
        head = "|".join(p for p, _ in d["head"])
        cls = "".join(str(c) for _, c in d["head"])
        return "{" + ", ".join([c_str(d["title"]), c_str(d["cols"]), c_str(head), c_str(cls), c_str(d["baihua"])]) + "}"

    os.makedirs(OUT_DIR, exist_ok=True)
    with open(os.path.join(OUT_DIR, "yijing_data.cpp"), "w", encoding="utf-8", newline="\n") as f:
        f.write("// 由 tools/build_data.py 生成，请勿手工修改；要改内容请编辑 data/yijing.tsv。\n")
        f.write("// 卦辞、爻辞文本改编自 chgdiv6（陈志豪，木兰宽松许可证 v2），见 NOTICE。\n")
        f.write('#include "yijing_data.h"\n\n')
        f.write("const char* const GUA_NAME[64] = {\n")
        for g in range(64):
            f.write(f"  {c_str(names[g])},  // {g:06b}\n")
        f.write("};\n\n")
        f.write("const Ci CI_TABLE[64][7] = {\n")
        for g in range(64):
            f.write(f"  {{ // {names[g]}\n")
            for p in range(7):
                f.write("    " + ci_init(table[(g, p)]) + ",\n")
            f.write("  },\n")
        f.write("};\n\n")
        f.write("const Ci CI_YONG_JIU = " + ci_init(table[(63, 7)]) + ";\n")
        f.write("const Ci CI_YONG_LIU = " + ci_init(table[(0, 7)]) + ";\n")

    # ---------- 字符集 ----------
    fw = firmware_chars()
    col_chars, head_chars, ui_chars, small_chars = set(fw), set(fw), set(fw), set(fw)
    for d in table.values():
        col_chars.update(d["cols"].replace("|", ""))
        for p, _ in d["head"]:
            head_chars.update(p)
        small_chars.update(d["title"].replace(" ", ""))
        small_chars.update(d["baihua"])
    for n in names.values():
        ui_chars.update(n)
        small_chars.update(n)
    head_chars.update("无断辞·")
    for s in (col_chars, head_chars, ui_chars, small_chars):
        s.discard(" ")
        s.discard("|")

    fonts = [
        ("FONT_COL24", 24, 500, col_chars),
        ("FONT_COL19", 19, 500, col_chars),
        ("FONT_COL15", 15, 500, col_chars),
        ("FONT_HEAD26", 26, 700, head_chars),
        ("FONT_HEAD22", 22, 700, head_chars),
        ("FONT_UI22", UI_SIZE, 500, ui_chars),
        ("FONT_SMALL13", SMALL_SIZE, 400, small_chars),
    ]

    render = None
    if not args.blank:
        try:
            from PIL import Image, ImageDraw, ImageFont
        except ImportError:
            sys.exit("需要 Pillow：pip install pillow（或用 --blank 只测试编译）")
        if not os.path.exists(args.font):
            sys.exit(f"找不到字体：{args.font}")

        font_cache = {}

        def render_cached(size, weight, ch):
            key = (size, weight)
            if key not in font_cache:
                f = ImageFont.truetype(args.font, size)
                try:
                    f.set_variation_by_axes([weight])
                except Exception:
                    pass
                font_cache[key] = f
            img = Image.new("L", (size, size), 0)
            # 汉字的“表意字框”底边在基线下 0.12 em 处，所以基线放在格子 0.88 处
            ImageDraw.Draw(img).text((0, round(size * 0.88)), ch, fill=255, font=font_cache[key], anchor="ls")
            return img.tobytes()

        render = render_cached

    total = 0
    with open(os.path.join(OUT_DIR, "font_data.cpp"), "w", encoding="utf-8", newline="\n") as f:
        f.write("// 由 tools/build_data.py 生成，请勿手工修改。\n")
        f.write("// 字形取自思源宋体 Noto Serif SC（SIL Open Font License 1.1），只包含本项目用到的字。\n")
        f.write('#include "font_data.h"\n\n')
        for var, size, weight, chars in fonts:
            codes = sorted(ord(c) for c in chars)
            assert all(c <= 0xFFFF for c in codes)
            per = (size * size + 1) // 2
            f.write(f"static const uint16_t {var}_codes[{len(codes)}] = {{")
            for i, c in enumerate(codes):
                f.write(("\n  " if i % 16 == 0 else "") + f"0x{c:04x},")
            f.write("\n};\n")
            f.write(f"static const uint8_t {var}_bits[{len(codes) * per}] = {{\n")
            for c in codes:
                if render:
                    px = render(size, weight, chr(c))
                    nib = [(v * 15 + 127) // 255 for v in px]
                else:
                    nib = [0] * (size * size)
                if len(nib) % 2:
                    nib.append(0)
                data = bytes((nib[i] << 4) | nib[i + 1] for i in range(0, len(nib), 2))
                f.write("  " + ",".join(str(b) for b in data) + ",  // " + chr(c) + "\n")
            f.write("};\n")
            f.write(f"const Font {var} = {{{size}, {len(codes)}, {var}_codes, {var}_bits}};\n\n")
            total += len(codes) * per
            print(f"{var}: {len(codes)} 字, {len(codes) * per / 1024:.0f} KB")
    print(f"字库合计 {total / 1024:.0f} KB" + ("（空白字形，仅供编译测试）" if args.blank else ""))

    missing_bh = sum(1 for d in table.values() if not d["baihua"])
    print(f"白话：{len(table) - missing_bh}/{len(table)} 条已写")
    for w in warnings:
        print("警告：" + w)


if __name__ == "__main__":
    main()
