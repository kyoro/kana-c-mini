# PlatformIO で漢字かな交じり文をしゃべらせる

ESP32-S3 と I2S アンプをつなぎ、`tts.speakJapanese("今日は良い天気です。")` で話すところまでの手順です。
ネット接続も PSRAM も使いません。

## 1. 用意するもの

- ESP32-S3 のボード(フラッシュ 8 MB 以上)。ここでは Seeed XIAO ESP32-S3 を使います。
- I2S アンプ MAX98357A と、4〜8 Ω のスピーカー
- PlatformIO。ESP32 用のプラットフォームに [pioarduino](https://github.com/pioarduino/platform-espressif32) を使うので、VS Code では拡張機能「pioarduino IDE」が確実です。

| MAX98357A | XIAO ESP32-S3 |
|---|---|
| BCLK | D0(GPIO1) |
| LRC | D1(GPIO2) |
| DIN | D2(GPIO3) |
| VIN / GND | 5V / GND |

Waveshare ESP32-P4-NANO なら配線は要りません。ボードのコネクターにスピーカーをつなぎ、[examples/ESP32P4Nano](../examples/ESP32P4Nano) を使ってください。

## 2. プロジェクトを作る

新しいフォルダーに、次の3つのファイルを置きます。

**platformio.ini**

```ini
[env:xiao_esp32s3]
platform = https://github.com/pioarduino/platform-espressif32/releases/download/55.03.312-1/platform-espressif32.zip
board = seeed_xiao_esp32s3
framework = arduino
monitor_speed = 115200
board_build.partitions = partitions.csv
board_upload.flash_size = 8MB
build_flags = -O3 -ffp-contract=fast
lib_deps =
    https://github.com/yossy79/Koyori-TTS-Nano.git#v2.0.1
    https://github.com/kyoro/kana-c-mini.git#v1.0.0
custom_kana_dictionary = 135k
```

**partitions.csv**(`dict` が辞書の置き場所です)

```csv
# Name, Type, SubType, Offset, Size, Flags
nvs,     data, nvs,   0x9000,  0x5000,
otadata, data, ota,   0xe000,  0x2000,
app0,    app,  ota_0, 0x10000, 0x1F0000,
dict,    data, 0x40,  0x200000,0x600000,
```

**src/main.cpp**

```cpp
#include <Arduino.h>
#include <KanaKoyori.h>
#include <KoyoriNanoI2S.h>

KoyoriNanoI2S speaker;
KanaKoyori tts;

void setup() {
  Serial.begin(115200);
  if (!speaker.begin(1, 2, 3) || !tts.begin(speaker)) {   // BCLK, LRC, DIN
    Serial.println(tts.error());
    return;
  }
  tts.voice.setVolume(30);
  tts.speakJapanese("こんにちは。今日は12月24日、気温は8.5度です。");
}

void loop() { delay(10); }
```

## 3. 書き込む

```sh
pio run -t upload
```

プログラムと辞書が一緒に書き込まれ、起動すると話し始めます。**ボードの元の内容は上書きされます。**

辞書は毎回書き込まれます(135k で十数秒)。2回目からは `custom_kana_dictionary = none` にすると省けます。

## 4. 打ち込んだ日本語を読み上げる

[examples/SerialSpeaker](../examples/SerialSpeaker) は、シリアルモニターに入力した文を読み上げます。配線は同じです。
このリポジトリーを取得し、`examples/SerialSpeaker` で実行します。

```sh
pio run -e xiao_esp32s3 -t upload -t monitor
```

ESP32-P4-NANO では次のとおりです。チップの版が 3.0 より前なら `p4_nano_es` にします(版は書き込み時のログに出ます)。

```sh
pio run -e p4_nano -t upload -t monitor
```

| 入力 | 動作 |
|---|---|
| `今日は12月24日です。` と Enter | 読み上げる |
| `!` と Enter | 途中で止める |
| `/v 30` | 音量(0〜100) |
| `/s 1.2` | 速さ(0.5〜2) |
| `/p 1.1` | 声の高さ(0.5〜2) |

USB スピーカーで読み上げるには、ESP-IDF 用の [examples/UsbSpeaker](../examples/UsbSpeaker) を使います(ESP32-P4-NANO)。

## 辞書を選ぶ

| `custom_kana_dictionary` | 容量 | 向いている用途 |
|---|---:|---|
| `44k-tiny` / `44k` | 0.6 MB | フラッシュ 4 MB のボード |
| `135k`(既定) | 2.0 MB | ふつうはこれ |
| `228k` | 4.9 MB | 語彙を優先したいとき |
| `none` | | 書き込まない |

プロジェクト内の `.krd` ファイルの名前も指定できます。`dict` 区画に入らない大きさなら、ビルド時にエラーになります。

## よく使う機能

```cpp
tts.voice.setVolume(30);     // 0〜100
tts.voice.setSpeed(1.2);     // 0.5〜2.0
tts.voice.setPitch(1.1);     // 0.5〜2.0

if (!tts.speakJapanese(text)) Serial.println(tts.error());
Serial.println(tts.reading());   // 最後に読んだ文のかな
```

- 長い文章は、文末や読点で自動的に区切って話します。
- 読めない文字が一つでもあると、**何も話さずに** `false` を返します。`tts.reading()` でその文を確認できます。
- `speakJapanese()` は話し終わるまで戻りません。待ちたくないときは別のタスクで呼び、止めるときは `tts.stop()` を使います。

```cpp
xTaskCreate([](void *) {
  tts.speakJapanese("ほかの処理をしながら話しています。");
  vTaskDelete(nullptr);
}, "speak", 4096, nullptr, 1, nullptr);
```

`KanaKoyori` は約 9 KB あります。グローバル変数にしてください。同時に話せるのは一つです。

## 出力先や音声合成を変える

- **出力先**: Koyori の `KoyoriOutput` を継承したクラスか、`bool f(const int16_t *pcm, int samples)` を `tts.begin()` に渡します(24 kHz、16 ビット、モノラル)。
- **ほかの音声合成**: Koyori を使わず、C の `kana_speak()` に「かなを一区切り話す関数」を渡します。C++ も Arduino も要りません。

```c
#include "kana_speech.h"

static int say(void *ctx, const char *kana) {
    return my_tts_say(kana) ? 0 : -1;     /* 長すぎるときは KANA_SAY_SHORTER */
}

static char buf[1536];
kana_speech_t speech = {&reader, &work, buf, sizeof buf,
                        KANA_SPOKEN | KANA_NUMBERS, 120, say, NULL};
int rc = kana_speak(&speech, "今日は良い天気です。");
```

## 困ったとき

| 症状 | 確認すること |
|---|---|
| `not a usable dictionary` | `partitions.csv` に `dict` があるか、`custom_kana_dictionary` が `none` のままではないか |
| `contains characters without a reading` | 絵文字や辞書にない漢字が含まれている |
| `unsupported ...` | Koyori が扱えない記号が含まれている |
| 音が出ない | 配線、`setVolume()`、シリアルモニターの表示 |
| ライブラリーが見つからない | `lib_deps` の2行。GitHub から取得するには git が必要 |

Koyori のモデルと音声には、[モデル規約](https://github.com/yossy79/Koyori-TTS-Nano/blob/v2.0.1/LICENSE-model.md)と[話者の利用条件](https://github.com/yossy79/Koyori-TTS-Nano/blob/v2.0.1/speakers/koyori/NOTICE.md)があります。製品や作品に組み込む前に確認してください。辞書を含むファームウェアを配るときは、[NOTICE-dictionary.txt](../dictionaries/NOTICE-dictionary.txt) も添えてください。
