# GitHub OSS release checklist / 公開前チェックリスト

The initial repository name `kana-c-mini` is provisional, as are maintainer
and ownership metadata. Publication requires user's explicit approval.
Use this as a release gate rather than a declaration that every item is done.

## Provenance and licensing
- [x] Original upstream MIT LICENSE retained.
- [x] Upstream source revision and three original source blob hashes recorded;
  dictionary asset names, checksums and full data notice preserved.
- [x] Koyori optional external integration only; no model/voice/corpus assets.
- [ ] Confirm who owns or is authorized to license the project-specific code
  (including employer obligations if applicable). Confirm MIT grant and add
  appropriate copyright notice without removing upstream notices.
- [ ] Recheck upstream license and release notice at pinned revision, compare
  downloaded notices; review any generated/new code and third-party snippets.
- [ ] Ensure public source and *each* binary/dictionary artifact include full
  required notices. If publishing a combined TTS firmware, review its model,
  voice and dependency terms separately. Library manifest MIT is code-only.
- [ ] Confirm repository name, owner, maintainer/contact, public README and
  no claim of affiliation; check rights to name and supplied corpus.
- [ ] Review file contents and Git history for secrets, personal details and
  unrelated assets before pushing. Never add original downloaded dictionaries,
  build caches, credentials, production configs or models unintentionally.

## Engineering
- [x] Historical Linux host tests, 407k entry comparison, 186 token path
  comparison, Tiny compatibility and sanitizer runs recorded (TEST_RESULTS.txt).
- [ ] Run local clean host suite, Linux/macOS CI and full pinned regeneration.
- [ ] Audit dictionary parser and malformed input handling; add fuzz/regression
  tests. Until then describe format as trusted-input-only.
- [ ] Build relevant ESP-IDF, Arduino and PlatformIO targets; validate target
  memory/flash/stack and timings as documented in LOCAL_TESTING.md.
- [ ] Verify Koyori integration with actual SDK, model and voice; no unsupported
  pronunciation, realtime, or resource guarantee.
- [ ] For first public experimental release, explicitly scope untested target
  features in README and release notes. Do not label production ready.
- [ ] Add maintainer-selected contribution/security reporting guidance and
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
