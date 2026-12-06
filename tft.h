#pragma once
#include <Arduino.h>

// ST7789 240×320 屏幕的最小驱动（SPI，无 CS 引脚）
namespace tft {

constexpr int W = 240;
constexpr int H = 320;

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

// 在两种颜色之间混合，a = 0~15（0 全是 bg，15 全是 fg）
uint16_t blend(uint16_t bg, uint16_t fg, uint8_t a);

void begin();
void setBacklight(uint8_t percent);
void fillRect(int x, int y, int w, int h, uint16_t color);
inline void fillScreen(uint16_t color) { fillRect(0, 0, W, H, color); }
inline void hline(int x, int y, int w, uint16_t c) { fillRect(x, y, w, 1, c); }
inline void vline(int x, int y, int h, uint16_t c) { fillRect(x, y, 1, h, c); }
void frame(int x, int y, int w, int h, int thickness, uint16_t color);
// 把一块像素（每行 w 个，共 h 行）画到 (x, y)，超出屏幕的部分自动裁掉
void pushBlock(int x, int y, int w, int h, const uint16_t* pixels);

}  // namespace tft
