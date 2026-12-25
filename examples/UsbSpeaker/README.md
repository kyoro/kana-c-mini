# UsbSpeaker — USB スピーカーで読み上げる

シリアルから送った漢字かな交じり文を、Waveshare ESP32-P4-NANO の USB 端子(Type-A)につないだスピーカーで読み上げます。
ESP-IDF だけで動き、Arduino は使いません。

## 必要なもの

- ESP32-P4-NANO(チップの版 3.0 以上、フラッシュ 16 MB)
- USB Audio Class 1.0 のスピーカー。USB ハブと、UAC 2.0 専用のスピーカーには対応していません。
- ESP-IDF 5.5 と git。[Koyori-TTS Nano](https://github.com/yossy79/Koyori-TTS-Nano) v2.0.1 は、最初のビルドで元のリポジトリーから取得します。

## 書き込む

プログラムと辞書(228k)を一緒に書き込みます。**ボードの元の内容は上書きされます。**

```sh
idf.py -p PORT flash monitor
```

115200 bps、UTF-8 で 1 行送ると読み上げます。

| 入力 | 動作 |
|---|---|
| `今日は12月24日です。` と Enter | 読み上げる。途中で届いた行は順番に読む(64 行まで) |
| `!` と Enter | 止めて、待っている行も捨てる |
| `/status` | USB とメモリの状態 |
| `/replug` | ソフトウェアで USB をつなぎ直す |
| `/restart` | 再起動 |

ログの `SPEAK` は開始、`DONE` は完了、`WAITING` はスピーカー待ち、`INTERRUPTED` は途中で外れたことを表します。

## 動作

- **音量は常に最大です。** スピーカーが申告する最大値を、接続時と各行の直前に設定します。さらに合成音声をコンプレッサーとリミッターで約 10 dB 上げます。控えめにするには `main/loudness.cpp` の `TARGET` を小さくします。
- **抜き差しできます。** 読み上げ中に外れた行は、挿し直すと最初から読み直します。つながっていないときに届いた行は、つながるまで待ちます。
- **止まったら自分で直します。** 列挙の失敗、転送の停止、応答なしを見つけると USB をつなぎ直します。再起動すると、待っている行は消えます。
- **読めない文字があっても残りを読みます。** ライブラリーの `kana_speak()` は、読めない文字を含む文章を話しません。このサンプルは絵文字などを除いて話し、除いた文字を `left out:` としてログに出します。辞書にない漢字は推測し、`(partly guessed)` と表示します。

## 音量の注意

音量を 0 dB や 0x7FFF に決め打ちしないでください。試した 1908:2220 は 0x8000(無音)から 0x80F0(最大)という目盛りで、どちらの値でもほぼ無音になりました。
4C4A:4155 には、別のボードで音量の要求に問題があったため送りません。

## 確認

`recovery.py` は、リセット、再起動、再接続を繰り返し、スピーカーが戻ることを確かめます(pyserial が必要。音が出ます)。

```sh
python recovery.py PORT
```

文字の前処理と音量のテストは、PC で動きます。リポジトリーの一番上で実行します。

```sh
python3 tests/test_usb_speaker.py
```

Koyori の[モデル規約](https://github.com/yossy79/Koyori-TTS-Nano/blob/v2.0.1/LICENSE-model.md)と[音声の利用条件](https://github.com/yossy79/Koyori-TTS-Nano/blob/v2.0.1/speakers/koyori/NOTICE.md)に従ってください。
ファームウェアを配るときは、[NOTICE-dictionary.txt](../../dictionaries/NOTICE-dictionary.txt) も必要です。
