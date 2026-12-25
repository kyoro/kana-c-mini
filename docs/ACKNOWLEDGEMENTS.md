# 謝辞

Kana-C Mini は、公開されている成果の上に成り立っています。何を、どう使わせていただいたかを記し、感謝します。
ライセンスの条件と全文は [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) にあります。
ここに挙げた方々や団体が、本プロジェクトを推奨しているという意味ではありません。

## sanoTTS-jp — このライブラリの出発点

[ayutaz/sanoTTS-jp](https://github.com/ayutaz/sanoTTS-jp)(MIT、ayutaz さん)は、漢字かな交じり文の解析から音声合成までを ESP32-S3 の中で行うプロジェクトです。マイコンに載る大きさの日本語辞書と解析器を、理由や測定値とともに公開されていなければ、Kana-C Mini は始まりませんでした。

GitHub 上のフォークではありませんが、次のものを取り込んで改変した派生物です。

| 使ったもの | 使い方 |
|---|---|
| `csrc/jdict.c`、`jdict.h` | 辞書の読み出しと形態素解析の土台。索引の引き方と探索を書き直し、読みだけを取り出す形に変更 |
| v1.2.0 の辞書 3 種 | 語を減らさず、読みと発音だけの KRD1 形式に変換して同梱 |
| 元の C コードと Python の辞書ビルダー | 改変せずに保存し、書き直した解析器が同じ答えを出すかを確かめる基準として使用 |

最後の一点には特に助けられました。確かな基準があったので、結果を変えずに速く、小さくできたと言い切れます。元のコードのコメントには、接続コストの向きや探索の落とし穴が詳しく記されており、書き直しの道しるべになりました。

音響モデルや学習データは使っていません。sanoTTS-jp が再実装の対象とした [sanoTTS](https://arxiv.org/abs/2608.21378)(Ashish Thapa さん)からも、間接的に恩恵を受けています。

## 辞書を作ってきた方々

同梱の辞書には、長年かけて整備された言語資源が入っています。読みの正しさの大部分は、この方々の仕事によるものです。

- **奈良先端科学技術大学院大学**(Copyright 2009)
- **The UniDic Consortium**(Copyright 2011–2017)
- **名古屋工業大学と HTS Working Group**(Copyright 2008–2016)。日本語音声合成 Open JTalk の開発でも知られています。

著作権表示と条件は [NOTICE-dictionary.txt](../dictionaries/NOTICE-dictionary.txt) に全文を収めています。

単語と接続のコストから最もらしい区切りを選ぶ方法は、[MeCab](https://taku910.github.io/mecab/)(工藤拓さん)が広めた枠組みを受け継いでいます。MeCab のコードは含みません。

## Koyori-TTS Nano — 声

[yossy79/Koyori-TTS-Nano](https://github.com/yossy79/Koyori-TTS-Nano)(コードは Apache-2.0、モデルと音声は別規約、yossy さん)は、かなから自然な声を作る、マイコン用の音声合成エンジンです。Kana-C Mini が「かなを渡す側」に徹することができるのは、受け取って話してくれる Koyori があるからです。

- 公開 API を [KanaKoyori.h](../include/KanaKoyori.h) とサンプルから呼び出しています。コード、モデル、音声は同梱せず、ビルド時に元のリポジトリーから取得します。
- 一度に話せる長さ(64 音素)に合わせて `kana_chunk()` を作りました。
- ESP32-P4 への対応は、本プロジェクトの作者が [Koyori に提案し](https://github.com/yossy79/Koyori-TTS-Nano/pull/1)、取り込んでいただいたものです。速やかで温かいご対応に感謝します。

音声合成:Koyori-TTS Nano(Koyori)

## サンプルと開発を支えるもの

| プロジェクト | 使い方 |
|---|---|
| [ESP-IDF](https://github.com/espressif/esp-idf)、[Arduino core for ESP32](https://github.com/espressif/arduino-esp32)(Espressif) | ESP32 用のビルド、計測、サンプル |
| [es8311 ドライバー](https://github.com/espressif/esp-bsp/tree/master/components/es8311)(Espressif、Apache-2.0) | ESP32-P4-NANO のサンプルで、初期化の手順とレジスター値を参考にし、再生に必要な分だけを書き起こしました |
| [ESP-DSP](https://github.com/espressif/esp-dsp)(Espressif、Apache-2.0) | USB スピーカーのサンプルで、Koyori の FFT に使用。ビルド時に取得します |
| [Waveshare の公開資料](https://docs.waveshare.com/ESP32-P4-NANO) | ESP32-P4-NANO の配線の確認 |
| [PlatformIO](https://platformio.org/)、[pioarduino](https://github.com/pioarduino/platform-espressif32) | サンプルのビルドと書き込み |
| [M5Unified、M5GFX](https://github.com/m5stack/M5Unified)(M5Stack) | M5Stack 用サンプルの音声出力 |

これらは同梱していません。

開発には AI コーディングツール(ChatGPT、Claude)を利用しました。

記載の誤りや漏れにお気づきの際は、Issue でお知らせください。
