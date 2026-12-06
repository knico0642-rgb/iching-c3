#pragma once
// 卦辞、爻辞数据（内容在 yijing_data.cpp，由 tools/build_data.py 生成）

// 一条“辞”，也就是一张签
struct Ci {
  const char* title;    // 卦题，如 "屯卦 九五"
  const char* cols;     // 原文，按句用 '|' 分隔，已去掉标点
  const char* head;     // 断辞短语，用 '|' 分隔；空字符串表示无断辞
  const char* headCls;  // 每个断辞短语的颜色类别（'0'~'5'），与 head 一一对应
  const char* baihua;   // 白话翻译，可能为空
};

// 卦的编号 0~63：第 0 位是初爻，第 5 位是上爻，阳爻为 1
extern const char* const GUA_NAME[64];
// CI_TABLE[卦][0] 是卦辞，CI_TABLE[卦][1..6] 是初爻到上爻的爻辞
extern const Ci CI_TABLE[64][7];
extern const Ci CI_YONG_JIU;  // 乾卦用九
extern const Ci CI_YONG_LIU;  // 坤卦用六
