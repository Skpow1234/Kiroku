# Kiroku - Local development

How to build, test and run Kiroku locally. The commands below work with v0.1.0 (M0). See
[architecture.md](architecture.md) for the layout (files marked planned arrive with later milestones).

## Quick start (this repo only)

Clone only this repo; nothing else is needed.

```powershell
git clone https://github.com/Skpow1234/Kiroku.git
cd Kiroku
```

Native Windows (gcc MinGW):

```powershell
cmake -S . -B build-win -G "MinGW Makefiles"
cmake --build build-win
ctest --test-dir build-win -L unit --output-on-failure
```

Native Windows (MSVC, from "Developer PowerShell for VS"):

```powershell
cmake -S . -B build-msvc
cmake --build build-msvc --config Debug
ctest --test-dir build-msvc -C Debug -L unit --output-on-failure
```

Podman (Linux, gcc):

```powershell
podman build -t kiroku-dev -f Containerfile .
podman run --rm -it -v "${PWD}:/work/Kiroku" -w /work/Kiroku kiroku-dev bash
# inside the container
cmake -S . -B build-linux -G Ninja
cmake --build build-linux
ctest --test-dir build-linux -L unit --output-on-failure
```

Use a separate build folder per environment (`build-win`, `build-linux`,
`build-msvc`) so CMake caches do not clash.

Warnings as errors (what [CONTRIBUTING.md](../CONTRIBUTING.md) requires before a push):

```powershell
podman run --rm -v "${PWD}:/work/Kiroku" -w /work/Kiroku kiroku-dev bash -c "cmake -S . -B build-linux -G Ninja -DKIROKU_WARNINGS_AS_ERRORS=ON && cmake --build build-linux && ctest --test-dir build-linux --output-on-failure"
```

CMake options:

| Option | Default | Meaning |
|--------|---------|---------|
| `KIROKU_WARNINGS_AS_ERRORS` | OFF | `-Werror` / `/WX` for the library, tests and examples |
| `KIROKU_BUILD_TESTS` | ON when top-level | unit and integration tests |
| `KIROKU_BUILD_EXAMPLES` | ON when top-level | `examples/stderr_demo.c` (also run as an integration test) |
| `KIROKU_BUILD_FUZZ` | OFF | the opt-in fuzz harness, see [Fuzzing](#fuzzing) |
| `KIROKU_STACK_BUF_SIZE` | 1024 | per-call stack buffer in bytes, 64 .. 16384 (cache variable) |
| `KIROKU_WITH_IRODORI` | OFF | reserved for the optional styled formatter (M2); ON stops configuration with an error until it exists |

Using Kiroku from another CMake project, pinned to an exact tag:

```cmake
include(FetchContent)
FetchContent_Declare(kiroku
  GIT_REPOSITORY https://github.com/Skpow1234/Kiroku.git
  GIT_TAG        v0.1.0)
FetchContent_MakeAvailable(kiroku)
target_link_libraries(app PRIVATE Kiroku::kiroku)
```

---

## Dependencies

Declared in [relations.md#requires](relations.md#requires). Kiroku's core
requires **nothing**, so nothing is fetched by default.

The only upstream is Irodori, and only for the optional styled formatter target. When
`KIROKU_WITH_IRODORI=ON` (default OFF) it is fetched by git tag with
CMake FetchContent, declared in `cmake/Dependencies.cmake` (planned, M2):

```cmake
# cmake/Dependencies.cmake
include(FetchContent)
set(IRODORI_TAG "v0.2.0" CACHE STRING "Irodori git tag to fetch (use a vX.Y.Z tag once released)")
FetchContent_Declare(irodori
  GIT_REPOSITORY https://github.com/Skpow1234/Irodori.git
  GIT_TAG        ${IRODORI_TAG})
FetchContent_MakeAvailable(irodori)   # provides Irodori::irodori
```

This file is only included when `KIROKU_WITH_IRODORI=ON`; with the option OFF nothing is fetched
(to be checked with `--network none`).

- One CACHE variable per dependency: `IRODORI_TAG`, pinned to the exact tag `v0.2.0`. (Bootstrap rule:
  until a tag exists, the default pin would be `main`; Irodori v0.2.0 already exists, so none is needed.)
- Irodori has no upstream, so nothing else is fetched transitively.
- Optional deps use the option `KIROKU_WITH_<DEP>` (default OFF), e.g.
  `-DKIROKU_WITH_IRODORI=ON` adds the `kiroku_irodori` target. The core never needs it.

---

## Working on several repos at once

The `Foundation/` folder holding all repos side by side is only a local
convenience; nothing in this repo requires it.

To use a local Irodori checkout instead of the fetched tag (only relevant with
`KIROKU_WITH_IRODORI=ON`), use CMake's built-in override:

```powershell
# native (any checkout of Irodori; use an absolute path)
cmake -S . -B build-win -G "MinGW Makefiles" -DKIROKU_WITH_IRODORI=ON -DFETCHCONTENT_SOURCE_DIR_IRODORI=C:/path/to/your/Irodori

# inside Podman (Foundation mounted at /work, see Podman section)
cmake -S . -B build-linux -G Ninja -DKIROKU_WITH_IRODORI=ON -DFETCHCONTENT_SOURCE_DIR_IRODORI=/work/Irodori
```

Offline: add `-DFETCHCONTENT_FULLY_DISCONNECTED=ON` together with the override.

Keep personal overrides in `CMakeUserPresets.json` (gitignored):

```json
{
  "version": 3,
  "configurePresets": [
    {
      "name": "local-irodori",
      "generator": "MinGW Makefiles",
      "binaryDir": "${sourceDir}/build-win",
      "cacheVariables": {
        "KIROKU_WITH_IRODORI": "ON",
        "FETCHCONTENT_SOURCE_DIR_IRODORI": "C:/path/to/your/Irodori"
      }
    }
  ]
}
```

Release flow: tag the upstream (Irodori) first -> bump `IRODORI_TAG` here ->
run the integration tests.

---

## Standalone mode

Works alone (clone this repo, run cmake, `ctest -L unit` passes):

- The whole core: levels, fields, loggers, sinks, formatters, escaping, redaction, ring buffer. No fakes
  are needed: unit tests **inject a fixed clock** and capture output with the **in-memory sink** (ring
  buffer or a callback that appends to a test buffer), so nothing depends on real time, real files or
  a terminal.
- With `KIROKU_WITH_IRODORI=ON`: the optional target builds against the Irodori headers fetched at the
  pinned tag, and its unit tests run against the real Irodori (it is pure: no I/O, no runtime, so there
  is nothing to fake). This needs network access or `-DFETCHCONTENT_SOURCE_DIR_IRODORI=...` once.

CTest labels:

| Label | Tests | Needs |
|-------|-------|-------|
| `unit` | Deterministic tests (M0, 11 executables): `level_filter`, `level_floor` (compile-time floor), `clock_time`, `format_text`, `fields_typed`, `escaping`, `truncation`, `hostile_input`, `sink_file_callback` (the `FILE*` tests use an anonymous `tmpfile()`), `logger_init` (buffers, lock hooks, custom formatter), `version_api`. Planned: logfmt / JSON golden lines, child loggers, ring buffer, redaction, soak, styled formatter (only with `KIROKU_WITH_IRODORI=ON`) | no terminal, no network, no named files, no real time (the option ON needs Irodori fetched once) |
| `integration` | M0: `file_sink_real` (named file: write, flush, reopen, append, failure), `default_clock` (the real wall clock), `example_stderr_demo` (runs the example). Planned: the fd sink and POSIX permissions, multi-threaded logging with a lock (M3), the styled formatter against real Irodori output | real files, the real clock; no real terminal needed, so they also run in Podman |
| `fuzz` | Only with `-DKIROKU_BUILD_FUZZ=ON`: `fuzz_text` replays 200000 deterministic pseudo-random inputs | nothing |

`ctest -L unit` is what CI runs on Windows; Linux CI runs everything.

### Fuzzing

The opt-in harness `tests/fuzz_text.c` feeds random bytes (messages, keys, every field type, random buffer
sizes) to the text formatter through an exact-size heap buffer and aborts on any record invariant violation
(more than one line, a control byte or ESC, invalid UTF-8, a record longer than its buffer). It is not part of
the default build.

```powershell
# deterministic smoke run (what ctest -L fuzz does), best combined with the sanitizers below
cmake -S . -B build-fuzz -DKIROKU_BUILD_FUZZ=ON
cmake --build build-fuzz
ctest --test-dir build-fuzz -L fuzz --output-on-failure
build-fuzz/fuzz_text 1000000        # more iterations
build-fuzz/fuzz_text corpus_file    # replay one input file
```

With a compiler that ships a coverage-guided fuzzer driver, build the same entry point for it:
`-DCMAKE_C_FLAGS="-fsanitize=fuzzer-no-link,address,undefined -DKIROKU_FUZZ_LIBFUZZER"` and link `fuzz_text`
with `-fsanitize=fuzzer` (the function `LLVMFuzzerTestOneInput` is then exported instead of `main`).

### Verification recipe

What was run for v0.1.0 (all in the Podman image, build trees in `/tmp` so the host folder stays clean):

```powershell
podman build -t kiroku-dev -f Containerfile .

# Debug, warnings as errors (the CONTRIBUTING.md command)
podman run --rm -v "${PWD}:/work/Kiroku" -w /work/Kiroku kiroku-dev bash -c "cmake -S . -B /tmp/b -G Ninja -DKIROKU_WARNINGS_AS_ERRORS=ON && cmake --build /tmp/b && ctest --test-dir /tmp/b --output-on-failure"

# Release, warnings as errors
podman run --rm -v "${PWD}:/work/Kiroku" -w /work/Kiroku kiroku-dev bash -c "cmake -S . -B /tmp/rel -G Ninja -DCMAKE_BUILD_TYPE=Release -DKIROKU_WARNINGS_AS_ERRORS=ON && cmake --build /tmp/rel && ctest --test-dir /tmp/rel --output-on-failure"

# AddressSanitizer + UndefinedBehaviorSanitizer, with the fuzz smoke test
podman run --rm -v "${PWD}:/work/Kiroku" -w /work/Kiroku kiroku-dev bash -c "cmake -S . -B /tmp/san -G Ninja -DCMAKE_BUILD_TYPE=Debug -DKIROKU_WARNINGS_AS_ERRORS=ON -DKIROKU_BUILD_FUZZ=ON -DCMAKE_C_FLAGS='-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer' -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined' && cmake --build /tmp/san && ctest --test-dir /tmp/san --output-on-failure"

# The core fetches nothing: configure, build and test with no network
podman run --rm --network none -v "${PWD}:/work/Kiroku" -w /work/Kiroku kiroku-dev bash -c "cmake -S . -B /tmp/nn -G Ninja -DKIROKU_WARNINGS_AS_ERRORS=ON && cmake --build /tmp/nn && ctest --test-dir /tmp/nn -L unit"
```

ThreadSanitizer is not part of the M0 recipe: M0 has no multi-threaded test (the `lock` / `unlock` hooks are
checked for call order only); real thread tests, and a TSan run for them, are an M3 deliverable.

Fakes (headers always come from upstream; fakes replace behavior only):

| Fake | Replaces upstream behavior | Minimal subset it must provide | Planned path |
|------|----------------------------|--------------------------------|--------------|
| none | - | The core has no upstream; Irodori is pure, so the optional target is tested against the real library | - |

Kiroku has no upstream behavior to fake. What it offers downstream (informational): the in-memory ring
sink and the injectable clock make a ready-made way for other projects to capture and assert on log
output in their own unit tests.

What can **not** run in a container: real Windows backends (the fd sink on Windows, the default
clock's local offset on Windows) and anything checking colors in a real terminal emulator. These
need native Windows runs; see [Native Windows](#native-windows-gcc--msvc).

---

## Podman

```powershell
# one-time: build the image
podman build -t kiroku-dev -f Containerfile .

# start a shell in the container (Foundation mounted so local overrides are visible)
podman run --rm -it -v "$((Resolve-Path ..).Path):/work" -w /work/Kiroku kiroku-dev bash

# inside the container
cmake -S . -B build-linux -G Ninja
# with a local Irodori override (optional styled formatter):
# cmake -S . -B build-linux -G Ninja -DKIROKU_WITH_IRODORI=ON -DFETCHCONTENT_SOURCE_DIR_IRODORI=/work/Irodori
cmake --build build-linux
ctest --test-dir build-linux -L unit --output-on-failure
```

Mounting only this repo also works (`-v "${PWD}:/work/Kiroku"`); the parent
mount is only needed for local overrides.

If the mount is empty, run `podman machine start` first and make sure the repo
is under a folder shared with the Podman machine (`C:\Users\...` by default).

Kiroku never needs a terminal, so `unit` and `integration` tests both run in the plain container.
Build in `/tmp` (for example `-B /tmp/b`) when you do not want build output in the host folder.

---

## Native Windows (gcc / MSVC)

Install a gcc toolchain (WinLibs build of MinGW-w64):

- Download: <https://winlibs.com/> (pick a UCRT, POSIX threads build)
- Or with winget: `winget install BrechtSanders.WinLibs.POSIX.UCRT`
- Alternative: MSYS2, <https://www.msys2.org/>

Open a new terminal so `gcc` is on `PATH`, then:

```powershell
gcc --version
cmake -S . -B build-win -G "MinGW Makefiles"
cmake --build build-win
ctest --test-dir build-win -L unit --output-on-failure
```

MSVC is also supported (see [tech-stack.md](tech-stack.md)); use the
"Developer PowerShell for VS" and `cmake -S . -B build-msvc`.

Windows notes: the core logs through `FILE*` and callbacks, which are portable, and the default clock uses the
standard C11 `timespec_get` (UTC), so M0 has no platform-specific code. The fd sink (M1) will map to `_write`
on Windows. Log files should be created with restrictive permissions (see [security.md](security.md)). M0 was
built and tested natively with MinGW gcc; MSVC is exercised by the CI `windows-msvc` job and has not been run
on the author's machine.
