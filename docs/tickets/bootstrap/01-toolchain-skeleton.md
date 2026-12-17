# 01: Toolchain skeleton

Status: ready-for-human

**What to build:** A fresh clone builds and tests with one command on macOS, Linux and Windows, and commits are checked by git hooks. There's no game code yet. The skeleton proves that the build, the test runner, CI and the hooks are wired up end to end.

- mise pins every tool the repo needs (cmake, ninja, hk, pkl) and has `build` and `test` tasks. The build is CMake + Ninja, with Release as the default build type (ADR 0006).
- SDL3 comes in through FetchContent, pinned with `URL_HASH`, the same way as in rodland-port. A `rodland` executable opens an empty window and quits on Escape or on closing the window.
- There's one trivial C test, run by ctest, so `mise run test` has something to run.
- hk runs on pre-commit: clang-format on C sources, typos on everything, actionlint on workflows. `hk install --mise` sets the hooks up.
- CI runs build + test on windows-latest, macos-latest and ubuntu-latest, with the same matrix and Linux packages as rodland-port. Actions are pinned by commit hash.

**Blocked by:** None (can start immediately).

- [x] `mise run build && mise run test` passes on a clean clone.
- [ ] `hk run pre-commit --all` passes. A deliberately misformatted C file makes it fail.
- [ ] CI is green on all three OSes.
- [ ] `mise run play` opens the empty window, and Escape closes it.

## Comments

**2026-12-17, implementation:** Verified locally on macOS: `mise run test` builds Release from an empty `build/`, and the smoke test passes. A misformatted `.c` file fails `hk run pre-commit` (exit 1), and a clean tree passes the clang-format and actionlint steps. `build/rodland` opens its window. Still to check by hand: the typos step (typos wasn't installed here), Escape closing the window, and CI. Pre-commit only checks (no `fix = true`) so that a misformatted file fails it; `hk fix` repairs. shellcheck is pinned because actionlint runs it, and an unpinned global mise shim makes that step error.

**2026-12-17, status check:** set back from `done` to `ready-for-human`, because three boxes are still unchecked. Still to do by hand:
- install typos (mise couldn't fetch it) and rerun `hk run pre-commit --all`;
- check that Escape closes the window;
- add a git remote: the repo has none, so CI has never run.
