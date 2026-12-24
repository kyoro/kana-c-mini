# Kana-C Mini 0.2.0

ESP32-S3 / 小型MCU向けオフライン日本語読み変換エンジン。sanoTTS-jp の K1D1 辞書と形態素解析をベースに、読み仮名・発音専用の KRD1 辞書と小型 Viterbi を開発した実験版です。Koyori-TTS Nanoは別途導入してください。

## 変更点・検証済み数値

- 純C99の実行時コア、動的メモリ確保なし、浮動小数点なし、OS依存なし。辞書は読み取り専用のFlash/mmapから直接参照。初期化時に全辞書をRAMへコピーしません。
- 1候補16 B（旧版は24 Bのノード＋終端リストなど）。同じ候補順、単語コスト、接続コスト、未知語カテゴリ、同点の優先順を維持。ビーム探索や候補カットによる品質低下は導入していません。
- 読み/発音ペアの共有、16bit context IDペアの統合、品詞文字列・原形・アクセント等の除去。中間feature CSVを生成せずに直接デコード。
- モーラのFFエスケープ（FF, byte length, UTF-8）とFE複合語境界を正しく処理。旧版で「ありがとうございます」が途中で切れる不具合を修正しました。
- デフォルトworkspace: 21,892 B (21.38 KiB); Tiny: 6,020 B (5.88 KiB)。x86_64 GCCでsizeofを計測。readerは別途424 B（MCUではポインタサイズが異なる）、呼び出しスタック、入出力バッファ、TTS側メモリは別。
- 135k辞書は3,006,656 → 1,996,230 B（33.6%減）、44k最小辞書は977,456 → 623,582 B（36.2%減）。
- 44k/135k/228k辞書の全407,000エントリでCの読出結果を上流のモーラ形式と照合。読み・発音、単語コスト、左右接続IDは全件一致。FEは発話されない境界として除去。
- 62文×3辞書の全186件で旧版とViterbiトークン列（単語ID、開始・終了位置）が一致。出力は各辞書で61/62文が旧版と同じ、残り1文は上記の途切れ修正。Tinyは39短文で通常版と一致（44k辞書）。
- PCで同じ1240文を処理した時間の中央値: 旧1.636秒、新0.927秒、約1.76倍高速。MCUの性能とは異なります。ESP-IDF/Arduino/PlatformIOのビルドと実機・Koyori音声連携は未検証です。

## 辞書選択

| ファイル | エントリ | バイト | 用途 |
|---|---:|---:|---|
| kana-44k-tiny.krd | 44,000 | 623,582 | Flashを最小化（索引なし） |
| kana-44k.krd | 44,000 | 648,786 | 小型デバイス、索引あり |
| kana-135k.krd | 135,000 | 1,996,230 | ESP32-S3推奨、索引あり |
| kana-228k.krd | 228,000 | 4,916,680 | Flashに余裕がある場合、索引あり |

44k同士の辞書の読みとコストは完全に同じです。索引なしはスキャンを使うので低速になり得ます。大きい辞書は語彙が多いものの、縮小済みの上流辞書を起点にしたため正確さは保証されません。異なる語彙サイズ同士で必ず精度が単調増加するわけではありません。

## すぐ試す（PC）

```sh
make test
make
python3 tests/test_production.py
python3 tests/profile_test.py
./build/kana_cli dictionaries/kana-135k.krd '本日のご利用ありがとうございます。' pure
./build/kana_cli dictionaries/kana-135k.krd 'ESP32で日本語を読み上げます。2026年です。' koyori
```

出力例:
- ほんじつのごりよおありがとおございます。
- ESP32でにほんごをよみあげます。2026年です。

## Pure C API

```c
#include "kana_c.h"
static kana_reader_t reader;
static kana_workspace_t work; // スタックに置かない
static char out[256];

// blob = 4 Bアラインの、マップ済みKRD1辞書先頭; bytes = 読めるサイズ。
// 成功後も辞書のメモリを維持してください。
int rc = kana_open(&reader, blob, bytes);
if (rc == KANA_OK) {
    rc = kana_convert(&reader, &work, "今日は良い天気です。",
                      out, sizeof(out), KANA_SPOKEN | KANA_EXPAND_LONG);
}
```

変換モード:
- flags=0: 表記上の読み: きょうはよいてんきです。
- KANA_SPOKEN: 辞書発音: きょーわよいてんきです。
- KANA_SPOKEN | KANA_EXPAND_LONG: きょおわよいてんきです。
- KANA_GUESS_UNKNOWN: 既知の1文字単位読みで未知語を推測。誤読あり。
- KANA_KEEP_ASCII: 英数字を直接残す（全角英数字は半角化）、数字直後の年を保持。Koyori向けです。
- kana_koyori_prepare: KANA_SPOKEN | KANA_KEEP_ASCII のショートカット。アクセント推定はKoyori自身に任せる。

戻り値0は未解決文字・推測なし（正しい日本語を保証するものではない）。正数はビットフラグ（1=未変換文字あり、2=推測あり）。負数はエラー、出力を空にする。KANA_EWORKはarena/トークン領域不足。KANA_ESEGMENTは句読点間の入力が長すぎる。未知の漢字を黙って削除したり、エラー後にTTSへ渡さない設計。

## Small MCUプロファイル

```sh
# 全コンパイル単位で指定
make clean
make CFLAGS='-Os -std=c99 -fno-strict-aliasing -DKANA_PROFILE_TINY=1'
```

| | Standard | Tiny |
|---|---:|---:|
| Arena | 16 KiB | 4 KiB |
| 句読点間の最大UTF-8バイト | 384 | 128 |
| ワーク領域 sizeof (ホスト) | 21,892 B | 6,020 B |
| 読み一時バッファ | 512 B | 256 B |

Tinyは短い案内・警報向け。長文や候補が密な文ではKANA_ESEGMENT/KANA_EWORKを返すため、適切な句読点で分割するか容量を上げてください。KANA_ARENA_BYTES / KANA_MAX_SEGMENT / KANA_MAX_TOKENS / KANA_READ_BYTES は全翻訳単位で一致させること。長文の一律強制分割は読みに影響するため実施しません。
スタックとreader・出力・TTSは上記workspaceとは別です。ホストGCC -Osで最大の単一関数スタックフレームは944 B。実際のピークスタックは呼び出し階層とESP32 SDKに依存し、まだ実機測定していません。ESP-IDFサンプルでは16KiB main task stackを予約しています。

## ESP-IDF 5.x (ESP32-S3)

このフォルダ名を kana-c-mini のままプロジェクトの components/ 以下に配置するか、同梱例を使います。ESP32以外はポインタから読み出せるROMが必要です。ビッグエンディアンCPUは未対応。GCC/Clangでビルドする場合は -fno-strict-aliasing を付与してください（パッケージのCMake/Make/PlatformIOに設定済み）。TinyにするにはCMake変数 KANA_TINY=ON でビルド。

開発専用機で以下を実行します。データパーティションの書き込みは既存機器のデータを上書きする可能性があるので、既存パーティション表との競合を必ず確認してください。

```sh
cd examples/esp_idf
idf.py set-target esp32s3
idf.py build
idf.py -p /dev/ttyUSB0 flash
python "$IDF_PATH/components/partition_table/parttool.py" \
  --port /dev/ttyUSB0 write_partition --partition-name dict \
  --input ../../dictionaries/kana-44k-tiny.krd
idf.py -p /dev/ttyUSB0 monitor
```

4MB Flash例は1MiB辞書。8MB Flash用例 partitions_8mb.csv は2MiB辞書（135k）と3MiB app領域を確保します。8MB例を利用するときはsdkconfigのFlash容量、カスタムパーティションファイル名を変更し、135kファイルを書き込んでください。228kには5MiB以上の辞書パーティションが必要。面積・mmap上限・OTA構成はボードとSDKに合わせて調整してください。

## Koyori-TTS Nano v2.0.1 (Arduino / ESP32-S3)

- https://github.com/yossy79/Koyori-TTS-Nano
- 本ライブラリと別途KoyoriNano、M5Unified/M5GFXを導入。Arduino IDEのライブラリフォルダに kana-c-mini を配置、またはPlatformIOのlib/に配置。
- ESP32 Arduino core 3.x (ESP-IDF 5系) を想定。Flashの "dict" パーティションを mmap して kana_open し、有効期間中はunmapしないこと。
- examples/KoyoriNano/KoyoriNano.ino は M5Unified 対応スピーカーの使用例。別の出力デバイスはKoyoriの出力クラスを変更してください。コード/APIはv2.0.1の公開ヘッダーとREADMEに沿っていますが、実機・Arduinoビルド未検証。
- Koyori自身の64音素上限（無音含む）に注意。日本語を短い意味のある句に分け、各チャンクで kana_koyori_prepare → voice.prepare → voice.play を直列実行。prepareが失敗した文は短く分け直してください。本ライブラリ単体ではKoyoriの音素数を正確に算出できません。
- Koyoriで英数字・対応記号の読みを処理できますが、複雑な数詞、助数詞、日付、独自のアクセント指定は未実装。数字直後の「年」はKoyori入力用に保持。一般的な漢字が残ったら未変換フラグを確認してから渡してください。

## 再現・辞書生成

```sh
python3 tools/get_dictionary.py 3mb --output original/dict.bin
python3 tools/pack_dict.py original/dict.bin my.krd
# 速度より容量を優先
python3 tools/pack_dict.py original/dict.bin tiny.krd --no-index
python3 tests/compare_tokens.py original/dict.bin my.krd
gcc -O2 -shared -fPIC -std=c99 -fno-strict-aliasing -Iinclude src/jdict.c -o libverify.so
python3 tests/verify_entries.py original/dict.bin my.krd ./libverify.so
```

PythonはPCでの辞書生成・検証だけに必要。実行時はCのみ。KRD1は新形式で、従来K1D1ファイルの直接読み込みには対応しません。バイナリは公式辞書由来の信頼できるものを使用し、同梱SHA256SUMSで破損を検査してください。敵対的な辞書入力に対する全検査は行っていません。

## 出典とライセンス

上流 sanoTTS-jp https://github.com/ayutaz/sanoTTS-jp commit 79fd28f71208ec9df6b80df024aded70b2f42abd。MITライセンスを同梱。改変はKRD1 reader / encoder、小型Viterbi、直接読み抽出、インデックス・Koyori用API。参照版のCソースと辞書のPythonモーラ実装は比較テスト用に同梱。公式辞書リリース v1.2.0 を加工したものは dictionaries/NOTICE-dictionary.txt に記載されたBSD系条件を継承しています。Koyoriのソース、モデル重み、音声データは含みません。

## 開発引き継ぎ・公開準備 / Contributing and release preparation

- [Development handoff](docs/DEVELOPMENT_HANDOFF.md): motivation, architecture,
  previous results and next engineering priorities.
- [Local testing](docs/LOCAL_TESTING.md): macOS/Linux, dictionary regeneration,
  embedded checks and instructions for Claude Code / Codex.
- [Third-party notices](THIRD_PARTY_NOTICES.md) and
  [Release checklist](docs/RELEASE_CHECKLIST.md): attribution, code vs data
  licenses, ownership confirmation and publication gates.
- [AGENTS.md](AGENTS.md) / [CLAUDE.md](CLAUDE.md): shared agent instructions.

The repository is an experimental C frontend, independent of synthesis.
Upstream code is MIT; generated dictionary data have separate BSD-style
notices. MIT is the proposed license for project-specific code, subject to
rights-holder confirmation before publication. Hardware integration is not
yet validated. Neither upstream project endorses this project.
