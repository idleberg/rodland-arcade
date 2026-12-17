# 01: Toolchain skeleton

Status: ready-for-agent

**What to build:** A fresh clone builds and tests with one command on macOS, Linux and Windows, and commits are checked by git hooks. There's no game code yet. The skeleton proves that the build, the test runner, CI and the hooks are wired up end to end.

- mise pins every tool the repo needs (cmake, ninja, hk, pkl) and has `build` and `test` tasks. The build is CMake + Ninja, with Release as the default build type (ADR 0006).
- SDL3 comes in through FetchContent, pinned with `URL_HASH`, the same way as in rodland-port. A `rodland` executable opens an empty window and quits on Escape or on closing the window.
- There's one trivial C test, run by ctest, so `mise run test` has something to run.
- hk runs on pre-commit: clang-format on C sources, typos on everything, actionlint on workflows. `hk install --mise` sets the hooks up.
- CI runs build + test on windows-latest, macos-latest and ubuntu-latest, with the same matrix and Linux packages as rodland-port. Actions are pinned by commit hash.

**Blocked by:** None (can start immediately).

- [ ] `mise run build && mise run test` passes on a clean clone.
- [ ] `hk run pre-commit --all` passes. A deliberately misformatted C file makes it fail.
- [ ] CI is green on all three OSes.
- [ ] `mise run play` opens the empty window, and Escape closes it.

## Comments
