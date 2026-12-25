# Kana-C Mini

[![CI](https://github.com/kyoro/kana-c-mini/actions/workflows/ci.yml/badge.svg)](https://github.com/kyoro/kana-c-mini/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/kyoro/kana-c-mini)](https://github.com/kyoro/kana-c-mini/releases)
[![License: MIT](https://img.shields.io/badge/code-MIT-blue.svg)](LICENSE)

漢字かな交じり文を、マイコンの中だけで「読み」に変換する C ライブラリです。
ローカルでの音声合成と組み合わせると、打ち込んだ日本語を生成時間無しでリアルタイムに喋らせることができます。

[![ESP32-P4-NANO が、パソコンから送った日本語を読み上げるデモ動画](docs/media/demo.jpg)](https://kyoro.github.io/kana-c-mini/)

**▶ [デモ動画を見る](https://kyoro.github.io/kana-c-mini/)**(8 秒、音が出ます)。パソコンから送った「小さなマイコンだけでかな漢字混じりの日本語を読み上げることができます。東京特許許可局」を、生成待ち時間なしで、リアルタイムにESP32-P4-NANO が読み上げます。漢字の読みも音声も、ネット接続なしでボードの中で作っています。使ったのは [SerialSpeaker](examples/SerialSpeaker) です。<br>
音声合成: [Koyori-TTS](https://github.com/yossy79/Koyori-TTS-Nano)(Koyori)

```
12月24日、午後7時30分に東京駅で待ち合わせです。
→ じゅーにがつにじゅーよっか、ごごしちじさんじゅっぷんにとーきょーえきでまちあわせです。
```

*Kana-C Mini is an offline Japanese kanji-to-kana converter for microcontrollers:
pure C99, no heap, no floating point, no OS. It needs about 7 KB of RAM and a
0.6–5 MB dictionary in memory-mapped flash.*

- **小さい**: RAM 6.8 KB(Tiny 設定は 2.3 KB)。PSRAM は不要です。
- **速い**: ふつうの文が、ESP32-S3 で 1〜3 ミリ秒、ESP32-P4 で 1 ミリ秒前後です。
- **移植しやすい**: C99 と `<string.h>` だけで動きます。malloc、浮動小数点、OS には依存しません。
- **候補を刈らない**: 元の形態素解析器と同じ経路を選びます。軽量化のために精度を落としていません。
- **つなぎやすい**: 音声合成とは独立しています。Koyori-TTS Nano なら一行で話せます。

> 辞書にない語、人名、地名、同形異音語は読み間違えます。正しい読みを保証するものではありません。

## 一行で話す

[Koyori-TTS Nano](https://github.com/yossy79/Koyori-TTS-Nano) と組み合わせるヘルパーが入っています。

```cpp
#include <KanaKoyori.h>
#include <KoyoriNanoI2S.h>

KoyoriNanoI2S speaker;
KanaKoyori tts;

void setup() {
  speaker.begin(1, 2, 3);        // BCLK, WS, DOUT
  tts.begin(speaker);
  tts.speakJapanese("12月24日、午後7時30分に東京駅で待ち合わせです。");
}
void loop() {}
```

長い文章も自動で区切って話します。ほかの音声合成には、C の [`kana_speak()`](include/kana_speech.h) に「かなを話す関数」を渡します。
はじめての方は [PlatformIO チュートリアル](docs/PLATFORMIO.md) からどうぞ。

## なぜ作ったか

小さなマイコンの中だけで日本語の音声を作る。それを形にした2つのプロジェクトに感動したのが始まりです。

- [sanoTTS-jp](https://github.com/ayutaz/sanoTTS-jp) は、漢字の解析から音声合成までを ESP32-S3 の中でやり遂げ、可能性を切り開きました。
- [Koyori-TTS Nano](https://github.com/yossy79/Koyori-TTS-Nano) は、マイコンの日本語音声合成を、誰でもすぐ使えるライブラリーに仕上げました。その使い勝手の良さに、大きなインスピレーションを受けました。

Koyori のマイコン版に渡すのは「かな」です。そこで、sanoTTS-jp の漢字を読む力を独立した部品にし、届いた通知や AI の返事のような漢字かな交じり文を、そのまま話せるようにしました。

読みの質を軽さより優先すること、読めない文字を隠さないこと、どの音声合成にもつなげることを大切にしています。詳しくは[開発の動機](docs/MOTIVATION.md)をご覧ください。

## 実測値

PSRAM は使わず、[テスト文](tests/corpus.txt)のうち自然な 39 文を変換した時間です。

| 辞書 | 語数 | 容量 | ESP32-S3 中央値 / 最長 | ESP32-P4 中央値 / 最長 |
|---|---:|---:|---:|---:|
| `kana-44k-tiny.krd` | 44,000 | 624 KB | 1.02 / 2.11 ms | 0.48 / 1.00 ms |
| `kana-44k.krd` | 44,000 | 649 KB | 0.96 / 2.07 ms | 0.47 / 0.98 ms |
| `kana-135k.krd`(推奨) | 135,000 | 1,996 KB | 1.33 / 2.62 ms | 0.62 / 1.20 ms |
| `kana-228k.krd` | 228,000 | 4,917 KB | 1.47 / 3.40 ms | 0.67 / 1.57 ms |

漢字かな交じり文から音声までの速さ(135k 辞書と Koyori-TTS Nano、8 文、38.0 秒分)は次のとおりです。

| ボード | 合成時間 | 実時間比 |
|---|---:|---:|
| XIAO ESP32-S3(240 MHz) | 14.9 秒 | 2.55 倍速 |
| ESP32-P4-NANO(400 MHz) | 8.1 秒 | 4.70 倍速 |

62 文すべての変換結果が、どちらのボードでも PC 版と一致しました。

| メモリ | 標準 | Tiny |
|---|---:|---:|
| ワークスペース | 6,784 B | 2,348 B |
| 句読点間の最大長(UTF-8) | 384 B | 128 B |
| `kana_reader_t`(ESP32) | 292 B | 292 B |

スタックは約 0.7〜0.8 KB、コードと表は ESP32-S3 で約 18 KB、ESP32-P4 で約 24 KB です(数詞の読みを外すと約 7 KB 減ります)。
0.2.0 との比較や条件は [TEST_RESULTS.txt](TEST_RESULTS.txt) にあります。

| 対象 | 確認した範囲 |
|---|---|
| ESP32-P4(ESP32-P4-NANO、rev 3.2) | 実機で変換、音声合成、スピーカーからの発音まで |
| ESP32-S3(XIAO) | 実機で変換、音声合成、I2S 出力まで。スピーカーは未接続 |
| ESP32-C3、rev 3.0 未満の ESP32-P4 | ビルドのみ |
| Linux(GCC、Clang) | テスト一式(CI) |
| macOS (arm64) | テスト一式(手元) |
| M5Unified のサンプル(Atom S3R) | ビルドのみ |

## PC で試す

```sh
make
```

```sh
./build/kana_cli dictionaries/kana-135k.krd '3本の傘を1,234円で買った。' read numbers
```

`さんぼんのかさをせんにひゃくさんじゅうよえんでかった。` と表示されます。

## 使い方

```c
#include "kana_c.h"

static kana_reader_t reader;
static kana_workspace_t work;   /* スタックには置かない */
static char out[256];

/* blob: メモリに見えている辞書(4 バイト境界)。使う間ずっと読めること。 */
if (kana_open(&reader, blob, bytes) == KANA_OK) {
    int rc = kana_convert(&reader, &work, "今日は12月24日です。",
                          out, sizeof out, KANA_SPOKEN | KANA_NUMBERS);
    /* rc == 0 なら全部読めた。負ならエラーで out は空。 */
}
```

| フラグ | 働き | 「今日は良い天気です。」など |
|---|---|---|
| `0` | 表記どおりの読み | きょうはよいてんきです。 |
| `KANA_SPOKEN` | 発音(助詞の「は→わ」、長音) | きょーわよいてんきです。 |
| `KANA_EXPAND_LONG` | 「ー」を母音にする | きょおわよいてんきです。 |
| `KANA_NUMBERS` | 数、日付、時刻、助数詞を読む | 3本 → さんぼん |
| `KANA_KEEP_ASCII` | 英数字を残す(Koyori 向け) | ESP32 → ESP32 |
| `KANA_GUESS_UNKNOWN` | 辞書にない漢字を一字ずつ推測 | 誤読が増えます |

戻り値が正のときはビットの組み合わせです。`1` は読めない文字が残ったこと、`2` は推測を含むことを示します。
読めない漢字を黙って消すことはありません。負の値は [kana_c.h](include/kana_c.h) を見てください。

`kana_chunk()` は、変換後の文を音声合成の長さ制限に合わせて、文末、読点、「を」の後の順で区切ります。

同時に変換する場合は、ワークスペースを変換ごとに用意してください。`kana_reader_t` は共有できます。

### 数の読み

`KANA_NUMBERS` を付けたときだけ働き、付けなければ数字はそのまま残ります。
日付(12月24日、2026/12/24)、時刻(7:30)、小数、`%` や `kg` などの単位、約120種の助数詞、
電話番号(先頭が 0)、番地(1-2-3)に対応します。対応例は [tests/numbers.tsv](tests/numbers.tsv) です。

複数の読みがある場合は一つに決めています(7人 → ななにん、20歳 → はたち、「1日」は月の後だけ ついたち)。

## 組み込み

### ESP-IDF 5.x

このフォルダーを `components/` に置くか、[examples/esp_idf](examples/esp_idf) を使います。
辞書は `dict` というデータパーティションに書き込みます。**書き込みは既存のデータを消します。先にパーティション表を確認してください。**

```sh
idf.py set-target esp32s3
```

```sh
idf.py -p PORT flash
```

```sh
python "$IDF_PATH/components/partition_table/parttool.py" --port PORT write_partition --partition-name dict --input ../../dictionaries/kana-44k-tiny.krd
```

ESP-IDF で漢字から音声まで行う例は [examples/UsbSpeaker](examples/UsbSpeaker) です。ESP32-P4-NANO につないだ USB スピーカーで読み上げます。

CMake 変数 `KANA_TINY=ON` で Tiny 設定、`KANA_NO_NUMBERS=ON` で数の読みを外します。

### Arduino / PlatformIO

`lib_deps` に追加するだけで使えます。`partitions.csv` に `dict` 区画があれば、`pio run -t upload` が辞書も書き込みます。
手順は [PlatformIO チュートリアル](docs/PLATFORMIO.md) にあります。

| サンプル | 内容 | 確認 |
|---|---|---|
| [SpeakJapanese](examples/SpeakJapanese) | ESP32-S3 と I2S アンプ(MAX98357A) | XIAO ESP32-S3 で合成と I2S 出力まで。音は未確認 |
| [ESP32P4Nano](examples/ESP32P4Nano) | Waveshare ESP32-P4-NANO の内蔵コーデックとスピーカー端子 | 実機でスピーカーから発音 |
| [SerialSpeaker](examples/SerialSpeaker) | シリアルから打ち込んだ日本語を読み上げる。ESP32-S3 と ESP32-P4-NANO の両方に対応 | P4 は実機でスピーカーから発音。S3 は I2S 出力まで |
| [UsbSpeaker](examples/UsbSpeaker) | ESP32-P4-NANO と USB スピーカー(ESP-IDF)。抜き差しに対応し、最大音量で読み上げる | 実機でスピーカーから発音 |
| [KoyoriNano](examples/KoyoriNano) | Atom S3R と Echo Base(M5Unified) | ビルドのみ |
| [KoyoriSerial](examples/KoyoriSerial) | スピーカー不要。音声を USB から WAV で受け取る | XIAO ESP32-S3、ESP32-P4-NANO |

XIAO での合成中も、内蔵ヒープは最小で 196 KB 空いていました(ESP32-P4-NANO では 416 KB)。

- Koyori は一度に 64 音素までです。ヘルパーは `kana_chunk()` で区切り、断られたら短くします。
- Koyori 自身が「は」を助詞と推定して読み替えることがあります(「1箱」→「ひとわこ」)。99 件中 2 件で起き、この API からは止められません。
- 本リポジトリーに Koyori のコード、モデル、音声は含みません。[モデル規約](https://github.com/yossy79/Koyori-TTS-Nano/blob/v2.0.1/LICENSE-model.md)と話者の利用条件に従ってください。

### ほかのマイコン

`src/*.c` をコンパイルし、`include/` を参照に加えます。必要なのは C99 コンパイラー、リトルエンディアン、
ポインターで読めるフラッシュです。小さくするには、全ファイルに同じ定義を付けます。

```sh
cc -Os -std=c99 -DKANA_PROFILE_TINY=1 -DKANA_NO_NUMBERS -Iinclude -c src/jdict.c src/kana_c.c src/kana_num.c src/kana_speech.c
```

長すぎる入力は `KANA_ESEGMENT` か `KANA_EWORK` になります。句読点で区切るか、`KANA_ARENA_BYTES` などを増やしてください。

## 制限

- 同形異音語(市場、上手など)は辞書のコストだけで決まり、意味は見ません。
- 漢数字は辞書の読みに従います。
- 壊れた辞書でも範囲外を読まないよう検査し、ファジングしていますが、読みの正しさは保証できません。配布物は [SHA256SUMS.txt](dictionaries/SHA256SUMS.txt) で確認してください。

## 開発

テストと辞書の再生成は [LOCAL_TESTING.md](docs/LOCAL_TESTING.md)、設計は [DEVELOPMENT_HANDOFF.md](docs/DEVELOPMENT_HANDOFF.md)、
辞書形式は [FORMAT.md](FORMAT.md)、参加方法は [CONTRIBUTING.md](CONTRIBUTING.md) を見てください。

## 謝辞

- [sanoTTS-jp](https://github.com/ayutaz/sanoTTS-jp)(ayutaz さん): 辞書の読み出しと解析の土台です。元のコードは、改良版が同じ答えを出すかを確かめる基準にもなっています。
- 奈良先端科学技術大学院大学、The UniDic Consortium、名古屋工業大学 / HTS Working Group: 読みの正しさを支える辞書データの作成者です。
- [Koyori-TTS Nano](https://github.com/yossy79/Koyori-TTS-Nano)(yossy さん): かなを自然な声にしてくれる音声合成エンジンです。

何をどう使ったか、そのほかの OSS については[謝辞](docs/ACKNOWLEDGEMENTS.md)に詳しく書きました。心より感謝します。

## ライセンス

- コードは [MIT](LICENSE) です。辞書の読み出しと形態素解析は、[sanoTTS-jp](https://github.com/ayutaz/sanoTTS-jp)(MIT、ayutaz)を改変したものです。
- 辞書データは MIT ではなく、BSD 系の条件です。辞書やそれを含むファームウェアを配るときは、[NOTICE-dictionary.txt](dictionaries/NOTICE-dictionary.txt) の全文を添えてください。
- 出典の詳細は [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) にあります。上流の各プロジェクトが本プロジェクトを推奨しているわけではありません。
