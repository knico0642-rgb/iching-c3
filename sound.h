#pragma once
#include <Arduino.h>

// 无源蜂鸣器：不阻塞的简单音序器（低电平触发模块，静音时引脚保持高电平）
namespace sound {

void begin();
void update();                   // 在 loop() 里不停调用
void coins(uint32_t seed);       // 三枚铜钱落地、弹跳的“叮叮”声
void chime();                    // 六爻掷完时的提示音
void click();                    // 翻页的轻响
bool busy();

}  // namespace sound
