// iching-c3 · 六爻起卦器
// ESP32-C3 SuperMini + 2.0 寸 ST7789 + 两个按键 + 无源蜂鸣器
//
// 操作：
//   开机祝辞 → 按 A 进入起卦 → 按 A 六次（每次掷一爻）→ 按 A 观卦 → 按 A 看签（有两张时再按 A 翻页）
//   B 短按：返回上一步    B 长按：随时重新开始
//
// Arduino IDE 设置：开发板选 “ESP32C3 Dev Module”，USB CDC On Boot 选 “Enabled”。
//
// Copyright (c) 2026 knico0642-rgb
// iching-c3 is licensed under Mulan PSL v2. See LICENSE and NOTICE.

#include "pins.h"
#include "tft.h"
#include "sound.h"
#include "divination.h"
#include "ui.h"

// ---------- 按键 ----------
enum BtnEvent { NONE, SHORT_PRESS, LONG_PRESS };

struct Button {
  uint8_t pin;
  bool stable = false;      // 去抖后的状态（true = 按下）
  bool lastRaw = false;
  uint32_t changedAt = 0;
  uint32_t pressedAt = 0;
  uint32_t pressedMicros = 0;
  bool longFired = false;

  void begin(uint8_t p) {
    pin = p;
    pinMode(pin, INPUT_PULLUP);
  }

  BtnEvent update() {
    bool raw = digitalRead(pin) == LOW;
    uint32_t now = millis();
    if (raw != lastRaw) {
      lastRaw = raw;
      changedAt = now;
      if (raw && !stable) pressedMicros = micros();  // 记下按下的那一刻（“时”）
    }
    if (now - changedAt < 25) return NONE;  // 去抖
    if (raw != stable) {
      stable = raw;
      if (stable) {
        pressedAt = now;
        longFired = false;
      } else if (!longFired) {
        return SHORT_PRESS;
      }
    }
    if (stable && !longFired && now - pressedAt >= LONG_PRESS_MS) {
      longFired = true;
      return LONG_PRESS;
    }
    return NONE;
  }
};

static Button btnA, btnB;

// ---------- 状态 ----------
enum State { BOOT, CASTING, TOSSING, HEXAGRAM, SLIP };
static State state = BOOT;

static Cast cast;
static Toss lastToss;
static uint32_t tossStart = 0;
static uint32_t lastFrame = 0;
static const Ci* selected[2];
static int selectedCount = 0;
static int slipIndex = 0;

static uint32_t lastInput = 0;
static bool dimmed = false;

static void goBoot() {
  state = BOOT;
  divination::reset(cast);
  ui::bootScreen();
}

static void goCasting() {
  state = CASTING;
  ui::castScreen(cast);
}

static void goHexagram() {
  state = HEXAGRAM;
  selectedCount = divination::select(cast, selected);
  Serial.printf("[卦] 本卦 %s(%d) 之 %s(%d)，动爻 %d 个\n", GUA_NAME[cast.ben], cast.ben,
                GUA_NAME[cast.bian], cast.bian, cast.n);
  for (int i = 0; i < selectedCount; i++) Serial.printf("[卦] 所占%s：%s\n", i ? "（次）" : "（主）", selected[i]->title);
  ui::hexagramScreen(cast, selected, selectedCount);
}

static void goSlip(int index) {
  state = SLIP;
  slipIndex = index;
  sound::click();
  ui::slipScreen(selected[index], index, selectedCount);
}

static void startToss(uint32_t pressMicros) {
  lastToss = divination::toss(pressMicros);
  Serial.printf("[掷] 第%d爻 t=%lu 铜钱=%d%d%d 和=%d %s\n", cast.count + 1, (unsigned long)pressMicros,
                lastToss.coins[0], lastToss.coins[1], lastToss.coins[2], lastToss.sum,
                divination::sumName(lastToss.sum));
  state = TOSSING;
  tossStart = millis();
  lastFrame = 0;
  sound::coins(pressMicros ^ esp_random());
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\niching-c3 · 六爻起卦器");

  btnA.begin(PIN_BTN_A);
  btnB.begin(PIN_BTN_B);
  sound::begin();
  divination::begin();
  tft::begin();
  ui::begin();

  goBoot();
  tft::setBacklight(100);
  lastInput = millis();
}

void loop() {
  sound::update();
  BtnEvent a = btnA.update();
  BtnEvent b = btnB.update();
  uint32_t now = millis();

  // 背光：久不操作就调暗；调暗时按键只用来唤醒
  if (a != NONE || b != NONE) {
    lastInput = now;
    if (dimmed) {
      dimmed = false;
      tft::setBacklight(100);
      return;
    }
  } else if (!dimmed && now - lastInput > DIM_AFTER_MS) {
    dimmed = true;
    tft::setBacklight(10);
  }

  if (b == LONG_PRESS) {  // 随时重新开始
    goBoot();
    return;
  }

  switch (state) {
    case BOOT:
      if (a == SHORT_PRESS) goCasting();
      break;

    case CASTING:
      if (a == SHORT_PRESS) {
        if (cast.count < 6) startToss(btnA.pressedMicros);
        else goHexagram();
      } else if (b == SHORT_PRESS) {
        goBoot();
      }
      break;

    case TOSSING: {
      uint32_t elapsed = now - tossStart;
      if (elapsed < ui::TOSS_ANIM_MS) {
        if (now - lastFrame >= 30) {
          lastFrame = now;
          ui::tossFrame(lastToss, elapsed);
        }
      } else {
        divination::add(cast, lastToss.sum);
        ui::tossDone(cast, lastToss);
        if (cast.count == 6) sound::chime();
        state = CASTING;
      }
      break;  // 动画期间不理会按键
    }

    case HEXAGRAM:
      if (a == SHORT_PRESS) goSlip(0);
      else if (b == SHORT_PRESS) goCasting();
      break;

    case SLIP:
      if (a == SHORT_PRESS) {
        if (slipIndex + 1 < selectedCount) goSlip(slipIndex + 1);
        else goHexagram();
      } else if (b == SHORT_PRESS) {
        if (slipIndex > 0) goSlip(slipIndex - 1);
        else goHexagram();
      }
      break;
  }
}
