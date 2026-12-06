#pragma once
#include <stdint.h>

// 点阵字库：每个字是 size×size 的方格，4 位灰度（0=透明，15=全墨），
// 逐行存放，每字节两个像素，高 4 位在前。codes 按 Unicode 从小到大排列。
struct Font {
  uint8_t size;
  uint16_t count;
  const uint16_t* codes;
  const uint8_t* bits;
};

extern const Font FONT_COL24;    // 竖排原文
extern const Font FONT_COL19;
extern const Font FONT_COL15;
extern const Font FONT_HEAD26;   // 断辞
extern const Font FONT_HEAD22;
extern const Font FONT_UI22;     // 起卦、卦象画面
extern const Font FONT_SMALL13;  // 白话、卦题、提示
