# Third-party notices and provenance

This document distinguishes code from data and optional dependencies.
The full legal texts in LICENSE and dictionaries/NOTICE-dictionary.txt take
precedence over this summary. This is a provenance checklist, not a legal opinion.

## Code: sanoTTS-jp (MIT)

Upstream: https://github.com/ayutaz/sanoTTS-jp
Source revision: https://github.com/ayutaz/sanoTTS-jp/tree/79fd28f71208ec9df6b80df024aded70b2f42abd

The root LICENSE is the upstream MIT notice (Copyright (c) 2026 ayutaz) with
one line added for the project-specific code (Copyright (c) 2026 Kyosuke Inoue).
Retain both on copies and substantial portions; do not remove the upstream line. The following files derive from this revision:

| Local file(s) | Upstream path | Original Git blob ID |
|---|---|---|
| src/jdict.c (modified), tests/reference/jdict.c (baseline) | csrc/jdict.c | b9a8b4ac6573731a9535f109ee8890961dcfe8b0 |
| include/jdict.h (modified), tests/reference/jdict.h (baseline) | csrc/jdict.h | b3e5f606fb443b1f25c7fd6b651b9bedb420a2b5 |
| tests/dict_builder.py (baseline) | src/saanotts_jp/jdict.py | 3d27a02587cd8e34310d7866ac4b7f554a7abbfd |

Local changes include KRD1 compact reader/packer, a rewritten trie lookup and
Viterbi search, number readings, direct reading extraction, FE/FF fix, optional indexes, public
wrapper, tests and examples. tests/reference/kana_c.{c,h} are the project's
earlier v0.1 wrapper, not upstream files. Preserve frozen baselines.

Project-specific additions are MIT, Copyright (c) 2026 Kyosuke Inoue. They were
written with the help of AI coding tools (ChatGPT, Claude). Do not imply that
ayutaz authored them. MIT covers library code, not every bundled artifact.

UPSTREAM_NOTICE.md is a preserved historical upstream attribution document;
it may refer to model, corpus and other paths absent from this project. Its
presence does not imply that such materials are redistributed here.

## Data: derived reading dictionaries

Source: https://github.com/ayutaz/sanoTTS-jp/releases/tag/v1.2.0
The original dictionary assets are pinned by size and SHA-256 in
tools/get_dictionary.py. Generated KRD1 binary hashes are in
dictionaries/SHA256SUMS.txt. For deterministic regeneration see
docs/LOCAL_TESTING.md. These are modified data, not MIT-only code.

The full release-supplied dictionary notice is bundled, unchanged, as
dictionaries/NOTICE-dictionary.txt; it includes notices for Nara Institute of
Science and Technology (2009), The UniDic Consortium (2011–2017), and the
NIT/HTS group (2008–2016). These BSD-style conditions permit source and binary
redistribution with conditions: preserve copyright notices, conditions
and disclaimers; include full notices with binary distributions in
documentation or accompanying materials; do not imply endorsement.
Keep the complete file with each dictionary download, firmware release or
application distribution that embeds the data. Do not substitute this summary
for the notices. Check source hashes and notice provenance before publication.

No sanoTTS-jp acoustic model, TTS weights, speech corpus or recordings are
included. Upstream LICENSE-MODEL.md explicitly distinguishes its dictionary
from model weights:
https://github.com/ayutaz/sanoTTS-jp/blob/79fd28f71208ec9df6b80df024aded70b2f42abd/LICENSE-MODEL.md

## Optional external dependency: Koyori-TTS Nano

https://github.com/yossy79/Koyori-TTS-Nano (reference version v2.0.1).
Only our integration examples and documented public API usage are present.
examples/KoyoriSerial downloads Koyori from its own repository when built.
examples/UsbSpeaker does so too, pinned to a commit, and downloads Espressif's
esp-dsp (Apache-2.0) with the ESP-IDF component manager.
include/KanaKoyori.h and the PlatformIO examples use the same public API.
tests/stubs/KoyoriNano.h is our own stand-in with matching names, not Koyori code.
No Koyori source, voices, weights or recordings are redistributed.
Koyori code is described by its upstream as Apache-2.0; Koyori's model and
voice terms are separate (Koyori Model License 2.0 / Koyori Voice Terms 1.0).
Review the version actually used, including its LICENSE, LICENSING.md,
LICENSE-model.md and voice notices, plus separately installed SDK/library
licenses (ESP-IDF, Arduino, M5Unified/M5GFX, etc.). Combined products have their
own obligations; this repository does not relicense them or grant model rights.
No upstream affiliation or endorsement is claimed.

## Reference for an example: Espressif es8311 driver

examples/ESP32P4Nano/Es8311.h was written for this project; its initialization
order and register values follow https://github.com/espressif/esp-bsp
components/es8311 (Apache-2.0, Copyright Espressif Systems). That driver is not
bundled.

## Release policy

Confirm project-specific licensing before release, retain attribution in
source and binary releases, document exact modifications and pinned source,
and review dependency and data provenance whenever adding or updating assets.
See docs/RELEASE_CHECKLIST.md.

## Demo video

`docs/media/demo.mp4` contains speech made with Koyori-TTS (voice: Koyori), used
under its [voice terms](https://github.com/yossy79/Koyori-TTS-Nano/blob/v2.0.1/speakers/koyori/NOTICE.md).
The MIT license of this repository does not cover that voice: do not extract it
as voice material or training data.
