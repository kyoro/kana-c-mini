# Changelog

## 1.0.1 — 2026-12-25

A new example. The library and the dictionaries are the same as in 1.0.0.

- `examples/UsbSpeaker`: speaks what is typed over serial on a USB speaker at the
  host port of the Waveshare ESP32-P4-NANO. ESP-IDF only; survives unplugging.

## 1.0.0 — 2026-12-24

First public release. From here on the API in `include/kana_c.h`,
`kana_speech.h`, `kana_esp32.h` and `KanaKoyori.h`, and the KRD1
format, follow semantic versioning. `jdict.h` is internal. A better reading of
the same text is not a breaking change.

- About 11x faster on ESP32-S3 and a third of the RAM, with identical token
  paths and output: no rank tables, one best predecessor per position and
  matrix row, one node per end and matrix column, recycling of dead nodes.
- `KANA_NUMBERS`: numbers, dates, times, units and counters. Off by default.
- `KanaKoyori` speaks kanji text with Koyori-TTS Nano in one call;
  `kana_speak()` does the same in C for any speech engine.
- PlatformIO: `pio run -t upload` also writes the dictionary
  (`custom_kana_dictionary`). Tutorial in docs/PLATFORMIO.md.
- Examples for I2S amplifiers and the Waveshare ESP32-P4-NANO speaker, and one
  that speaks what is typed into the serial monitor.
- `kana_chunk()` splits converted text for backends with a length limit.
- Text with characters outside the category table (emoji, rare kanji) is
  converted and flagged instead of failing with `KANA_EANALYZE`.
- Damaged dictionaries are bounds-checked; sanitizer-backed fuzzer added.
- `kana_workspace_t` no longer has `tokens` and `surface`; `KANA_MAX_TOKENS` is
  gone and `KANA_KEY_BYTES` is new. Encoded text over that limit, possible only
  with long runs of characters unknown to the dictionary, is `KANA_ESEGMENT`.
- `jdict.h`: `jdict_search`/`jdict_next` replace the token array;
  `jdict_prefix_search`, `jdict_key_to_utf8`, `jdict_guess_read` and
  `jdict_analyze_nocost` were removed.
- `kana-44k-tiny.krd` gained a 394-byte mora index. KRD1 is unchanged.
- `-fno-strict-aliasing` is no longer needed.
- Tested on XIAO ESP32-S3 and Waveshare ESP32-P4-NANO, alone and with
  Koyori-TTS Nano v2.0.1.

## 0.2.0 — handoff preparation (no runtime version change)
- Added shared Claude Code / Codex project instructions, development context,
  local test/regeneration guide, license provenance, release checklist and
  host CI configuration. CI and device builds require independent validation.

## 0.2.0 — experimental
- KRD1 reading/pronunciation-only dictionary, optional search indexes.
- Compact candidate arena with original scoring and tie order; Tiny profile.
- Fixed FE/FF mora decoding; Koyori preparation API and integration example.
- Added dictionary, token parity, profile and regression validation.

## 0.1.0 — prototype
- Extracted upstream dictionary lookup and morphological analysis into an
  independent Japanese reading conversion library and host CLI.
