# Kiroku - Local development

How to build, test and run Kiroku locally. **There is no `CMakeLists.txt` yet** (documentation
baseline only): the commands below are the plan and start working with M0. See
[architecture.md](architecture.md) for the planned layout.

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

Planned CMake options: `KIROKU_WARNINGS_AS_ERRORS` (default OFF), `KIROKU_BUILD_TESTS` and
`KIROKU_BUILD_EXAMPLES` (default ON only when Kiroku is the top-level project), `KIROKU_WITH_IRODORI`
(default OFF).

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

CTest labels (planned):

| Label | Tests | Needs |
|-------|-------|-------|
| `unit` | Deterministic tests: levels and level-check macros (arguments not evaluated when disabled), text / logfmt / JSON golden lines with a fixed clock, every field type, child loggers, escaping, truncation, ring buffer, redaction, size-cap and soak tests; styled formatter tests (only with `KIROKU_WITH_IRODORI=ON`) | no terminal, no network (the option ON needs Irodori fetched once) |
| `integration` | Real file and fd sinks (write, reopen, read back, permissions on POSIX), multi-threaded logging with a lock (M3), the example programs, the styled formatter against real Irodori output at each color level | real files, real threads; no real terminal needed, so they also run in Podman |

Fuzz harnesses for the formatters (M3) are opt-in build targets, not part of the default CTest run.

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

Windows notes: the core logs through `FILE*` and callbacks, which are portable. The fd sink maps to
`_write` on Windows. Log files should be created with restrictive permissions (see
[security.md](security.md)). The Windows backends are not verified until the first native run.
