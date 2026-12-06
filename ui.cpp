#include "ui.h"
#include <math.h>
#include "tft.h"
#include "text.h"

using tft::rgb;

namespace ui {

// ---------- 颜色 ----------
static const uint16_t PAPER     = rgb(243, 237, 224);  // 宣纸
static const uint16_t SHADE     = rgb(234, 223, 203);  // 卦题栏底色
static const uint16_t INK       = rgb(42, 37, 34);     // 墨
static const uint16_t INK_SOFT  = rgb(74, 66, 60);     // 白话
static const uint16_t LINE_SOFT = rgb(196, 186, 170);  // 列间细线
static const uint16_t SEAL      = rgb(142, 42, 30);    // 卦题、标签
static const uint16_t MOVING    = rgb(190, 40, 30);    // 动爻
static const uint16_t COIN      = rgb(184, 146, 84);   // 铜钱
static const uint16_t COIN_EDGE = rgb(120, 88, 46);

// 断辞颜色：0 元吉/大吉  1 吉  2 无咎/悔亡  3 悔/吝  4 厉  5 凶  6 无断辞
static const uint16_t HEAD_COLOR[7] = {
  rgb(200, 30, 30), rgb(178, 34, 34), rgb(107, 102, 96), rgb(176, 110, 20),
  rgb(194, 87, 26), rgb(90, 40, 110), rgb(140, 134, 126),
};

// ---------- 签的版面（与 tools/build_data.py 一致）----------
static const int HEAD_X = 10, HEAD_Y = 8, HEAD_W = 220, HEAD_H = 50, HEAD_AREA_W = 206;
static const int FRAME_X = 10, FRAME_Y = 66, FRAME_W = 220, FRAME_H = 172;
static const int TITLE_W = 28;
static const int TITLE_X = FRAME_X + FRAME_W - 2 - TITLE_W;  // 200
static const int AREA_LEFT = FRAME_X + 2;                    // 12
static const int AREA_RIGHT = TITLE_X - 1;                   // 199（不含）
static const int AREA_W = AREA_RIGHT - AREA_LEFT;            // 187
static const int AREA_TOP = FRAME_Y + 2;                     // 68
static const int TEXT_TOP = AREA_TOP + 6;                    // 74
static const int COL_AREA_H = 156;
static const int BAIHUA_Y = 248, BAIHUA_LINE_H = 18, BAIHUA_LINES = 4;

static const Font* const COL_FONTS[] = {&FONT_COL24, &FONT_COL19, &FONT_COL15};
static const char* const YAO_LABEL[6] = {"初", "二", "三", "四", "五", "上"};
static const char* const CN_NUM[7] = {"零", "一", "二", "三", "四", "五", "六"};

// ---------- 小画布（铜钱动画用，避免闪烁）----------
static const int CV_X = 10, CV_Y = 62, CV_W = 220, CV_H = 86;
static uint16_t* canvas = nullptr;

static void cvFill(uint16_t c) {
  for (int i = 0; i < CV_W * CV_H; i++) canvas[i] = c;
}

static void cvRect(int x, int y, int w, int h, uint16_t c) {
  for (int yy = max(0, y); yy < min(CV_H, y + h); yy++)
    for (int xx = max(0, x); xx < min(CV_W, x + w); xx++) canvas[yy * CV_W + xx] = c;
}

static void cvEllipse(float cx, float cy, float rx, float ry, uint16_t c) {
  if (rx < 0.5f || ry < 0.5f) return;
  for (int dy = -(int)ry; dy <= (int)ry; dy++) {
    float t = 1.0f - (dy * dy) / (ry * ry);
    if (t < 0) continue;
    int half = (int)(rx * sqrtf(t) + 0.5f);
    cvRect((int)(cx - half + 0.5f), (int)(cy + dy + 0.5f), half * 2 + 1, 1, c);
  }
}

// 画一枚方孔铜钱。scale = 1 是正面朝向，越接近 0 越“侧”（翻转效果）
static void cvCoin(float cx, float cy, float scale, bool bei) {
  const float r = 30;
  float k = fabsf(scale);
  cvEllipse(cx, cy, r * k, r, COIN_EDGE);
  cvEllipse(cx, cy, (r - 3) * k, r - 3, COIN);
  if (bei) {
    // 背：只有一圈细线
    cvEllipse(cx, cy, (r - 9) * k, r - 9, COIN_EDGE);
    cvEllipse(cx, cy, (r - 10) * k, r - 10, COIN);
  } else if (k > 0.9f) {
    // 字：开元通宝（读法：上下右左）
    const char* s = "开元通宝";
    const int dx[4] = {-6, -6, 8, -21}, dy[4] = {-21, 8, -6, -6};
    for (int i = 0; i < 4; i++)
      text::glyphInto(FONT_SMALL13, text::next(s), canvas, CV_W, CV_H, (int)cx + dx[i], (int)cy + dy[i], COIN_EDGE);
  } else {
    // 翻转中：用笔画块示意四个字
    int w = max(1, (int)(7 * k + 0.5f));
    cvRect((int)(cx - w / 2.0f), (int)cy - 22, w, 9, COIN_EDGE);
    cvRect((int)(cx - w / 2.0f), (int)cy + 13, w, 9, COIN_EDGE);
    int sw = max(1, (int)(9 * k + 0.5f));
    cvRect((int)(cx - 22 * k), (int)cy - 4, sw, 8, COIN_EDGE);
    cvRect((int)(cx + 13 * k), (int)cy - 4, sw, 8, COIN_EDGE);
  }
  int hw = (int)(9 * k + 0.5f), hh = 9;  // 方孔
  cvRect((int)(cx - hw / 2.0f - 1), (int)cy - hh / 2 - 1, hw + 2, hh + 2, COIN_EDGE);
  cvRect((int)(cx - hw / 2.0f), (int)cy - hh / 2, hw, hh, PAPER);
}

static const float COIN_CX[3] = {40, 110, 180};
static const float COIN_CY = 50;

static void drawCoins(const uint8_t* faces) {
  cvFill(PAPER);
  for (int j = 0; j < 3; j++) cvCoin(COIN_CX[j], COIN_CY, 1, faces ? faces[j] : false);
  tft::pushBlock(CV_X, CV_Y, CV_W, CV_H, canvas);
}

// ---------- 爻 ----------
static void drawYao(int x, int y, int w, int h, bool yang, uint16_t c) {
  if (yang) {
    tft::fillRect(x, y, w, h, c);
  } else {
    int gap = w / 6;
    int seg = (w - gap) / 2;
    tft::fillRect(x, y, seg, h, c);
    tft::fillRect(x + w - seg, y, seg, h, c);
  }
}

// ---------- 开机 ----------
void begin() {
  canvas = (uint16_t*)malloc(CV_W * CV_H * sizeof(uint16_t));
  if (!canvas) Serial.println("[ui] 画布内存不足");
}

// 一列：在字符串里的起点和字数
struct Run { const char* p; int n; };

// 竖排排版（与 build_data.py 的 layout_columns 相同）：返回字号序号，runs 为各列
static int layoutColumns(const char* cols, Run* runs, int maxRuns, int* count) {
  for (int fi = 0; fi < 3; fi++) {
    int size = COL_FONTS[fi]->size;
    int perCol = COL_AREA_H / size;
    int n = 0;
    const char* s = cols;
    while (*s && n < maxRuns) {
      // 一句
      const char* start = s;
      int len = 0;
      const char* q = s;
      uint16_t c;
      while ((c = text::next(q)) && c != '|') len++;
      // 按每列最多 perCol 字切开
      const char* p = start;
      while (len > 0 && n < maxRuns) {
        int take = min(len, perCol);
        runs[n++] = {p, take};
        for (int i = 0; i < take; i++) text::next(p);
        len -= take;
      }
      s = q;  // 已经越过 '|'
      if (!c) break;
    }
    *count = n;
    if (n > 0 && AREA_W / (float)n >= size + 4) return fi;
  }
  return 2;
}

// 断辞：短语之间用小圆点隔开
static void drawHead(const char* head, const char* cls) {
  tft::frame(HEAD_X, HEAD_Y, HEAD_W, HEAD_H, 2, INK);
  tft::frame(HEAD_X + 4, HEAD_Y + 4, HEAD_W - 8, HEAD_H - 8, 1, INK);
  const char* none = "无断辞";
  bool empty = !head || !*head;
  const char* h = empty ? none : head;

  // 量宽度，选字号
  int chars = 0, dots = 0;
  for (const char* s = h; uint16_t c = text::next(s);) {
    if (c == '|') dots++; else chars++;
  }
  const Font* f = &FONT_HEAD26;
  if (chars * 26 + dots * 13 > HEAD_AREA_W) f = &FONT_HEAD22;
  int S = f->size;
  int width = chars * S + dots * S / 2;
  int x = HEAD_X + HEAD_W / 2 - width / 2;
  int y = HEAD_Y + (HEAD_H - S) / 2;

  int k = 0;
  uint16_t color = HEAD_COLOR[empty ? 6 : (cls[0] - '0')];
  for (const char* s = h; uint16_t c = text::next(s);) {
    if (c == '|') {
      k++;
      tft::fillRect(x + S / 4 - 2, y + S / 2 - 2, 4, 4, INK);
      x += S / 2;
      color = HEAD_COLOR[cls[k] ? (cls[k] - '0') : 6];
      continue;
    }
    text::glyph(*f, c, x, y, color, PAPER);
    x += S;
  }
}

// 画一张签（不含底部白话）
static void drawSlip(const char* head, const char* cls, const char* title, const char* cols,
                     const char* label) {
  tft::fillScreen(PAPER);
  drawHead(head, cls);

  // 外框与卦题栏
  tft::frame(FRAME_X, FRAME_Y, FRAME_W, FRAME_H, 2, INK);
  tft::fillRect(TITLE_X, AREA_TOP, TITLE_W, FRAME_H - 4, SHADE);
  tft::vline(TITLE_X - 1, AREA_TOP, FRAME_H - 4, INK);
  int tx = TITLE_X + (TITLE_W - FONT_SMALL13.size) / 2;
  text::vertical(FONT_SMALL13, title, -1, tx, TEXT_TOP + 2, SEAL, SHADE);
  if (label) text::vertical(FONT_SMALL13, label, -1, tx, FRAME_Y + FRAME_H - 8 - FONT_SMALL13.size, SEAL, SHADE);

  // 原文竖排：从右往左
  Run runs[16];
  int n = 0;
  int fi = layoutColumns(cols, runs, 16, &n);
  const Font& f = *COL_FONTS[fi];
  float colW = AREA_W / (float)max(n, 1);
  for (int i = 1; i < n; i++) {
    int lx = (int)(AREA_RIGHT - colW * i + 0.5f);
    tft::vline(lx, AREA_TOP, FRAME_H - 4, LINE_SOFT);
  }
  for (int i = 0; i < n; i++) {
    int gx = (int)(AREA_RIGHT - colW * (i + 0.5f) - f.size / 2.0f + 0.5f);
    text::vertical(f, runs[i].p, runs[i].n, gx, TEXT_TOP, INK, PAPER);
  }
}

void bootScreen() {
  drawSlip("六爻起卦", "1", "祝辞",
           "假尔泰筮有常|今以事|未知可否|爰质所疑于神之灵|吉凶得失|悔吝忧虞|唯尔有神|尚明告之",
           nullptr);
  text::lineCentered(FONT_SMALL13, "心诚则灵　无疑不卜　事在人为", 120, BAIHUA_Y + 6, INK_SOFT, PAPER);
  text::lineCentered(FONT_SMALL13, "按 Ａ 键开始", 120, BAIHUA_Y + 6 + 2 * BAIHUA_LINE_H, SEAL, PAPER);
}

void slipScreen(const Ci* ci, int index, int total) {
  const char* label = total > 1 ? (index == 0 ? "主" : "次") : nullptr;
  drawSlip(ci->head, ci->headCls, ci->title, ci->cols, label);
  if (ci->baihua && *ci->baihua)
    text::wrapped(FONT_SMALL13, ci->baihua, FRAME_X, BAIHUA_Y, FRAME_W, BAIHUA_LINE_H, BAIHUA_LINES,
                  INK_SOFT, PAPER);
}

// ---------- 起卦画面 ----------
static const int PROG_X = 65, PROG_W = 110, PROG_H = 10, PROG_Y0 = 278, PROG_STEP = 18;
static const int RESULT_Y = 154, HINT_Y = 300;

static void drawProgressYao(const Cast& c, int i) {
  int y = PROG_Y0 - i * PROG_STEP;
  uint8_t s = c.sum[i];
  bool mv = divination::isMoving(s);
  uint16_t col = mv ? MOVING : INK;
  text::line(FONT_SMALL13, YAO_LABEL[i], PROG_X - 24, y - 2, INK_SOFT, PAPER);
  drawYao(PROG_X, y, PROG_W, PROG_H, divination::isYang(s), col);
  if (mv) text::line(FONT_SMALL13, s == 3 ? "○" : "×", PROG_X + PROG_W + 10, y - 2, MOVING, PAPER);
}

static void drawCastHeader(int k) {
  tft::fillRect(0, 0, tft::W, 58, PAPER);
  if (k < 6) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%s爻", YAO_LABEL[k]);
    text::lineCentered(FONT_UI22, buf, 120, 10, INK, PAPER);
    snprintf(buf, sizeof(buf), "第%s掷　共六掷", CN_NUM[k + 1]);
    text::lineCentered(FONT_SMALL13, buf, 120, 38, INK_SOFT, PAPER);
  } else {
    text::lineCentered(FONT_UI22, "六爻已成", 120, 10, INK, PAPER);
  }
}

static void drawHint(const char* s) {
  tft::fillRect(0, HINT_Y, tft::W, tft::H - HINT_Y, PAPER);
  text::lineCentered(FONT_SMALL13, s, 120, HINT_Y + 2, SEAL, PAPER);
}

void castScreen(const Cast& c) {
  tft::fillScreen(PAPER);
  drawCastHeader(c.count);
  drawCoins(nullptr);
  for (int i = 0; i < c.count; i++) drawProgressYao(c, i);
  drawHint(c.count < 6 ? "心中默念所问之事　按 Ａ 键掷钱" : "按 Ａ 键观卦");
}

void tossFrame(const Toss& t, uint32_t elapsed) {
  cvFill(PAPER);
  for (int j = 0; j < 3; j++) {
    uint32_t land = 420 + j * 80;
    if (elapsed >= land) {
      // 已落地：显示结果，再轻轻弹两下
      float since = (elapsed - land) / 1000.0f;
      float bounce = since < 0.2f ? 5 * sinf(since / 0.2f * PI) : 0;
      cvCoin(COIN_CX[j], COIN_CY - bounce, 1, t.coins[j]);
    } else {
      float p = elapsed / (float)land;
      float angle = elapsed * (0.026f + j * 0.004f) + j;
      float rise = 4 * p * (1 - p) * 18;  // 抛起再落下
      bool bei = ((int)(angle / PI)) & 1;
      cvCoin(COIN_CX[j], COIN_CY - rise, cosf(angle), bei);
    }
  }
  tft::pushBlock(CV_X, CV_Y, CV_W, CV_H, canvas);
}

void tossDone(const Cast& c, const Toss& t) {
  drawCoins(t.coins);
  tft::fillRect(0, RESULT_Y, tft::W, 26, PAPER);
  char buf[32];
  snprintf(buf, sizeof(buf), "%s　%s", divination::sumName(t.sum), divination::sumKind(t.sum));
  text::lineCentered(FONT_UI22, buf, 120, RESULT_Y, divination::isMoving(t.sum) ? MOVING : INK, PAPER);
  drawProgressYao(c, c.count - 1);
  drawCastHeader(c.count);
  drawHint(c.count < 6 ? "按 Ａ 键掷下一爻" : "按 Ａ 键观卦");
}

// ---------- 卦象画面 ----------
static void drawHexagram(int cx, uint8_t gua, uint8_t dong, bool marks) {
  const int w = 84, h = 11, top = 62, step = 21;
  int x = cx - w / 2;
  for (int i = 0; i < 6; i++) {
    int y = top + (5 - i) * step;
    bool mv = dong & (1 << i);
    drawYao(x, y, w, h, gua & (1 << i), mv ? MOVING : INK);
    if (marks && mv) text::line(FONT_SMALL13, (gua & (1 << i)) ? "○" : "×", x - 17, y - 1, MOVING, PAPER);
  }
}

// 卦题里空格后面的部分，如 "屯卦 九五" → "九五"
static const char* yaoName(const Ci* ci) {
  const char* sp = strchr(ci->title, ' ');
  return sp ? sp + 1 : ci->title;
}

void hexagramScreen(const Cast& c, const Ci* const sel[2], int nsel) {
  tft::fillScreen(PAPER);
  char buf[64];
  if (c.n == 0) {
    text::lineCentered(FONT_UI22, GUA_NAME[c.ben], 120, 14, INK, PAPER);
    drawHexagram(120, c.ben, 0, false);
    text::lineCentered(FONT_SMALL13, "本卦", 120, 194, INK_SOFT, PAPER);
  } else {
    snprintf(buf, sizeof(buf), "%s 之 %s", GUA_NAME[c.ben], GUA_NAME[c.bian]);
    text::lineCentered(FONT_UI22, buf, 120, 14, INK, PAPER);
    drawHexagram(70, c.ben, c.dong, true);
    drawHexagram(170, c.bian, c.dong, false);
    text::lineCentered(FONT_SMALL13, "本卦", 70, 194, INK_SOFT, PAPER);
    text::lineCentered(FONT_SMALL13, "变卦", 170, 194, INK_SOFT, PAPER);
  }

  // 动爻说明
  int y = 220;
  if (c.n == 0) {
    snprintf(buf, sizeof(buf), "六爻安静");
  } else if (c.n == 6) {
    snprintf(buf, sizeof(buf), "六爻皆动");
  } else if (c.n >= 4) {
    snprintf(buf, sizeof(buf), "%s爻动", CN_NUM[c.n]);
  } else {
    int len = snprintf(buf, sizeof(buf), "动爻：");
    bool first = true;
    for (int i = 0; i < 6; i++) {
      if (!(c.dong & (1 << i))) continue;
      len += snprintf(buf + len, sizeof(buf) - len, "%s%s", first ? "" : "、", yaoName(&CI_TABLE[c.ben][i + 1]));
      first = false;
    }
  }
  text::lineCentered(FONT_SMALL13, buf, 120, y, INK, PAPER);

  // 所占的辞
  y += 22;
  for (int k = 0; k < nsel; k++) {
    snprintf(buf, sizeof(buf), "%s%s%s", k == 0 ? "所占：" : "　　　", sel[k]->title,
             nsel > 1 ? (k == 0 ? "（主）" : "（次）") : "");
    text::lineCentered(FONT_SMALL13, buf, 120, y, INK, PAPER);
    y += 20;
  }
  drawHint("按 Ａ 键看签");
}

}  // namespace ui
