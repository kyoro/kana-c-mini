# Kana-C Mini — agent instructions (Codex / other coding agents)

This repository is an experimental, offline Japanese kanji-to-kana frontend for
small MCUs, particularly ESP32-S3 and Koyori-TTS Nano. Preserve reading quality
before chasing size or speed. The user wants a reusable Pure C library, not a
new TTS model. Read these files before modifying code:

1. README.md, FORMAT.md, TEST_RESULTS.txt
2. docs/DEVELOPMENT_HANDOFF.md (motivation, history, design, unresolved issues)
3. docs/LOCAL_TESTING.md (host and device reproducibility)
4. THIRD_PARTY_NOTICES.md and docs/RELEASE_CHECKLIST.md (license and release gates)

## Working rules
- Runtime: portable C99, no malloc/free, no floating point, no OS dependency.
  Caller owns workspace, output, and read-only mapped dictionary lifetime.
  Host tooling may use Python 3 standard library. Arduino adapter may use C++.
- Do not prune entries, alter scores, tie ordering, homograph handling, or silently
  drop unknown characters to save memory. Any change must have a measured
  quality baseline and explicit tradeoff; keep reading vs spoken modes distinct.
- No global mutable engine state; one workspace per concurrent conversion.
  Preserve documented error flags and do not feed failed conversions into TTS.
- Keep upstream MIT notice and full bundled dictionary notices intact. Reference
  files are a frozen correctness baseline; do not rewrite to make tests pass.
  New dependencies/assets need a provenance and license review.
- Test on host before proposing target changes. Record actual compiler, target,
  dictionary hash, profile, latency, memory, failures. Never call host sizes
  ESP32 measurements. No unsupported claim of perfect reading or verified hardware.
- Dictionaries are bounds-checked: keep it that way. Run tests/run_fuzz.py after
  any change to src/, and check offsets where they are followed.
- Keep private user details, credentials, generated build artifacts, model
  weights and unrelated datasets out of Git. Do not push, publish, change
  visibility, select a copyright owner, or flash a device without explicit
  approval. A suggestion to prepare for release is not approval to release.

## First task in a new local checkout
Run `make clean && make test && make`, then `python3 tests/test_production.py`,
`python3 tests/profile_test.py` and `python3 tests/test_numbers.py`. Check dictionary SHA256s and run the
CLI on Japanese sentences (see docs/LOCAL_TESTING.md).
If a test fails, preserve diagnostics; investigate rather than weakening tests.
Then inspect the target build and complete the release checklist. Prefer small,
reviewable commits, with a reproducible test for each fix.
