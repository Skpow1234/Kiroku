# Contributing to Kiroku

These rules apply to every change, from humans and AI agents alike. Read this file before contributing.

## Rule 1 - Always compile and test before pushing

Never push code that has not been built and tested locally. CI is a second check,
not a substitute.

Before every `git push` that touches code, build and test on Linux in Podman with
warnings as errors (run from the root of this repo, in PowerShell):

```powershell
podman build -t kiroku-dev -f Containerfile .
podman run --rm -v "${PWD}:/work/Kiroku" -w /work/Kiroku kiroku-dev bash -c "cmake -S . -B build-linux -G Ninja -DKIROKU_WARNINGS_AS_ERRORS=ON && cmake --build build-linux && ctest --test-dir build-linux --output-on-failure"
```

- All tests must pass and the build must have **zero warnings**. If either fails, do not push.
- If you changed the optional Irodori formatter (`include/kiroku/irodori.h`, its source file, its
  tests), also build and test with `-DKIROKU_WITH_IRODORI=ON`, and check that the core still builds
  with the option OFF (nothing fetched).
- If you test against local checkouts of upstream repos, add the
  `-DFETCHCONTENT_SOURCE_DIR_<DEP>=...` flags from [docs/development.md](docs/development.md).
- If you changed platform-specific code (a Windows or POSIX backend such as the fd sink or the
  default clock, or CMake logic), also build that platform. Native is best; if the toolchain is
  missing, at least cross-compile. State in the commit message which platforms were **not** run.
- If you changed anything covered by the `integration` tier (real files and fds, threads, the real
  Irodori), run those tests too (`ctest -L integration`).
- Docs-only changes do not need a build, but tables, links and code fences must stay valid.
- Changes to the escape layer or the formatters should also run the sanitizer and fuzz recipe in
  [docs/development.md](docs/development.md#verification-recipe).

## Rule 2 - At least 5 unit tests per feature

Every feature ships with **at least 5 unit tests in the same commit**.

- **Feature** = a public API function or group of functions, a sink, a formatter, a macro,
  a milestone deliverable, or any user-visible behavior change.
- **Test** = a separate, named test case that checks something different. Five asserts
  inside one test case count as one test.
- Unit tests carry the CTest label `unit`: fast, deterministic, no real terminal and no
  network. Inject a fixed clock and use the in-memory sink instead of real time and real files (see
  [docs/development.md](docs/development.md#standalone-mode)). `integration` tests are welcome
  but do **not** count toward the 5.
- Cover a sensible mix, not five copies of the happy path:
  1. normal use,
  2. a boundary or edge case (empty, zero, maximum, exact buffer size, truncation),
  3. invalid input or an error path (`NULL`, bad arguments, malformed UTF-8, control characters),
  4. repeated calls or lifecycle/state (call twice, create then destroy, child of a child),
  5. at least one more case specific to the feature (for example a different formatter, a disabled
     level, or an ordering case).
- **Bug fixes** add at least one regression test that fails without the fix. A regression
  test does not replace the 5 tests required for a new feature.
- A milestone checkbox in `docs/milestones.md` may only be ticked once its feature has its 5
  tests and they pass.

## Rule 3 - No `.cursor` folder

Do not commit a `.cursor` folder (or any other editor/agent-specific configuration) to this repo.
Personal tooling settings stay local; `.gitignore` covers build output and local CMake presets only.

## Before you open a PR or push

- [ ] Build is warning-free and `ctest` passes locally (Rule 1)
- [ ] New feature has at least 5 unit tests (Rule 2)
- [ ] No `.cursor` folder or editor-specific files added (Rule 3)
- [ ] `CHANGELOG.md` updated under `## [Unreleased]`
- [ ] Docs changed if the public API or behavior changed (`docs/contract.md`, `docs/development.md`)
- [ ] Commit message lists any platform or test tier that was **not** run
