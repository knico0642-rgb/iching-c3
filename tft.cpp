#include "tft.h"
#include <SPI.h>
#include "pins.h"

namespace tft {

static uint8_t lineBuf[W * 2];

static void cmd(uint8_t c) {
  digitalWrite(PIN_TFT_DC, LOW);
  SPI.transfer(c);
  digitalWrite(PIN_TFT_DC, HIGH);
}

static void cmdData(uint8_t c, const uint8_t* d, size_t n) {
  cmd(c);
  if (n) SPI.writeBytes(d, n);
}

static void setWindow(int x0, int y0, int x1, int y1) {
  uint8_t ca[4] = {uint8_t(x0 >> 8), uint8_t(x0), uint8_t(x1 >> 8), uint8_t(x1)};
  uint8_t ra[4] = {uint8_t(y0 >> 8), uint8_t(y0), uint8_t(y1 >> 8), uint8_t(y1)};
  cmdData(0x2A, ca, 4);  // CASET
  cmdData(0x2B, ra, 4);  // RASET
  cmd(0x2C);             // RAMWR
}

uint16_t blend(uint16_t bg, uint16_t fg, uint8_t a) {
  if (a == 0) return bg;
  if (a >= 15) return fg;
  int br = bg >> 11, bgG = (bg >> 5) & 0x3F, bb = bg & 0x1F;
  int fr = fg >> 11, fgG = (fg >> 5) & 0x3F, fb = fg & 0x1F;
  int r = br + (fr - br) * a / 15;
  int g = bgG + (fgG - bgG) * a / 15;
  int b = bb + (fb - bb) * a / 15;
  return (r << 11) | (g << 5) | b;
}

void begin() {
  pinMode(PIN_TFT_DC, OUTPUT);
  pinMode(PIN_TFT_RST, OUTPUT);
  digitalWrite(PIN_TFT_DC, HIGH);

  // 背光先关着，等画好第一屏再打开
  ledcAttach(PIN_TFT_BL, 5000, 8);
  ledcWrite(PIN_TFT_BL, 0);

  SPI.begin(PIN_TFT_SCK, -1, PIN_TFT_MOSI, -1);
  // 没有 CS 引脚的 ST7789 模块需要 SPI 模式 3。屏幕是总线上唯一的设备，所以一直占用总线。
  // Wokwi 里模拟的是 ILI9341 屏（CS 接地），它要用模式 0。
  SPI.beginTransaction(SPISettings(TFT_SPI_HZ, MSBFIRST, WOKWI ? SPI_MODE0 : SPI_MODE3));

  digitalWrite(PIN_TFT_RST, HIGH);
  delay(10);
  digitalWrite(PIN_TFT_RST, LOW);
  delay(20);
  digitalWrite(PIN_TFT_RST, HIGH);
  delay(150);

  cmd(0x01);  // 软件复位
  delay(150);
  cmd(0x11);  // 退出睡眠
  delay(120);
  uint8_t colmod = 0x55;  // 16 位色
  cmdData(0x3A, &colmod, 1);
#if WOKWI
  uint8_t madctl = 0x48;  // ILI9341 竖屏：左右镜像 + BGR
  cmdData(0x36, &madctl, 1);
  cmd(0x20);              // 不反色
#else
  uint8_t madctl = TFT_BGR ? 0x08 : 0x00;  // 竖屏
  cmdData(0x36, &madctl, 1);
  cmd(TFT_INVERT ? 0x21 : 0x20);
#endif
  cmd(0x13);  // 正常显示
  delay(10);
  fillScreen(0);
  cmd(0x29);  // 开显示
  delay(20);
}

void setBacklight(uint8_t percent) {
  if (percent > 100) percent = 100;
  ledcWrite(PIN_TFT_BL, percent * 255 / 100);
}

void fillRect(int x, int y, int w, int h, uint16_t color) {
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > W) w = W - x;
  if (y + h > H) h = H - y;
  if (w <= 0 || h <= 0) return;
  for (int i = 0; i < w; i++) {
    lineBuf[2 * i] = color >> 8;
    lineBuf[2 * i + 1] = color & 0xFF;
  }
  setWindow(x, y, x + w - 1, y + h - 1);
  for (int r = 0; r < h; r++) SPI.writeBytes(lineBuf, w * 2);
}

void frame(int x, int y, int w, int h, int t, uint16_t c) {
  fillRect(x, y, w, t, c);
  fillRect(x, y + h - t, w, t, c);
  fillRect(x, y, t, h, c);
  fillRect(x + w - t, y, t, h, c);
}

void pushBlock(int x, int y, int w, int h, const uint16_t* px) {
  int sx = 0, sy = 0, cw = w, ch = h;
  if (x < 0) { sx = -x; cw += x; x = 0; }
  if (y < 0) { sy = -y; ch += y; y = 0; }
  if (x + cw > W) cw = W - x;
  if (y + ch > H) ch = H - y;
  if (cw <= 0 || ch <= 0) return;
  setWindow(x, y, x + cw - 1, y + ch - 1);
  for (int r = 0; r < ch; r++) {
    const uint16_t* src = px + (sy + r) * w + sx;
    for (int i = 0; i < cw; i++) {
      lineBuf[2 * i] = src[i] >> 8;
      lineBuf[2 * i + 1] = src[i] & 0xFF;
    }
    SPI.writeBytes(lineBuf, cw * 2);
  }
}

}  // namespace tft
