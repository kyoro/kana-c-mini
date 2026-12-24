# Release checklist / 公開前チェックリスト

Publishing needs the maintainer's explicit approval (Kyosuke Inoue,
https://github.com/kyoro). Public history can be copied and cannot be recalled.

## Every release

- [ ] `library.json`, `library.properties` and `CHANGELOG.md` have the new version
  (CI compares them, and the tag on a tag build). Update the tag in
  `docs/PLATFORMIO.md` and `examples/*/platformio.ini`.
- [ ] Host suite and fuzzing pass locally (docs/LOCAL_TESTING.md) and CI is green
  on the commit to be tagged.
- [ ] Changes to `src/jdict.c` keep the upstream token paths; changes to readings
  come with a measurement.
- [ ] Device numbers in README.md and TEST_RESULTS.txt name board, SDK and clock.
  What was only built is not called tested.
- [ ] No secrets, personal details, local paths, models or unrelated files in the
  files or history. Images and videos carry no location metadata and show no
  unrelated names.
- [ ] LICENSE, UPSTREAM_NOTICE.md, THIRD_PARTY_NOTICES.md and
  dictionaries/NOTICE-dictionary.txt are intact. New assets have a source and license.
- [ ] Tag `vX.Y.Z`, then create the GitHub release. Attach the `.krd` files only
  together with `NOTICE-dictionary.txt` and `SHA256SUMS.txt`.
- [ ] Install from the tag in a new PlatformIO project (docs/PLATFORMIO.md).

A combined firmware with a speech engine also needs that engine's model, voice
and dependency terms. The MIT license here covers the code only.

## State at 1.0.0 (2026-12-24)

- Owner of the project-specific code: Kyosuke Inoue, personally; no company is
  involved. Upstream LICENSE and dictionary notice compared with the pinned
  originals: identical apart from the added copyright line.
- Run on ESP32-S3 and ESP32-P4 with ESP-IDF and PlatformIO/Arduino. Sound
  confirmed on ESP32-P4-NANO only.
- Built but not run: M5Unified example, ESP32-C3, ESP32-P4 before revision 3.0.
- Not measured: reading accuracy on a labelled corpus.
