# iching-c3 · Pocket I Ching Caster

**English** | [简体中文](README.zh-CN.md)

A pocket-sized device for casting an I Ching (Yijing) hexagram. Press a button six times to throw the coins for six lines. The device then picks the judgment or line statement to read with Zhu Xi's rules, and shows it in vertical Chinese text, styled like a temple fortune slip.

> 🚧 **Work in progress**: the firmware is done and runs in the Wokwi simulator. The breadboard version works on real hardware. The first PCB is designed and on order.

## Features

### Casting by the moment

Each button press throws one line. The result comes from the microsecond the button was pressed, mixed with the chip's hardware random number generator. Press one microsecond earlier and the result may differ.

```cpp
// divination.cpp
void begin() {
  bootloader_random_enable();  // Without WiFi, turn on the ADC thermal-noise source so esp_random() is truly random
}

Toss toss(uint32_t pressMicros) {
  uint32_t seed = mix32(pressMicros ^ esp_random());  // the press moment mixed with hardware noise, then scrambled
  ...
}
```

### Three-coin method

Each line is cast with three coins (1 = back, 0 = inscribed side). The sum of the three coins gives one of four results: old yang, young yin, young yang, or old yin. Old yang and old yin are moving lines and flip in the resulting hexagram.

```cpp
// divination.cpp
for (int i = 0; i < 3; i++) {
  t.coins[i] = (seed >> i) & 1;  // three random bits are the three coins
  t.sum += t.coins[i];           // 0 old yin  1 young yang  2 young yin  3 old yang
}

// After six lines, build the primary and resulting hexagrams (bit 0 = bottom line, yang = 1)
bool yang   = isYang(c.sum[i]);    // sums 3 and 1 are yang
bool moving = isMoving(c.sum[i]);  // sums 3 and 0 are moving
if (yang)           c.ben  |= 1 << i;
if (yang != moving) c.bian |= 1 << i;  // moving lines flip
```

### Zhu Xi's reading rules

Which text to read depends on how many lines are moving (0–6), following Zhu Xi's *Yixue Qimeng* (《易学启蒙》). `out[0]` is the main reading. The rules are the same as in chgdiv6.

```cpp
// divination.cpp
switch (c.n) {  // number of moving lines
  case 0: out[0] = guaci(c.ben);              return 1;  // primary hexagram's judgment
  case 1: out[0] = yao(c.ben, moving[0]);     return 1;  // the moving line
  case 2: out[0] = yao(c.ben, moving[1]);                // two moving lines, upper one first
          out[1] = yao(c.ben, moving[0]);     return 2;
  case 3: ...  // both judgments; primary first if the bottom line is still, otherwise resulting first
  case 4: out[0] = yao(c.bian, still[0]);                // resulting hexagram's two still lines, lower first
          out[1] = yao(c.bian, still[1]);     return 2;
  case 5: out[0] = yao(c.bian, still[0]);     return 1;  // resulting hexagram's still line
  default: ...  // resulting hexagram's judgment; Qian reads "use nines", Kun reads "use sixes"
}
```

### Verdict words

The phrases in the original text that carry a verdict word (吉 good fortune, 凶 misfortune, 悔 regret, 吝 humiliation, 厉 danger, 无咎 no blame) are shown in large colored type, together with their qualifiers, such as 安贞吉 or 征凶. Texts with no verdict word show 无断辞 ("no verdict").

```python
# tools/build_data.py (longer words first, so 无咎 is not matched as 咎)
KEYWORDS = [
    ("元吉", 0), ("大吉", 0),
    ("无大咎", 2), ("无咎", 2), ("匪咎", 2), ("何咎", 2), ("悔亡", 2), ("无悔", 2),
    ("吉", 1), ("咎", 3), ("悔", 3), ("吝", 3), ("厉", 4), ("凶", 5),
]
```

```cpp
// ui.cpp: 0 great fortune  1 fortune  2 no blame  3 regret/humiliation  4 danger  5 misfortune  6 none
static const uint16_t HEAD_COLOR[7] = {
  rgb(200, 30, 30), rgb(178, 34, 34), rgb(107, 102, 96), rgb(176, 110, 20),
  rgb(194, 87, 26), rgb(90, 40, 110), rgb(140, 134, 126),
};
```

To set the verdict for a text by hand, fill in the `duanci` column of `data/yijing.tsv`. Separate phrases with `|`, or write `-` for no verdict.

### Temple fortune slip layout

The original text is split into phrases, one per column, and written vertically from right to left without punctuation. The font shrinks from 24 → 19 → 15 px until the text fits on one screen. A one-sentence plain Chinese translation is shown below the frame.

```cpp
// ui.cpp: vertical text, right to left
for (int i = 0; i < n; i++) {
  int gx = (int)(AREA_RIGHT - colW * (i + 0.5f) - f.size / 2.0f + 0.5f);  // x position of column i
  text::vertical(f, runs[i].p, runs[i].n, gx, TEXT_TOP, INK, PAPER);    // draw one column top to bottom
}
```

The plain translations live in the `baihua` column of `data/yijing.tsv`. After editing, run `tools/build_data.py` to regenerate the data.

### Coin sound

A buzzer imitates three coins landing one after another, each bouncing a few times with shorter and shorter gaps.

```cpp
// sound.cpp
for (int c = 0; c < 3; c++) {                            // three coins
  uint16_t t = 380 + c * 70 + (seed >> 24) % 50;         // landing time, slightly random
  static const uint8_t gaps[] = {0, 95, 60, 38, 24};     // each bounce comes sooner
  static const uint8_t durs[] = {16, 11, 8, 6, 5};       // and is shorter
  for (int b = 0; b < 5; b++) {
    t += gaps[b];
    add(t, 3600 + (seed >> 22) % 1300, durs[b]);         // a 3600–4900 Hz "ting"
  }
}
```

The buzzer module is active-low, so the pin is held HIGH when silent; otherwise it draws current all the time:

```cpp
digitalWrite(PIN_BUZZER, HIGH);  // HIGH = silent, no current
```

## Hardware

| Part | Purpose | Approx. price |
|---|---|---|
| ESP32-C3 SuperMini | Microcontroller | ¥13 |
| 2.0" TFT (ST7789, 240×320, SPI, 7-pin module) | Display | ¥13 |
| Tactile buttons ×2 | A: cast / next page; B: back / long press to restart | ¥1 |
| Passive buzzer module (transistor, active-low) | Coin sound | ¥1.4 |
| Breadboard, jumper wires | No soldering needed | — |

## Wiring

| Part pin | ESP32-C3 |
|---|---|
| Screen VCC / GND | 3V3 / GND |
| Screen SCL | GPIO4 |
| Screen SDA | GPIO6 |
| Screen RES | GPIO10 |
| Screen DC | GPIO7 |
| Screen BLK | GPIO1 |
| Button A | GPIO3 ↔ GND |
| Button B | GPIO0 ↔ GND |
| Buzzer I/O | GPIO5 |
| Buzzer VCC / GND | **3.3V** / GND (not 5V) |

## Build and upload

No third-party libraries are needed: the display driver and the Chinese font are included in the project.

1. Open `iching_c3.ino` in the Arduino IDE.
2. Select **ESP32C3 Dev Module**, set **USB CDC On Boot** to **Enabled**, and keep the default partition scheme.
3. Upload. The serial monitor (115200 baud) shows the press time and the three coins for every line.

If the colors look wrong, change `TFT_INVERT` (colors look like a photo negative) or `TFT_BGR` (red and blue swapped) in `pins.h`.

## Try it in the Wokwi simulator

You can run it without hardware in [Wokwi](https://wokwi.com). The simulator uses an ILI9341 screen instead of the ST7789 (with CS tied to ground), and the vertical text always uses the 15 px font. Everything else is the same as on the real device.

1. In the repository root, run `python tools/build_data.py --wokwi`. This creates 5 files in `build/wokwi/`.
2. Open <https://wokwi.com/projects/new/esp32-c3>.
3. Click ▾ at the right of the editor tab bar → **Upload file(s)...**, and select all 5 files in `build/wokwi/`. Check that the first line of `sketch.ino` says it was generated by `tools/build_data.py --wokwi`. If it is still Wokwi's example, paste our `sketch.ino` and `diagram.json` over the contents.
4. Click the green ▶ to start. The first build takes about a minute. Click the simulated screen, then use the **A** and **B** keys for the two buttons.

## Project layout

| Path | Contents |
|---|---|
| `iching_c3.ino` | Main program: buttons and screen states |
| `divination.*` | Casting: coins, primary and resulting hexagrams, Zhu Xi's rules |
| `ui.*` | Screens: invocation, coin toss, hexagram, fortune slip |
| `text.*`, `tft.*` | Chinese bitmap text and the ST7789 driver |
| `sound.*` | Buzzer coin sound |
| `data/yijing.tsv` | Texts, verdicts and plain translations (**edit content here**) |
| `tools/build_data.py` | Builds the data and font in `src/generated/` from `data/yijing.tsv` and Noto Serif SC |
| `tools/preview.py` | Renders the screens as PNG files in `build/preview/` on a PC |
| `hardware/` | EasyEDA PCB project and a 1:1 paper template |

## Casting algorithm

1. Press the button six times, from the bottom line to the top. Each press throws three coins:

   | Sum | Name | Primary | Resulting | Moving | Probability |
   |---|---|---|---|---|---|
   | 3 | 重 old yang | yang | yin | yes | 1/8 |
   | 2 | 拆 young yin | yin | yin | no | 3/8 |
   | 1 | 单 young yang | yang | yang | no | 3/8 |
   | 0 | 交 old yin | yin | yang | yes | 1/8 |

2. Choose the text by the number of moving lines (Zhu Xi, *Yixue Qimeng*):

   | Moving lines | Read | Main reading |
   |---|---|---|
   | 0 | Primary hexagram's judgment | — |
   | 1 | Primary hexagram's moving line | — |
   | 2 | Primary hexagram's two moving lines | The upper one |
   | 3 | Both hexagrams' judgments | Primary if the bottom line is still, resulting if it moves |
   | 4 | Resulting hexagram's two still lines | The lower one |
   | 5 | Resulting hexagram's still line | — |
   | 6 | Resulting hexagram's judgment (Qian reads "use nines", Kun reads "use sixes") | — |

## Credits and license

- The casting algorithm and the table of judgments and line statements are adapted from the Stata package chgdiv6 ([GitHub](https://github.com/chenshaoxuemei/chgdiv6) · [Gitee](https://gitee.com/chenshaoxuemei/chgdiv6)) by Chen Zhihao (Lanzhou University), under Mulan PSL v2. See [NOTICE](NOTICE).
- The text of the Zhouyi is in the public domain. The plain Chinese translations were written for this project.
- The on-screen glyphs come from Noto Serif SC (SIL Open Font License 1.1), subset to the characters used.
- This project is licensed under the [Mulan Permissive Software License, Version 2](LICENSE).

> Be sincere and it answers; do not cast without a real question; the outcome is still up to you. This project is for fun and self-reflection only. Please do not use it in place of important decisions.
