#pragma once
#include <Arduino.h>
#include "src/generated/yijing_data.h"

// 起卦算法：因时起卦 + 钱筮法 + 朱熹变占法（规则与 chgdiv6 一致）

// 掷一爻的结果：三枚铜钱之和
//   3 = 重（老阳，动）  2 = 拆（少阴）  1 = 单（少阳）  0 = 交（老阴，动）
struct Toss {
  uint32_t micros;   // 按下那一刻
  uint8_t coins[3];  // 1 = 背，0 = 字
  uint8_t sum;
};

struct Cast {
  uint8_t sum[6];  // sum[0] 是初爻
  int count;       // 已经掷了几爻
  uint8_t ben;     // 本卦（第 0 位是初爻，阳为 1）
  uint8_t bian;    // 变卦
  uint8_t dong;    // 动爻（动的位置为 1）
  uint8_t n;       // 动爻数
};

namespace divination {

void begin();                     // 打开芯片的硬件噪声源
Toss toss(uint32_t pressMicros);  // 按下按键那一刻掷三枚铜钱
void reset(Cast& c);
void add(Cast& c, uint8_t sum);   // 记录一爻；掷满 6 爻后自动算出本卦、变卦
bool isYang(uint8_t sum);         // 本卦这一爻是不是阳
bool isMoving(uint8_t sum);
const char* sumName(uint8_t sum);  // 重 / 拆 / 单 / 交
const char* sumKind(uint8_t sum);  // 老阳 / 少阴 / 少阳 / 老阴

// 朱熹变占法：选出要读的辞，out[0] 为主。返回条数（1 或 2）
int select(const Cast& c, const Ci* out[2]);

}  // namespace divination
