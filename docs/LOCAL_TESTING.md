# ローカルPC検証・再現手順 / Local verification

## 1. macOS / Linux

ZIPを展開し、プロジェクトのルート（Makefileがあるフォルダ）へ。
macOSでは未導入の場合に Xcode Command Line Tools
(`xcode-select --install`) と Python 3 を導入する。Linuxでは
C99 compiler (GCC/Clang), make, Python 3, git を用意する。
GitHub CLI (gh) は公開準備時のみ必要。macOS (arm64) で検証済み。

```sh
cd kana-c-mini
cc --version
python3 --version
make clean
make test
make
python3 tests/test_production.py
python3 tests/profile_test.py
python3 tests/test_numbers.py
python3 tests/run_fuzz.py
python3 tests/test_speech.py
python3 tests/test_pio_dictionary.py
(cd dictionaries && shasum -a 256 -c SHA256SUMS.txt)
./build/kana_cli dictionaries/kana-135k.krd '本日のご利用ありがとうございます。' pure
./build/kana_cli dictionaries/kana-135k.krd '今日は良い天気です。' koyori
```

On Linux, if shasum is unavailable, use sha256sum -c instead.
Expected: fixture PASS, 8 production checks, 39/39 short Tiny and
62/62 successful Standard, all four SHA256s OK. Run custom input for
homographs, names, numbers, punctuation and mixed ASCII; inspect status
as well as output. No network is required for these tests.

Optional sanitizer build (GCC/Clang on supported hosts):
```sh
make clean
make test CFLAGS='-O1 -g -std=c99 -fsanitize=address,undefined -fno-omit-frame-pointer'
make CFLAGS='-O1 -g -std=c99 -fsanitize=address,undefined -fno-omit-frame-pointer'
python3 tests/test_production.py
make clean
make
```
Compiler/runtime differences may expose new findings. Record them. Do not
disable useful sanitizer checks just to get a green run.

## 2. Full reproducibility (requires internet and original upstream assets)

Pinned official release v1.2.0 only; download exact dictionary files, not models.
Each download uses a separate directory because the downloader preserves
a shared filename NOTICE-dictionary.txt alongside the original. Checked-in
source hash, byte size and magic are verified by the downloader. The following
commands assume a fresh repro directory (if it exists, choose a new one or
verify contents, do not overwrite them).

```sh
python3 tools/get_dictionary.py 1mb --output repro/44k/original.bin
python3 tools/get_dictionary.py 3mb --output repro/135k/original.bin
python3 tools/get_dictionary.py 7.1mb --output repro/228k/original.bin
for n in 44k 135k 228k; do
  cmp "repro/$n/NOTICE-dictionary.txt" dictionaries/NOTICE-dictionary.txt || exit 1
  python3 tools/pack_dict.py "repro/$n/original.bin" "repro/kana-$n.krd" || exit 1
  cmp "repro/kana-$n.krd" "dictionaries/kana-$n.krd" || exit 1
  python3 tests/compare_tokens.py "repro/$n/original.bin" "repro/kana-$n.krd" || exit 1
done
python3 tools/pack_dict.py repro/44k/original.bin repro/kana-44k-tiny.krd --no-index
cmp repro/kana-44k-tiny.krd dictionaries/kana-44k-tiny.krd
```

Actual C decoder parity on all entries. On macOS:
```sh
cc -O2 -dynamiclib -fPIC -std=c99 -Iinclude src/jdict.c -o repro/libverify.dylib
for n in 44k 135k 228k; do
  python3 tests/verify_entries.py "repro/$n/original.bin" "repro/kana-$n.krd" repro/libverify.dylib || exit 1
done
```
On Linux replace -dynamiclib with -shared and .dylib with .so. Expected total:
407,000 exact decoded entries, 186 exact token paths. For a much larger
comparison, generate sentences from the dictionary itself:
```sh
python3 tests/make_corpus.py repro/kana-135k.krd repro/synthetic.txt 6000
python3 tests/compare_tokens.py repro/135k/original.bin repro/kana-135k.krd repro/synthetic.txt
```
 The pinned source code
baseline can be checked with `git hash-object tests/reference/jdict.c tests/reference/jdict.h tests/dict_builder.py`
against THIRD_PARTY_NOTICES.md. The 6.8 and 13.7 MB upstream asset options exist
but have not been validated for KRD1 in this project.

## 3. Device verification

Done on XIAO ESP32-S3 and Waveshare ESP32-P4-NANO; see
TEST_RESULTS.txt. **Both procedures overwrite the partition table, the app and
the data at 0x200000.** Back up the flash first (0x1000000 for 16 MB), and check
that the file has that size before going on:

```sh
esptool --port PORT read-flash 0 0x800000 backup.bin
```

Benchmark, in an ESP-IDF 5.5 shell (`benchmarks/esp32`, 8 MB flash). run.py
flashes, measures, and compares every output with a host build:

For ESP32-P4 (chip revision 3.x) use `esp32p4`:

```sh
idf.py set-target esp32s3
```

```sh
idf.py build
```

```sh
python run.py --port PORT --dict kana-135k.krd
```

Koyori (`examples/KoyoriSerial`), with PlatformIO. The upload includes the
dictionary; add `-e p4_nano` for the ESP32-P4-NANO:

```sh
pio run -t upload --upload-port PORT
```

```sh
python capture.py PORT --wav-dir wav
```

Report board, SDK, CPU clock, PSRAM, profile and dictionary checksum with any
numbers. 228k fits in 8 MB flash only without OTA.

## 4. Continue with Claude Code or Codex

Open the extracted root folder in your chosen local coding environment.
For terminal agents (installed and authenticated separately):
```sh
cd /path/to/kana-c-mini
codex
# or
claude
```

Suggested first prompt:
「AGENTS.md と docs/DEVELOPMENT_HANDOFF.md、docs/LOCAL_TESTING.md、
THIRD_PARTY_NOTICES.md、docs/RELEASE_CHECKLIST.md を読んでください。
まず私のPC上で既存テストと辞書ハッシュを再現し、失敗やライセンスの
未確認項目を報告してください。その後、ESP32-S3とKoyori-TTS Nanoでの
実機検証計画を立て、必要な修正を小さなコミットに分けて進めてください。
私の承認なしに公開・push・実機書き込みをしないでください。」

See RELEASE_CHECKLIST.md for local Git setup and the explicit private/public
release decision.
