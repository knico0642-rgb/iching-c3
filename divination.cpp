#include "divination.h"
#include "bootloader_random.h"

namespace divination {

void begin() {
  // 没开 WiFi/蓝牙时，esp_random() 需要打开这个噪声源（模数转换器的热噪声）才是真随机
  bootloader_random_enable();
}

// 把 32 位数充分打散，让每一位都均匀
static uint32_t mix32(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7FEB352Du;
  x ^= x >> 15;
  x *= 0x846CA68Bu;
  x ^= x >> 16;
  return x;
}

Toss toss(uint32_t pressMicros) {
  Toss t;
  t.micros = pressMicros;
  uint32_t seed = mix32(pressMicros ^ esp_random());  // “时” 混合硬件噪声
  t.sum = 0;
  for (int i = 0; i < 3; i++) {
    t.coins[i] = (seed >> i) & 1;
    t.sum += t.coins[i];
  }
  return t;
}

bool isYang(uint8_t sum) { return sum == 3 || sum == 1; }
bool isMoving(uint8_t sum) { return sum == 3 || sum == 0; }

const char* sumName(uint8_t sum) {
  static const char* const N[4] = {"交", "单", "拆", "重"};
  return N[sum & 3];
}

const char* sumKind(uint8_t sum) {
  static const char* const K[4] = {"老阴", "少阳", "少阴", "老阳"};
  return K[sum & 3];
}

void reset(Cast& c) {
  memset(&c, 0, sizeof(c));
}

void add(Cast& c, uint8_t sum) {
  if (c.count >= 6) return;
  c.sum[c.count++] = sum;
  if (c.count < 6) return;
  c.ben = c.bian = c.dong = c.n = 0;
  for (int i = 0; i < 6; i++) {
    bool yang = isYang(c.sum[i]);
    bool moving = isMoving(c.sum[i]);
    if (yang) c.ben |= 1 << i;
    if (yang != moving) c.bian |= 1 << i;  // 动爻阴阳互换
    if (moving) { c.dong |= 1 << i; c.n++; }
  }
}

// 第 i 爻（0=初爻）在 CI_TABLE 里的位置是 i+1
static const Ci* yao(uint8_t gua, int i) { return &CI_TABLE[gua][i + 1]; }
static const Ci* guaci(uint8_t gua) { return &CI_TABLE[gua][0]; }

int select(const Cast& c, const Ci* out[2]) {
  int moving[6], still[6], nm = 0, ns = 0;
  for (int i = 0; i < 6; i++) {
    if (c.dong & (1 << i)) moving[nm++] = i; else still[ns++] = i;
  }
  switch (c.n) {
    case 0:  // 六爻安静：本卦卦辞
      out[0] = guaci(c.ben);
      return 1;
    case 1:  // 一爻动：本卦动爻爻辞
      out[0] = yao(c.ben, moving[0]);
      return 1;
    case 2:  // 二爻动：本卦两动爻爻辞，以上爻为主
      out[0] = yao(c.ben, moving[1]);
      out[1] = yao(c.ben, moving[0]);
      return 2;
    case 3:  // 三爻动：本卦、变卦卦辞；初爻不动以本卦为主，初爻动以变卦为主
      if (!(c.dong & 1)) { out[0] = guaci(c.ben); out[1] = guaci(c.bian); }
      else               { out[0] = guaci(c.bian); out[1] = guaci(c.ben); }
      return 2;
    case 4:  // 四爻动：变卦两不动爻爻辞，以下爻为主
      out[0] = yao(c.bian, still[0]);
      out[1] = yao(c.bian, still[1]);
      return 2;
    case 5:  // 五爻动：变卦不动爻爻辞
      out[0] = yao(c.bian, still[0]);
      return 1;
    default:  // 六爻皆动：变卦卦辞；乾用九，坤用六
      if (c.ben == 63) out[0] = &CI_YONG_JIU;
      else if (c.ben == 0) out[0] = &CI_YONG_LIU;
      else out[0] = guaci(c.bian);
      return 1;
  }
}

}  // namespace divination
