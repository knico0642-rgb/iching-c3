#include "sound.h"
#include "pins.h"

namespace sound {

struct Note {
  uint16_t at;    // 从开始算起的毫秒
  uint16_t freq;  // 0 = 静音
  uint8_t dur;    // 毫秒
};

static Note notes[24];
static int noteCount = 0;
static int nextNote = 0;
static uint32_t startMs = 0;
static uint32_t stopAt = 0;
static bool sounding = false;

static void silence() {
  if (sounding) {
    ledcDetach(PIN_BUZZER);
    sounding = false;
  }
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, HIGH);  // 低电平触发：高电平 = 不响、不耗电
}

static void beep(uint16_t freq) {
  if (!sounding) {
    ledcAttach(PIN_BUZZER, freq, 8);
    sounding = true;
  }
  ledcWriteTone(PIN_BUZZER, freq);
}

void begin() {
  silence();
}

static void start() {
  // 按开始时间排序
  for (int i = 1; i < noteCount; i++) {
    Note n = notes[i];
    int j = i - 1;
    while (j >= 0 && notes[j].at > n.at) { notes[j + 1] = notes[j]; j--; }
    notes[j + 1] = n;
  }
  nextNote = 0;
  stopAt = 0;
  startMs = millis();
  silence();
}

static void add(uint16_t at, uint16_t freq, uint8_t dur) {
  if (noteCount < (int)(sizeof(notes) / sizeof(notes[0]))) notes[noteCount++] = {at, freq, dur};
}

void coins(uint32_t seed) {
  noteCount = 0;
  // 三枚铜钱先后落地，每枚弹跳几下，间隔越来越短
  for (int c = 0; c < 3; c++) {
    seed = seed * 1664525u + 1013904223u;
    uint16_t t = 380 + c * 70 + (seed >> 24) % 50;
    static const uint8_t gaps[] = {0, 95, 60, 38, 24};
    static const uint8_t durs[] = {16, 11, 8, 6, 5};
    for (int b = 0; b < 5; b++) {
      t += gaps[b];
      seed = seed * 1664525u + 1013904223u;
      add(t, 3600 + (seed >> 22) % 1300, durs[b]);
    }
  }
  start();
}

void chime() {
  noteCount = 0;
  add(0, 1568, 90);    // G6
  add(120, 2093, 160); // C7
  start();
}

void click() {
  noteCount = 0;
  add(0, 2600, 6);
  start();
}

bool busy() {
  return nextNote < noteCount || sounding;
}

void update() {
  uint32_t now = millis() - startMs;
  if (sounding && now >= stopAt) silence();
  while (nextNote < noteCount && now >= notes[nextNote].at) {
    const Note& n = notes[nextNote++];
    if (n.freq) {
      beep(n.freq);
      stopAt = n.at + n.dur;
    }
  }
}

}  // namespace sound
