# GitHub OSS release checklist / 公開前チェックリスト

The initial repository name `kana-c-mini` is provisional, as are maintainer
and ownership metadata. Publication requires user's explicit approval.
Use this as a release gate rather than a declaration that every item is done.

## Provenance and licensing
- [x] Original upstream MIT LICENSE retained.
- [x] Upstream source revision and three original source blob hashes recorded;
  dictionary asset names, checksums and full data notice preserved.
- [x] Koyori optional external integration only; no model/voice/corpus assets.
- [x] Owner of the project-specific code: Kyosuke Inoue, personally, no company
  involved (confirmed by the owner 2026-12-24). MIT line added to LICENSE next to
  the upstream one.
- [x] Upstream LICENSE at the pinned revision and the released dictionary notice
  compared with the bundled copies: identical apart from the added line.
- [ ] Ensure public source and *each* binary/dictionary artifact include full
  required notices. If publishing a combined TTS firmware, review its model,
  voice and dependency terms separately. Library manifest MIT is code-only.
- [x] Account: https://github.com/kyoro (private repository created 2026-12-24).
- [ ] Confirm repository name, maintainer/contact, public README and
  no claim of affiliation; check rights to name and supplied corpus.
- [ ] Review file contents and Git history for secrets, personal details and
  unrelated assets before pushing. Never add original downloaded dictionaries,
  build caches, credentials, production configs or models unintentionally.

## Engineering
- [x] Historical Linux host tests, 407k entry comparison, 186 token path
  comparison, Tiny compatibility and sanitizer runs recorded (TEST_RESULTS.txt).
- [x] Local macOS host suite and full pinned regeneration.
- [x] Linux and macOS CI.
- [ ] CI builds of the PlatformIO and ESP-IDF examples.
- [x] Dictionary parser bounds-checked and fuzzed with sanitizers.
- [x] ESP-IDF and PlatformIO/Arduino targets run on ESP32-S3 and ESP32-P4,
  with memory, stack and timings.
- [ ] M5Unified example built.
- [x] Koyori v2.0.1 on the device, PCM captured.
- [x] Sound from the ESP32-P4-NANO speaker confirmed with its microphone.
- [ ] Quality judged by a listener; no unsupported
  pronunciation, realtime, or resource guarantee.
- [x] For first public experimental release, explicitly scope untested target
  features in README and release notes. Do not label production ready.
- [x] CONTRIBUTING.md and SECURITY.md drafted, for the maintainer to confirm.
- [ ] Enable private vulnerability reporting in the repository settings, and
  verify GitHub Actions dependencies/version policy. The added workflow is
  a starting host regression configuration, not a confirmed CI result.

## Local Git and private review

These commands are examples, to be run by the maintainer on their PC after
reviewing files and choosing the owner/name. Do not overwrite an existing
repository or remote. For a new repository only:

```sh
git init -b main
git status --short
git add .
git diff --cached --stat
git diff --cached --check
git diff --cached
git commit -m "Initial experimental Kana-C Mini import"
```

The frozen baseline or verbatim notices may contain existing whitespace;
do not mechanically change them just to clear a whitespace warning. Review
the warning and document an intentional exception.

After explicitly approving private push, authenticate gh if needed
(`gh auth login`) and choose a repository name/owner:
```sh
gh repo create kana-c-mini --private --source=. --remote=origin --push
```
Use OWNER/REPO instead if appropriate. Verify CI and review the private repo.
Before public visibility, confirm all licensing/privacy gates, label experimental
limitations and obtain maintainer approval. Change visibility via GitHub
repository Settings only when ready. Public Git history can be copied and
cannot reliably be recalled. Add a version tag and GitHub release only after
reviewing the exact release commit and artifact contents. Distribute the
dictionary notice alongside every corresponding binary asset.

References:
- https://docs.github.com/en/repositories/creating-and-managing-repositories/adding-locally-hosted-code-to-github
- https://cli.github.com/manual/gh_repo_create
- https://opensource.org/license/mit
- https://opensource.org/license/bsd-3-clause
