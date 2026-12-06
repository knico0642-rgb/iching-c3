#pragma once
// Wokwi 模拟器版本：由 tools/build_data.py --wokwi 自动改成 1，实机请保持 0
#define WOKWI 0

// ===== 接线（ESP32-C3 SuperMini）=====
// 避开了启动相关的 GPIO2、GPIO8、GPIO9

// 2.0 寸 ST7789 屏幕（7 针：GND VCC SCL SDA RES DC BLK，没有 CS）
#define PIN_TFT_SCK   4   // 屏 SCL
#define PIN_TFT_MOSI  6   // 屏 SDA
#define PIN_TFT_RST   10  // 屏 RES
#define PIN_TFT_DC    7   // 屏 DC
#define PIN_TFT_BL    1   // 屏 BLK（背光）

// 按键：一脚接 GPIO，对角的另一脚接 GND（使用内部上拉）
#define PIN_BTN_A     3   // 起卦 / 下一页
#define PIN_BTN_B     0   // 返回；长按：重新起卦

// 无源蜂鸣器模块（带三极管，低电平触发；VCC 接 3.3V）
#define PIN_BUZZER    5

// ===== 屏幕参数（颜色不对时改这里）=====
#define TFT_SPI_HZ    20000000  // 20MHz；杜邦线较长出现花屏时可改成 10000000
#define TFT_INVERT    1         // 颜色像底片一样反了，就把 1 改成 0
#define TFT_BGR       0         // 红色和蓝色对调了，就把 0 改成 1

// ===== 其他 =====
#define DIM_AFTER_MS  60000     // 多久不操作后调暗背光
#define LONG_PRESS_MS 800       // 长按判定时间
