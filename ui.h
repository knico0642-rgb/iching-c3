#pragma once
#include "divination.h"

// 各个画面
namespace ui {

constexpr uint32_t TOSS_ANIM_MS = 900;  // 掷钱动画时长

void begin();
void bootScreen();                               // 开机：祝辞
void castScreen(const Cast& c);                  // 起卦画面（重画整屏）
void tossFrame(const Toss& t, uint32_t elapsed); // 掷钱动画的一帧
void tossDone(const Cast& c, const Toss& t);     // 动画结束：显示结果、画出这一爻
void hexagramScreen(const Cast& c, const Ci* const sel[2], int nsel);  // 卦象
void slipScreen(const Ci* ci, int index, int total);                   // 签

}  // namespace ui
