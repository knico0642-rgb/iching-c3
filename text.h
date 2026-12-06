#pragma once
#include <Arduino.h>
#include "src/generated/font_data.h"

// 用点阵字库画中文
namespace text {

// 读出 UTF-8 字符串中的下一个字，并把指针往后移；到结尾返回 0
uint16_t next(const char*& s);
// 字数（不含结尾）
int length(const char* s);
// 画一个字，左上角在 (x, y)
void glyph(const Font& f, uint16_t code, int x, int y, uint16_t fg, uint16_t bg);
// 把一个字画进内存里的像素块（与原有像素混合），用于画布
void glyphInto(const Font& f, uint16_t code, uint16_t* buf, int bw, int bh, int x, int y, uint16_t fg);
// 横排一行，返回画完后的 x；ASCII 空格占半个字宽
int line(const Font& f, const char* s, int x, int y, uint16_t fg, uint16_t bg);
int lineWidth(const Font& f, const char* s);
void lineCentered(const Font& f, const char* s, int cx, int y, uint16_t fg, uint16_t bg);
// 竖排，从 (x, y) 往下画 count 个字（count < 0 表示画到结尾或遇到 '|'）
void vertical(const Font& f, const char* s, int count, int x, int y, uint16_t fg, uint16_t bg);
// 自动换行（标点可以悬挂在行尾），返回用了几行
int wrapped(const Font& f, const char* s, int x, int y, int width, int lineH, int maxLines,
            uint16_t fg, uint16_t bg);

}  // namespace text
