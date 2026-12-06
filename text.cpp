#include "text.h"
#include "tft.h"

namespace text {

static uint16_t glyphBuf[26 * 26];

uint16_t next(const char*& s) {
  uint8_t c = *s;
  if (!c) return 0;
  if (c < 0x80) { s++; return c; }
  if ((c & 0xE0) == 0xC0 && s[1]) {
    uint16_t u = ((c & 0x1F) << 6) | (s[1] & 0x3F);
    s += 2;
    return u;
  }
  if ((c & 0xF0) == 0xE0 && s[1] && s[2]) {
    uint16_t u = ((c & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F);
    s += 3;
    return u;
  }
  s++;  // 不支持的编码，跳过
  return '?';
}

int length(const char* s) {
  int n = 0;
  while (next(s)) n++;
  return n;
}

static const uint8_t* find(const Font& f, uint16_t code) {
  int lo = 0, hi = f.count - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    uint16_t c = f.codes[mid];
    if (c == code) return f.bits + (size_t)mid * ((f.size * f.size + 1) / 2);
    if (c < code) lo = mid + 1; else hi = mid - 1;
  }
  return nullptr;
}

void glyph(const Font& f, uint16_t code, int x, int y, uint16_t fg, uint16_t bg) {
  const int s = f.size;
  const uint8_t* bits = find(f, code);
  uint16_t pal[16];
  for (int a = 0; a < 16; a++) pal[a] = tft::blend(bg, fg, a);
  if (bits) {
    for (int i = 0; i < s * s; i++) {
      uint8_t b = bits[i >> 1];
      glyphBuf[i] = pal[(i & 1) ? (b & 0x0F) : (b >> 4)];
    }
  } else {
    // 字库里没有这个字：画一个空心方框，方便发现问题
    for (int i = 0; i < s * s; i++) {
      int px = i % s, py = i / s;
      bool edge = px == 2 || px == s - 3 || py == 2 || py == s - 3;
      bool inside = px >= 2 && px <= s - 3 && py >= 2 && py <= s - 3;
      glyphBuf[i] = (edge && inside) ? pal[8] : bg;
    }
    Serial.printf("[text] 缺字 U+%04X（字号 %d）\n", code, s);
  }
  tft::pushBlock(x, y, s, s, glyphBuf);
}

void glyphInto(const Font& f, uint16_t code, uint16_t* buf, int bw, int bh, int x, int y, uint16_t fg) {
  const int s = f.size;
  const uint8_t* bits = find(f, code);
  if (!bits) return;
  for (int i = 0; i < s * s; i++) {
    int px = x + i % s, py = y + i / s;
    if (px < 0 || py < 0 || px >= bw || py >= bh) continue;
    uint8_t b = bits[i >> 1];
    uint8_t a = (i & 1) ? (b & 0x0F) : (b >> 4);
    if (a) buf[py * bw + px] = tft::blend(buf[py * bw + px], fg, a);
  }
}

static bool isPunct(uint16_t c) {
  static const uint16_t P[] = {0xFF0C, 0x3002, 0xFF1B, 0xFF1A, 0x3001, 0xFF01, 0xFF1F,
                               0x201C, 0x201D, 0x2018, 0x2019};  // ，。；：、！？“”‘’
  for (uint16_t p : P) if (c == p) return true;
  return false;
}

int line(const Font& f, const char* s, int x, int y, uint16_t fg, uint16_t bg) {
  while (uint16_t c = next(s)) {
    if (c == ' ') {
      tft::fillRect(x, y, f.size / 2, f.size, bg);
      x += f.size / 2;
      continue;
    }
    glyph(f, c, x, y, fg, bg);
    x += f.size;
  }
  return x;
}

int lineWidth(const Font& f, const char* s) {
  int w = 0;
  while (uint16_t c = next(s)) w += (c == ' ') ? f.size / 2 : f.size;
  return w;
}

void lineCentered(const Font& f, const char* s, int cx, int y, uint16_t fg, uint16_t bg) {
  line(f, s, cx - lineWidth(f, s) / 2, y, fg, bg);
}

void vertical(const Font& f, const char* s, int count, int x, int y, uint16_t fg, uint16_t bg) {
  while (count != 0) {
    const char* before = s;
    uint16_t c = next(s);
    if (!c || c == '|') { s = before; break; }
    if (c == ' ') {
      y += f.size / 2;  // 空格在竖排里是半个字的空隙
    } else {
      glyph(f, c, x, y, fg, bg);
      y += f.size;
    }
    if (count > 0) count--;
  }
}

int wrapped(const Font& f, const char* s, int x, int y, int width, int lineH, int maxLines,
            uint16_t fg, uint16_t bg) {
  const int perLine = width / f.size;
  int lines = 1, col = 0, cx = x;
  while (uint16_t c = next(s)) {
    if (col >= perLine && !isPunct(c)) {
      if (lines >= maxLines) break;
      lines++;
      col = 0;
      cx = x;
      y += lineH;
    }
    glyph(f, c, cx, y, fg, bg);
    cx += f.size;
    col++;
  }
  return lines;
}

}  // namespace text
