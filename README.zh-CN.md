# iching-c3 · 六爻起卦器

[English](README.md) | **简体中文**

一个装在口袋里的六爻起卦小设备：按 6 次按键掷出一卦，按朱熹变占法选出要读的卦辞或爻辞，并仿照寺庙签纸的样子，用竖排文字显示在屏幕上。

> 🚧 **开发中**：固件已完成，可以在 Wokwi 模拟器里运行；面包板版已在实机上跑通；PCB 初版已画好，正在等板。

## 功能

### 因时起卦

每按一次按键掷一爻。结果由按下那一刻的微秒时间，混合芯片的硬件随机数决定，早按一微秒，结果就可能不同。

```cpp
// divination.cpp
void begin() {
  bootloader_random_enable();  // 不开 WiFi 时，打开模数转换器的热噪声，esp_random() 才是真随机
}

Toss toss(uint32_t pressMicros) {
  uint32_t seed = mix32(pressMicros ^ esp_random());  // “时” 混合硬件噪声，再打散
  ...
}
```

### 钱筮法

每爻掷三枚铜钱（1 = 背，0 = 字），三枚之和就是重、拆、单、交，分别对应老阳、少阴、少阳、老阴。老阳、老阴是动爻，在变卦里阴阳互换。

```cpp
// divination.cpp
for (int i = 0; i < 3; i++) {
  t.coins[i] = (seed >> i) & 1;  // 取三个二进制位当三枚铜钱
  t.sum += t.coins[i];           // 0 交  1 单  2 拆  3 重
}

// 掷满 6 爻后算出本卦、变卦（第 0 位是初爻，阳为 1）
bool yang   = isYang(c.sum[i]);    // 重、单为阳
bool moving = isMoving(c.sum[i]);  // 重、交为动
if (yang)           c.ben  |= 1 << i;
if (yang != moving) c.bian |= 1 << i;  // 动爻阴阳互换
```

### 朱熹变占法

根据动爻的数量（0–6），按《易学启蒙》的规则选出要读的辞，`out[0]` 为主。规则与 chgdiv6 一致。

```cpp
// divination.cpp
switch (c.n) {  // 动爻数
  case 0: out[0] = guaci(c.ben);              return 1;  // 本卦卦辞
  case 1: out[0] = yao(c.ben, moving[0]);     return 1;  // 本卦动爻
  case 2: out[0] = yao(c.ben, moving[1]);                // 两动爻，上爻为主
          out[1] = yao(c.ben, moving[0]);     return 2;
  case 3: ...  // 本卦、变卦卦辞；初爻不动以本卦为主，初爻动以变卦为主
  case 4: out[0] = yao(c.bian, still[0]);                // 变卦两不动爻，下爻为主
          out[1] = yao(c.bian, still[1]);     return 2;
  case 5: out[0] = yao(c.bian, still[0]);     return 1;  // 变卦不动爻
  default: ...  // 变卦卦辞；乾用九，坤用六
}
```

### 断辞

从原文里摘出带吉、凶、悔、吝、厉、无咎的短语，连同前面的限定词一起显示，比如“安贞吉”“征凶”，并按类别上色。原文没有断辞的，显示“无断辞”。

```python
# tools/build_data.py（长的词放前面，保证“无咎”不会被当成“咎”）
KEYWORDS = [
    ("元吉", 0), ("大吉", 0),
    ("无大咎", 2), ("无咎", 2), ("匪咎", 2), ("何咎", 2), ("悔亡", 2), ("无悔", 2),
    ("吉", 1), ("咎", 3), ("悔", 3), ("吝", 3), ("厉", 4), ("凶", 5),
]
```

```cpp
// ui.cpp：0 元吉/大吉  1 吉  2 无咎/悔亡  3 悔/吝  4 厉  5 凶  6 无断辞
static const uint16_t HEAD_COLOR[7] = {
  rgb(200, 30, 30), rgb(178, 34, 34), rgb(107, 102, 96), rgb(176, 110, 20),
  rgb(194, 87, 26), rgb(90, 40, 110), rgb(140, 134, 126),
};
```

要手动指定某条的断辞，就在 `data/yijing.tsv` 的 `duanci` 列里填写，多个短语用 `|` 分隔；填 `-` 表示无断辞。

### 寺庙签风格排版

原文按句子分列，从右往左竖排，不显示标点。字号会自动从 24 → 19 → 15 缩小，直到一屏放得下。框外附一句白话翻译。

```cpp
// ui.cpp：原文竖排，从右往左
for (int i = 0; i < n; i++) {
  int gx = (int)(AREA_RIGHT - colW * (i + 0.5f) - f.size / 2.0f + 0.5f);  // 第 i 列的横坐标
  text::vertical(f, runs[i].p, runs[i].n, gx, TEXT_TOP, INK, PAPER);    // 从上往下画一列字
}
```

白话翻译放在 `data/yijing.tsv` 的 `baihua` 列，改完后运行 `tools/build_data.py` 重新生成即可。

### 铜钱声

用蜂鸣器模拟三枚铜钱先后落地，每枚弹跳几下，间隔越来越短。

```cpp
// sound.cpp
for (int c = 0; c < 3; c++) {                            // 三枚铜钱
  uint16_t t = 380 + c * 70 + (seed >> 24) % 50;         // 落地时间，略带随机
  static const uint8_t gaps[] = {0, 95, 60, 38, 24};     // 每次弹跳的间隔越来越短
  static const uint8_t durs[] = {16, 11, 8, 6, 5};       // 声音越来越短
  for (int b = 0; b < 5; b++) {
    t += gaps[b];
    add(t, 3600 + (seed >> 22) % 1300, durs[b]);         // 3600–4900Hz 的“叮”
  }
}
```

蜂鸣器模块是低电平触发，不响的时候要保持高电平，否则会一直耗电：

```cpp
digitalWrite(PIN_BUZZER, HIGH);  // 高电平 = 不响、不耗电
```

## 硬件

| 零件 | 说明 | 参考价 |
|---|---|---|
| ESP32-C3 SuperMini | 主控 | 约 ¥13 |
| 2.0 寸 TFT（ST7789，240×320，SPI，7 针模块） | 显示 | 约 ¥13 |
| 轻触按键 ×2 | A：起卦 / 翻页；B：返回 / 长按重新起卦 | 约 ¥1 |
| 无源蜂鸣器模块（带三极管，低电平触发） | 铜钱声 | 约 ¥1.4 |
| 面包板、杜邦线 | 不需要焊接 | — |

## 接线

| 零件引脚 | ESP32-C3 |
|---|---|
| 屏 VCC / GND | 3V3 / GND |
| 屏 SCL | GPIO4 |
| 屏 SDA | GPIO6 |
| 屏 RES | GPIO10 |
| 屏 DC | GPIO7 |
| 屏 BLK | GPIO1 |
| 按键 A | GPIO3 ↔ GND |
| 按键 B | GPIO0 ↔ GND |
| 蜂鸣器 I/O | GPIO5 |
| 蜂鸣器 VCC / GND | **3.3V** / GND（不要接 5V） |

## 编译与上传

不需要安装任何第三方库：屏幕驱动和中文字库都在项目里。

1. 用 Arduino IDE 打开 `iching_c3.ino`。
2. 开发板选 **ESP32C3 Dev Module**，**USB CDC On Boot** 选 **Enabled**，分区保持默认即可。
3. 上传。打开串口监视器（115200）可以看到每一爻的按键时间和三枚铜钱的结果。

屏幕颜色不对时，改 `pins.h` 里的 `TFT_INVERT`（颜色像底片）或 `TFT_BGR`（红蓝对调）。

## 在 Wokwi 模拟器里试玩

没有硬件也可以在 [Wokwi](https://wokwi.com) 网页版里运行。模拟器里用 ILI9341 屏代替 ST7789（CS 接地），竖排原文统一用 15 号字，其余和实机一样。

1. 在仓库根目录运行 `python tools/build_data.py --wokwi`，生成 `build/wokwi/` 下的 5 个文件。
2. 打开 <https://wokwi.com/projects/new/esp32-c3>。
3. 点编辑器标签栏右边的 ▾ → **Upload file(s)...**，选中 `build/wokwi/` 里的全部 5 个文件。上传后确认 `sketch.ino` 第一行是“由 tools/build_data.py --wokwi 自动合并生成”；如果还是 Wokwi 自带的示例，就把我们的 `sketch.ino` 和 `diagram.json` 内容分别全选粘贴进去。
4. 点绿色的 ▶ 开始模拟。第一次编译大约需要一分钟。点模拟画面后，键盘 **A**、**B** 两个键对应两个按键。

## 项目结构

| 路径 | 内容 |
|---|---|
| `iching_c3.ino` | 主程序：按键、状态切换 |
| `divination.*` | 起卦算法：掷钱、本卦变卦、朱熹变占法 |
| `ui.*` | 各个画面：祝辞、掷钱动画、卦象、签 |
| `text.*`、`tft.*` | 中文点阵显示、ST7789 屏幕驱动 |
| `sound.*` | 蜂鸣器铜钱声 |
| `data/yijing.tsv` | 卦辞爻辞、断辞、白话（**要改内容就改这里**） |
| `tools/build_data.py` | 由 `data/yijing.tsv` 和思源宋体生成 `src/generated/` 下的数据和字库 |
| `tools/preview.py` | 在电脑上把各个画面画成 PNG，输出到 `build/preview/` |
| `hardware/` | 嘉立创EDA 的 PCB 工程和 1:1 纸样 |

## 起卦算法

1. 按 6 次按键，从初爻掷到上爻。每次掷三枚铜钱：

   | 三枚之和 | 名称 | 本卦 | 变卦 | 动爻 | 概率 |
   |---|---|---|---|---|---|
   | 3 | 重（老阳） | 阳 | 阴 | 是 | 1/8 |
   | 2 | 拆（少阴） | 阴 | 阴 | 否 | 3/8 |
   | 1 | 单（少阳） | 阳 | 阳 | 否 | 3/8 |
   | 0 | 交（老阴） | 阴 | 阳 | 是 | 1/8 |

2. 按动爻的数量选辞（朱熹《易学启蒙》）：

   | 动爻数 | 读哪条 | 以哪条为主 |
   |---|---|---|
   | 0 | 本卦卦辞 | — |
   | 1 | 本卦那个动爻的爻辞 | — |
   | 2 | 本卦两个动爻的爻辞 | 上面那爻 |
   | 3 | 本卦卦辞 + 变卦卦辞 | 初爻不动以本卦为主，初爻动以变卦为主 |
   | 4 | 变卦两个不动爻的爻辞 | 下面那爻 |
   | 5 | 变卦那个不动爻的爻辞 | — |
   | 6 | 变卦卦辞（乾读“用九”，坤读“用六”） | — |

## 致谢与许可

- 起卦算法和卦辞、爻辞文本表，参考并改编自陈志豪（兰州大学）的 Stata 程序包 chgdiv6（[GitHub](https://github.com/chenshaoxuemei/chgdiv6) · [Gitee](https://gitee.com/chenshaoxuemei/chgdiv6)；木兰宽松许可证 v2）。详见 [NOTICE](NOTICE)。
- 《周易》原文属于公有领域。白话翻译由本项目自行撰写。
- 屏幕上的字形取自思源宋体 Noto Serif SC（SIL Open Font License 1.1），只包含用到的字。
- 本项目使用 [木兰宽松许可证，第2版](LICENSE)。

> 心诚则灵，无疑不卜，事在人为。本项目仅供娱乐和自我反思，请不要拿它来代替重要决定。
