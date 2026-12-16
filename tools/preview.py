"""在电脑上模拟屏幕画面，输出 PNG 到 build/preview/（不需要硬件）。

直接读取 src/generated/ 里固件用的字库和数据，按与 ui.cpp 相同的版面绘制，
所以看到的字形、排版和真机一致（颜色是 RGB888，真机是 RGB565，会略有差别）。

用法：
    python tools/preview.py                 # 画几张示例
    python tools/preview.py 屯卦 九五 ...    # 画指定的签（卦题，可多个）
"""
import math
import os
import re
import sys

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GEN = os.path.join(ROOT, "src", "generated")
OUT = os.path.join(ROOT, "build", "preview")
W, H = 240, 320
SCALE = 2


def rgb(r, g, b):
    return (r, g, b)


PAPER, SHADE, INK, INK_SOFT = rgb(243, 237, 224), rgb(234, 223, 203), rgb(42, 37, 34), rgb(74, 66, 60)
LINE_SOFT, SEAL, MOVING = rgb(196, 186, 170), rgb(142, 42, 30), rgb(190, 40, 30)
COIN, COIN_EDGE = rgb(184, 146, 84), rgb(120, 88, 46)
HEAD_COLOR = [rgb(200, 30, 30), rgb(178, 34, 34), rgb(107, 102, 96), rgb(176, 110, 20),
              rgb(194, 87, 26), rgb(90, 40, 110), rgb(140, 134, 126)]
PUNCT = "，。；：、！？“”‘’"

# ---------- 读取固件数据 ----------


def load_fonts():
    src = open(os.path.join(GEN, "font_data.cpp"), encoding="utf-8").read()
    fonts = {}
    for name, size in re.findall(r"const Font (FONT_\w+) = \{(\d+),", src):
        codes = [int(x, 16) for x in re.search(name + r"_codes\[\d+\] = \{([^}]*)\}", src).group(1).replace("\n", "").split(",") if x.strip()]
        body = re.search(name + r"_bits\[\d+\] = \{\n(.*?)\n\};", src, re.S).group(1)
        body = "".join(line.split("//")[0] for line in body.splitlines())
        bits = bytes(int(x) for x in body.split(",") if x.strip())
        size = int(size)
        per = (size * size + 1) // 2
        fonts[name] = (size, {c: bits[i * per:(i + 1) * per] for i, c in enumerate(codes)})
    return fonts


def load_data():
    src = open(os.path.join(GEN, "yijing_data.cpp"), encoding="utf-8").read()
    strs = r'"((?:[^"\\]|\\.)*)"'
    cis = [dict(zip(["title", "cols", "head", "cls", "baihua"], m))
           for m in re.findall(r"\{" + r",\s*".join([strs] * 5) + r"\}", src)]
    names = re.findall(r'^  "([^"]*)",  // \d{6}$', src, re.M)
    table = [cis[g * 7:(g + 1) * 7] for g in range(64)]
    return names, table, cis[64 * 7], cis[64 * 7 + 1]


FONTS = load_fonts()
NAMES, TABLE, YONG_JIU, YONG_LIU = load_data()

# ---------- 绘图原语（对应 tft.cpp / text.cpp）----------


class Screen:
    def __init__(self):
        self.img = Image.new("RGB", (W, H), (0, 0, 0))
        self.px = self.img.load()

    def rect(self, x, y, w, h, c):
        for yy in range(max(0, y), min(H, y + h)):
            for xx in range(max(0, x), min(W, x + w)):
                self.px[xx, yy] = c

    def frame(self, x, y, w, h, t, c):
        self.rect(x, y, w, t, c); self.rect(x, y + h - t, w, t, c)
        self.rect(x, y, t, h, c); self.rect(x + w - t, y, t, h, c)

    def glyph(self, font, ch, x, y, fg, bg):
        size, table = FONTS[font]
        bits = table.get(ord(ch))
        for i in range(size * size):
            px, py = x + i % size, y + i // size
            if not (0 <= px < W and 0 <= py < H):
                continue
            if bits is None:
                edge = (i % size in (2, size - 3)) or (i // size in (2, size - 3))
                self.px[px, py] = (255, 0, 255) if edge else bg
                continue
            b = bits[i >> 1]
            a = (b & 0x0F) if (i & 1) else (b >> 4)
            self.px[px, py] = tuple(bg[k] + (fg[k] - bg[k]) * a // 15 for k in range(3))
        if bits is None:
            print(f"  缺字：{ch} U+{ord(ch):04X}（{font}）")

    def line(self, font, s, x, y, fg, bg):
        size = FONTS[font][0]
        for ch in s:
            if ch == " ":
                self.rect(x, y, size // 2, size, bg); x += size // 2
            else:
                self.glyph(font, ch, x, y, fg, bg); x += size
        return x

    def width(self, font, s):
        size = FONTS[font][0]
        return sum(size // 2 if c == " " else size for c in s)

    def centered(self, font, s, cx, y, fg, bg):
        self.line(font, s, cx - self.width(font, s) // 2, y, fg, bg)

    def vertical(self, font, s, x, y, fg, bg):
        size = FONTS[font][0]
        for ch in s:
            if ch == " ":
                y += size // 2
            else:
                self.glyph(font, ch, x, y, fg, bg); y += size

    def wrapped(self, font, s, x, y, width, line_h, max_lines, fg, bg):
        size = FONTS[font][0]
        per, lines, col, cx = width // size, 1, 0, x
        for ch in s:
            if col >= per and ch not in PUNCT:
                if lines >= max_lines:
                    break
                lines, col, cx, y = lines + 1, 0, x, y + line_h
            self.glyph(font, ch, cx, y, fg, bg); cx += size; col += 1

    def save(self, name):
        os.makedirs(OUT, exist_ok=True)
        path = os.path.join(OUT, name + ".png")
        self.img.resize((W * SCALE, H * SCALE), Image.NEAREST).save(path)
        return path


# ---------- 签（对应 ui.cpp 的 drawSlip）----------
HEAD_X, HEAD_Y, HEAD_W, HEAD_H, HEAD_AREA_W = 10, 8, 220, 50, 206
FRAME_X, FRAME_Y, FRAME_W, FRAME_H, TITLE_W = 10, 66, 220, 172, 28
TITLE_X = FRAME_X + FRAME_W - 2 - TITLE_W
AREA_LEFT, AREA_RIGHT = FRAME_X + 2, TITLE_X - 1
AREA_W, AREA_TOP = AREA_RIGHT - AREA_LEFT, FRAME_Y + 2
TEXT_TOP, COL_AREA_H = AREA_TOP + 6, 156
BAIHUA_Y, BAIHUA_LINE_H, BAIHUA_LINES = 248, 18, 4
COL_FONTS = ["FONT_COL24", "FONT_COL19", "FONT_COL15"]


def layout(cols):
    for f in COL_FONTS:
        size = FONTS[f][0]
        per = COL_AREA_H // size
        runs = [p[i:i + per] for p in cols.split("|") for i in range(0, len(p), per)]
        if AREA_W / len(runs) >= size + 4:
            return f, runs
    return COL_FONTS[-1], runs


def draw_head(sc, head, cls):
    sc.frame(HEAD_X, HEAD_Y, HEAD_W, HEAD_H, 2, INK)
    sc.frame(HEAD_X + 4, HEAD_Y + 4, HEAD_W - 8, HEAD_H - 8, 1, INK)
    empty = not head
    h = "无断辞" if empty else head
    chars, dots = sum(c != "|" for c in h), h.count("|")
    font = "FONT_HEAD26" if chars * 26 + dots * 13 <= HEAD_AREA_W else "FONT_HEAD22"
    S = FONTS[font][0]
    x = HEAD_X + HEAD_W // 2 - (chars * S + dots * S // 2) // 2
    y = HEAD_Y + (HEAD_H - S) // 2
    k = 0
    color = HEAD_COLOR[6 if empty else int(cls[0])]
    for ch in h:
        if ch == "|":
            k += 1
            sc.rect(x + S // 4 - 2, y + S // 2 - 2, 4, 4, INK)
            x += S // 2
            color = HEAD_COLOR[int(cls[k]) if k < len(cls) else 6]
            continue
        sc.glyph(font, ch, x, y, color, PAPER); x += S


def draw_slip(sc, head, cls, title, cols, label):
    sc.rect(0, 0, W, H, PAPER)
    draw_head(sc, head, cls)
    sc.frame(FRAME_X, FRAME_Y, FRAME_W, FRAME_H, 2, INK)
    sc.rect(TITLE_X, AREA_TOP, TITLE_W, FRAME_H - 4, SHADE)
    sc.rect(TITLE_X - 1, AREA_TOP, 1, FRAME_H - 4, INK)
    tx = TITLE_X + (TITLE_W - 13) // 2
    sc.vertical("FONT_SMALL13", title, tx, TEXT_TOP + 2, SEAL, SHADE)
    if label:
        sc.vertical("FONT_SMALL13", label, tx, FRAME_Y + FRAME_H - 8 - 13, SEAL, SHADE)
    font, runs = layout(cols)
    S = FONTS[font][0]
    col_w = AREA_W / max(len(runs), 1)
    for i in range(1, len(runs)):
        sc.rect(int(AREA_RIGHT - col_w * i + 0.5), AREA_TOP, 1, FRAME_H - 4, LINE_SOFT)
    for i, r in enumerate(runs):
        sc.vertical(font, r, int(AREA_RIGHT - col_w * (i + 0.5) - S / 2 + 0.5), TEXT_TOP, INK, PAPER)


def slip_screen(ci, index=0, total=1):
    sc = Screen()
    draw_slip(sc, ci["head"], ci["cls"], ci["title"], ci["cols"], ("主" if index == 0 else "次") if total > 1 else None)
    if ci["baihua"]:
        sc.wrapped("FONT_SMALL13", ci["baihua"], FRAME_X, BAIHUA_Y, FRAME_W, BAIHUA_LINE_H, BAIHUA_LINES, INK_SOFT, PAPER)
    return sc


def boot_screen():
    sc = Screen()
    draw_slip(sc, "六爻起卦", "1", "祝辞", "假尔泰筮有常|今以事|未知可否|爰质所疑于神之灵|吉凶得失|悔吝忧虞|唯尔有神|尚明告之", None)
    sc.centered("FONT_SMALL13", "心诚则灵　无疑不卜　事在人为", 120, BAIHUA_Y + 6, INK_SOFT, PAPER)
    sc.centered("FONT_SMALL13", "按 Ａ 键开始", 120, BAIHUA_Y + 6 + 2 * BAIHUA_LINE_H, SEAL, PAPER)
    return sc


# ---------- 卦象与起卦画面（对应 ui.cpp）----------
YAO_LABEL = ["初", "二", "三", "四", "五", "上"]
CN_NUM = ["零", "一", "二", "三", "四", "五", "六"]


def draw_yao(sc, x, y, w, h, yang, c):
    if yang:
        sc.rect(x, y, w, h, c)
    else:
        gap = w // 6; seg = (w - gap) // 2
        sc.rect(x, y, seg, h, c); sc.rect(x + w - seg, y, seg, h, c)


def cast_from_sums(sums):
    ben = bian = dong = n = 0
    for i, s in enumerate(sums):
        yang, mv = s in (3, 1), s in (3, 0)
        ben |= yang << i
        bian |= (yang != mv) << i
        dong |= mv << i
        n += mv
    return ben, bian, dong, n


def select(sums):
    ben, bian, dong, n = cast_from_sums(sums)
    moving = [i for i in range(6) if dong >> i & 1]
    still = [i for i in range(6) if not dong >> i & 1]
    if n == 0: return [TABLE[ben][0]]
    if n == 1: return [TABLE[ben][moving[0] + 1]]
    if n == 2: return [TABLE[ben][moving[1] + 1], TABLE[ben][moving[0] + 1]]
    if n == 3: return [TABLE[ben][0], TABLE[bian][0]] if not dong & 1 else [TABLE[bian][0], TABLE[ben][0]]
    if n == 4: return [TABLE[bian][still[0] + 1], TABLE[bian][still[1] + 1]]
    if n == 5: return [TABLE[bian][still[0] + 1]]
    return [YONG_JIU if ben == 63 else YONG_LIU if ben == 0 else TABLE[bian][0]]


def hexagram_screen(sums):
    ben, bian, dong, n = cast_from_sums(sums)
    sel = select(sums)
    sc = Screen()
    sc.rect(0, 0, W, H, PAPER)

    def hexa(cx, gua, dg, marks):
        w, h, top, step = 84, 11, 62, 21
        x = cx - w // 2
        for i in range(6):
            y = top + (5 - i) * step
            mv = dg >> i & 1
            draw_yao(sc, x, y, w, h, gua >> i & 1, MOVING if mv else INK)
            if marks and mv:
                sc.line("FONT_SMALL13", "○" if gua >> i & 1 else "×", x - 17, y - 1, MOVING, PAPER)

    if n == 0:
        sc.centered("FONT_UI22", NAMES[ben], 120, 14, INK, PAPER)
        hexa(120, ben, 0, False)
        sc.centered("FONT_SMALL13", "本卦", 120, 194, INK_SOFT, PAPER)
    else:
        sc.centered("FONT_UI22", f"{NAMES[ben]} 之 {NAMES[bian]}", 120, 14, INK, PAPER)
        hexa(70, ben, dong, True)
        hexa(170, bian, dong, False)
        sc.centered("FONT_SMALL13", "本卦", 70, 194, INK_SOFT, PAPER)
        sc.centered("FONT_SMALL13", "变卦", 170, 194, INK_SOFT, PAPER)
    if n == 0: info = "六爻安静"
    elif n == 6: info = "六爻皆动"
    elif n >= 4: info = f"{CN_NUM[n]}爻动"
    else: info = "动爻：" + "、".join(TABLE[ben][i + 1]["title"].split(" ")[1] for i in range(6) if dong >> i & 1)
    sc.centered("FONT_SMALL13", info, 120, 220, INK, PAPER)
    y = 242
    for k, ci in enumerate(sel):
        tag = ("（主）" if k == 0 else "（次）") if len(sel) > 1 else ""
        sc.centered("FONT_SMALL13", ("所占：" if k == 0 else "　　　") + ci["title"] + tag, 120, y, INK, PAPER)
        y += 20
    sc.centered("FONT_SMALL13", "按 Ａ 键看签", 120, 302, SEAL, PAPER)
    return sc, sel


def cast_screen(sums, coins):
    sc = Screen()
    sc.rect(0, 0, W, H, PAPER)
    k = len(sums)
    if k < 6:
        sc.centered("FONT_UI22", f"{YAO_LABEL[k]}爻", 120, 10, INK, PAPER)
        sc.centered("FONT_SMALL13", f"第{CN_NUM[k + 1]}掷　共六掷", 120, 38, INK_SOFT, PAPER)
    else:
        sc.centered("FONT_UI22", "六爻已成", 120, 10, INK, PAPER)
    # 铜钱
    for j, bei in enumerate(coins):
        cx, cy, r = 10 + [40, 110, 180][j], 62 + 50, 30

        def ell(rr, c):
            for dy in range(-rr, rr + 1):
                half = int(math.sqrt(max(0, rr * rr - dy * dy)) + 0.5)
                sc.rect(cx - half, cy + dy, half * 2 + 1, 1, c)
        ell(r, COIN_EDGE); ell(r - 3, COIN)
        if bei:
            ell(r - 9, COIN_EDGE); ell(r - 10, COIN)
        else:
            for ch, dx, dy in zip("开元通宝", (-6, -6, 8, -21), (-21, 8, -6, -6)):
                sc.glyph("FONT_SMALL13", ch, cx + dx, cy + dy, COIN_EDGE, COIN)
        sc.rect(cx - 5, cy - 5, 11, 11, COIN_EDGE); sc.rect(cx - 4, cy - 4, 9, 9, PAPER)
    if sums:
        s = sums[-1]
        name = ["交", "单", "拆", "重"][s] + "　" + ["老阴", "少阳", "少阴", "老阳"][s]
        sc.centered("FONT_UI22", name, 120, 154, MOVING if s in (0, 3) else INK, PAPER)
    for i, s in enumerate(sums):
        y = 278 - i * 18
        mv = s in (0, 3)
        sc.line("FONT_SMALL13", YAO_LABEL[i], 65 - 24, y - 2, INK_SOFT, PAPER)
        draw_yao(sc, 65, y, 110, 10, s in (1, 3), MOVING if mv else INK)
        if mv:
            sc.line("FONT_SMALL13", "○" if s == 3 else "×", 65 + 110 + 10, y - 2, MOVING, PAPER)
    sc.centered("FONT_SMALL13", "按 Ａ 键掷下一爻" if k < 6 else "按 Ａ 键观卦", 120, 302, SEAL, PAPER)
    return sc


def find(title):
    for row in TABLE:
        for ci in row:
            if ci["title"] == title:
                return ci
    for ci in (YONG_JIU, YONG_LIU):
        if ci["title"] == title:
            return ci
    sys.exit(f"找不到：{title}")


# 预览图用英文文件名：slip_<文王卦序>_<卦名拼音>_<爻位>.png（0 = 卦辞，1–6 = 初爻到上爻，7 = 用九/用六）
KING_WEN = ("乾 坤 屯 蒙 需 讼 师 比 小畜 履 泰 否 同人 大有 谦 豫 随 蛊 临 观 噬嗑 贲 剥 复 无妄 大畜 颐 大过 坎 离 "
            "咸 恒 遁 大壮 晋 明夷 家人 睽 蹇 解 损 益 夬 姤 萃 升 困 井 革 鼎 震 艮 渐 归妹 丰 旅 巽 兑 涣 节 中孚 小过 既济 未济").split()
PINYIN = ("qian kun zhun meng xu song shi bi xiaoxu lv tai pi tongren dayou qian yu sui gu lin guan shihe bi bo fu wuwang "
          "dachu yi daguo kan li xian heng dun dazhuang jin mingyi jiaren kui jian xie sun yi guai gou cui sheng kun jing "
          "ge ding zhen gen jian guimei feng lv xun dui huan jie zhongfu xiaoguo jiji weiji").split()
assert len(KING_WEN) == len(PINYIN) == 64
LINE_POS = {"初": 1, "二": 2, "三": 3, "四": 4, "五": 5, "上": 6}


def slip_filename(title):
    """“乾卦 初九” → slip_01_qian_1"""
    gua, line = title.split(" ", 1)
    gua = gua[:-1] if gua.endswith("卦") else gua
    k = KING_WEN.index(gua)
    pos = 0 if line == "卦辞" else 7 if line.startswith("用") else LINE_POS[line[0] if line[0] in "初上" else line[1]]
    return f"slip_{k + 1:02d}_{PINYIN[k]}_{pos}"


def main():
    if len(sys.argv) > 1:
        titles = [" ".join(sys.argv[i:i + 2]) for i in range(1, len(sys.argv), 2)]
        for t in titles:
            print(slip_screen(find(t)).save(slip_filename(t)))
        return
    print(boot_screen().save("1_prayer"))
    # 例：初爻单、二三四爻拆、五爻重、上爻拆 → 屯 之 比，读屯卦九五
    sums = [1, 2, 2, 2, 3, 2]
    print(cast_screen(sums[:4], [1, 0, 1]).save("2_toss"))  # 第四爻掷出“拆”：两背一字
    sc, sel = hexagram_screen(sums)
    print(sc.save("3_hexagram"))
    for k, ci in enumerate(sel):
        print(slip_screen(ci, k, len(sel)).save(f"4_slip{k + 1}"))
    for t in ["坤卦 卦辞", "家人卦 九三", "乾卦 初九", "归妹卦 六五"]:
        print(slip_screen(find(t)).save(slip_filename(t)))


if __name__ == "__main__":
    main()
