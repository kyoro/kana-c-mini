# 開発引き継ぎ / Development handoff

Status: v0.3.0 experimental, tested on ESP32-S3 hardware and with Koyori-TTS
Nano; public-release gates remain open (RELEASE_CHECKLIST.md). This handoff contains only project-relevant context and is
intended to be safe to commit to an OSS repository.

## 1. 開発の動機と経緯

日本語をマイコン上で自然に読み上げる際、漢字交じり文から読み仮名への
変換がボトルネックになる。クラウドAPIやLinux向けの形態素解析器を
必要とせず、短い案内・通知・会話文をオフラインで処理したい。
Koyori-TTS Nanoのような音声合成エンジンと独立に使え、他のTTSにも
転用できる小さなフロントエンドを目指す。

- 当初: ESP32で使える漢字かな変換を調査し、sanoTTS-jpの辞書・解析部
  を採用する方向に決定。音響モデル・ボコーダは移植対象外。
- v0.1.0 (Kana-C): 上流Cの辞書検索・Viterbiをラッパーで独立化し、
  文字列変換API、ホストCLI、ESP-IDFサンプルの土台を構築。
- v0.2.0 (Kana-C Mini): 読みの精度を極力維持する方針で、K1D1を
  読み/発音専用KRD1へ変換。候補と辞書の小型化、速度用の任意索引、
  Tinyプロファイル、Koyori用入出力を追加。従来の文節候補、接続コスト、
  単語コスト、探索順を維持する比較テストを作成。
- 今回: 開発エージェント向け引き継ぎとローカル検証・配布の手順を追加。
  コアのバージョンは変更していない。
- v0.3.0: 対象を ESP32-S3 / P4 の PSRAM なしに定め、出力を変えずに探索を
  約11倍速く、RAM を約1/3にした。数の読みを任意機能として追加し、
  実機と Koyori で検証した。

The goal is a small, reusable offline Japanese text-to-reading frontend, not
an acoustic synthesizer or a claim of perfect Japanese pronunciation.
The current code was developed with ChatGPT assistance from MIT-licensed
upstream code. Do not misrepresent it as an entirely original implementation.

## 2. System architecture / 設計

    UTF-8 text
       -> kana_convert / kana_koyori_prepare
       -> segment / LOUDS dictionary lookup (KRD1; mapped read-only)
       -> Viterbi using original lexical and connection costs
       -> reading or pronunciation, UTF-8 hiragana + preserved punctuation
       -> optional Koyori-TTS Nano or another TTS backend

- Runtime is C99, heapless and integer-only. Work areas supplied by caller.
  Dictionary remains in Flash/ROM/mmap; do not copy it into RAM. Pointer-based
  read access required; currently little endian.
- KRD1 v1: original LOUDS/key/mora tables and connection matrix retained;
  unique reading/pronunciation pairs in pool, context pair deduplication,
  compact records (~6 B typical), no POS/original form/accent strings;
  optional key/offset indexes. No additional pruning/requantization. See
  FORMAT.md for binary format. Existing upstream dictionary pruning remains.
- Viterbi retains original cost semantics and tie order. No beam pruning. The
  savings are exact, and any change must keep them so (compare_tokens.py):
  - The cost into a word depends on its matrix row only, so the best predecessor
    is computed once per position and row.
  - What follows a node depends on its end and matrix column only, so of equal
    ones just the cheapest is stored. List order, not node index, carries the
    upstream tie order.
  - An expanded node nobody points back to can never be on the path: recycled
    by reference count, kept in the otherwise unused column field.
  - LOUDS child numbers are position minus zeros, so rank tables are not read.
- Numbers (src/kana_num.c, KANA_NUMBERS): the analyzer sees 三 or 三個 in place
  of a number and counter, which keeps the context of the words around it. If a
  word crosses that place, the text between numbers is analyzed separately.
- Standard arena 6 KiB, max segment 384 UTF-8 bytes; Tiny 2 KiB/128 bytes.
  Compile-time settings must be identical in all translation units.
- Reading mode is orthographic; spoken mode handles context-dependent particle
  readings and long vowels from dictionary pronunciation. Koyori mode keeps
  alphanumerics (normalizes fullwidth variants) and selected numeric context.
  Output may contain unresolved characters; flags identify unknown/guesses.
  Do not assume flags=0 means linguistically perfect output.
- Koyori is an optional external backend; native phoneme preparation is limited
  to 64 phonemes including silence at referenced v2.0.1. Segment at meaningful
  clause boundaries, check both conversion and Koyori return values. Avoid
  indiscriminate splitting that changes reading.

## 3. Source map

| Path | Purpose |
|---|---|
| include/kana_c.h, src/kana_c.c | Public API and text conversion |
| include/jdict.h, src/jdict.c | KRD1 and Viterbi core, modified upstream |
| src/*.h | Forwarding headers for embedded build integration |
| tools/pack_dict.py | Deterministic K1D1 -> KRD1 packer |
| tools/get_dictionary.py | Pinned official asset downloader, size/hash validation |
| dictionaries/ | 4 generated dictionaries; exact notices and checksums |
| tests/reference/ | Frozen v0.1 wrapper + original upstream C baseline |
| tests/dict_builder.py | Original upstream Python implementation used as oracle |
| tests/verify_entries.py | Actual C decoder vs original mora/cost metadata |
| tests/compare_tokens.py | Old vs new token IDs and boundaries on corpus |
| tests/profile_test.py, tests/test_production.py | Host profile and regression checks |
| examples/esp_idf/ | Flash-mapped ESP-IDF example and partition tables |
| src/kana_num.c | Number, date and counter readings |
| include/kana_speech.h, src/kana_speech.c | Text of any length to any speech engine, in C |
| include/KanaKoyori.h | speakJapanese() with Koyori; header only, so Koyori stays optional |
| include/kana_esp32.h | Dictionary from a flash partition; header only |
| tools/pio_dictionary.py | PlatformIO: adds the dictionary to the upload |
| tests/test_speech.py, tests/stubs/ | Speech helpers, with a stand-in for Koyori |
| tests/numbers.tsv, tests/test_numbers.py | Expected number readings |
| tests/make_corpus.py | Synthetic stress sentences for compare_tokens.py |
| tests/fuzz.c, tests/run_fuzz.py | Damaged dictionaries and text, with sanitizers |
| benchmarks/esp32s3/ | Device timing, stack and host comparison |
| examples/SpeakJapanese/, examples/ESP32P4Nano/ | I2S amplifier; Waveshare ESP32-P4-NANO |
| examples/SerialSpeaker/ | Speaks lines typed over serial, on both boards |
| examples/KoyoriSerial/ | Koyori without a speaker; PCM to WAV over USB |
| examples/KoyoriNano/ | Optional Arduino + Koyori / M5Unified example |
| THIRD_PARTY_NOTICES.md | Provenance, licensing and attribution boundaries |

## 4. Baseline results of 0.2.0 (host; current results in TEST_RESULTS.txt)

See TEST_RESULTS.txt for original results. Linux x86_64 GCC 14.2:
- Fixture and 8 real-dictionary regression cases passed.
- Actual C decoding checked 407,000 entries (44k, 135k, 228k); matches original
  read/pron/left ID/right ID/word cost (FE unspoken boundary removed).
- 62 sentences x 3 dictionaries = 186 old/new token paths identical.
  61/62 output strings per dictionary identical; remaining one corrected
  FE/FF handling of truncated 「ありがとうございます」. Token comparison uses
  a larger verification arena; default capacity is separately tested.
- Tiny 44k: 39 short inputs match standard; standard profile 62/62 tested.
- Standard sizeof workspace 21,892 B, Tiny 6,020 B, reader 424 B on host.
  Output buffers, stack and TTS memory excluded. Max single stack frame 944 B
  on GCC -Os, not peak call-chain usage. Target pointer size/ABI can differ.
- 44k tiny 623,582 B; indexed 44k 648,786 B; 135k 1,996,230 B;
  228k 4,916,680 B. Original assets and hashes pinned in get_dictionary.py.
- Host 1,240 conversions with 135k dictionary, median 1.636 s old -> 0.927 s
  new (3 runs; -Os); MCU timing unknown. ASan/UBSan passed fixture and 62
  sentences on host with LeakSanitizer disabled.
- ESP-IDF/Arduino/PlatformIO builds, S3 heap/stack/flash mapping and combined
  Koyori playback have not been validated yet. No claim of real-time operation.

## 5. Next engineering tasks (in order)

1. Measure reading accuracy on an independent labelled corpus with a compatible
   license (names, homographs, counters, dates, mixed Latin). Every quality
   change needs this number first; today there is none.
2. Listen on a real speaker, run on ESP32-P4-NANO and with M5Unified.
3. Optional user dictionary or pronunciation overrides for proper nouns.
4. KRD1 successor: dropping the unused rank tables saves 3 to 21 KB and denser
   select samples would speed up lookup. Not worth a format break on its own.

## 6. Non-goals and acceptance criteria

Do not add a TTS model, download weights or copy Koyori code; do not require a
network/cloud API at runtime. No guarantee of all-kanji conversion for every
input. No invented performance, authorship or licensing claims.
A next release should pass host regressions and full dictionary/token parity,
preserve notices and reproducibility, have a documented board configuration,
report measured resources and limitations, and include a working example for
the explicitly tested backend. If these are not complete, publish only as
clearly labeled experimental source after maintainer approval, not a proven
production-ready library.

See LOCAL_TESTING.md and RELEASE_CHECKLIST.md for exact commands and gates.
