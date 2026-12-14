# Kiroku

**記録** — *record / log*  
Structured, leveled logging for C17 programs. C17 static library.

**Requires:** nothing (core); Irodori >= v0.2.0 only for the optional `kiroku_irodori` styled console formatter target (`KIROKU_WITH_IRODORI`, default OFF).

## Status

**v0.1.0 (milestone M0) is implemented**: levels and level-check macros, the plain text formatter with a
bounded record size, `FILE*` / callback / null sinks, an injectable clock with RFC 3339 timestamps, typed
fields and log-injection-safe escaping. Everything is experimental until v1.0.0. Not implemented yet:
child loggers, logfmt and JSON formatters, the fd sink (M1), the styled console formatter, ring buffer and
redaction (M2), and the hardening work (M3). See [docs/milestones.md](docs/milestones.md) and
[docs/contract.md](docs/contract.md).

## Quick start

```c
#include <kiroku/kiroku.h>

int main(void)
{
    KirokuSink sink = kiroku_sink_file(stderr);
    KirokuConfig cfg = {.level = KIROKU_LEVEL_INFO, .sink = &sink};
    KirokuLogger lg;

    if (kiroku_logger_init(&lg, &cfg) != KIROKU_OK) {
        return 1;
    }
    KIROKU_INFO(&lg, "listening", KIROKU_FIELDS(kiroku_u64("port", 8080u)));
    KIROKU_DEBUG(&lg, "not shown: below the threshold", KIROKU_NOFIELDS);
    KIROKU_ERROR(&lg, "open failed", KIROKU_FIELDS(kiroku_str("name", "my file.txt"), kiroku_err("errno", 2)));
    return 0;
}
```

Output (one line per record; the timestamp is the real UTC time unless you inject a clock):

```text
2026-12-14T06:34:00.123Z INFO  "listening" port=8080
2026-12-14T06:34:00.123Z ERROR "open failed" name="my file.txt" errno=2
```

Values are escaped, so input such as `"x\n2026-12-14T00:00:00Z FATAL ..."` or an ESC byte can never forge
another record or reach a terminal as a control sequence. Use `KIROKU_NOFIELDS` for a call without fields.

Build and test (details in [docs/development.md](docs/development.md)):

```powershell
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Use it from another CMake project with FetchContent pinned to a tag, then
`target_link_libraries(app PRIVATE Kiroku::kiroku)`.

## Documentation

All project documentation lives in [`docs/`](docs/).

| Doc | What it covers |
|-----|----------------|
| [docs/overview.md](docs/overview.md) | What the project is, in/out of scope, summary |
| [docs/architecture.md](docs/architecture.md) | Suggested layout, API sketch, buffer and threading decisions, best approaches, tradeoffs |
| [docs/relations.md](docs/relations.md) | Requires table, place in the stack and relation to other packages |
| [docs/contract.md](docs/contract.md) | Public headers, implemented API (v0.1.0), versioning, API stability, decisions, open items |
| [docs/tech-stack.md](docs/tech-stack.md) | Language (C17), build, platform and library choices |
| [docs/milestones.md](docs/milestones.md) | Milestones M0-M3 and success metrics |
| [docs/roadmap.md](docs/roadmap.md) | Backlog of features beyond M3 (not a commitment) |
| [docs/security.md](docs/security.md) | Log injection, redaction, size caps, file permissions |
| [docs/development.md](docs/development.md) | Build, test and run locally (Podman and native gcc), dependencies, standalone mode |

## Root files

- `CMakeLists.txt` - the build (static library `kiroku`, alias `Kiroku::kiroku`)
- `include/kiroku/kiroku.h` - the public header; `src/` - the implementation; `tests/` - unit, integration and fuzz
  tests; `examples/` - `stderr_demo.c`; `.github/workflows/ci.yml` - CI
- `CHANGELOG.md` - release notes
- `Containerfile` - Linux (gcc) build/test image for Podman or Docker
- `CONTRIBUTING.md` - rules: compile and test before pushing; at least 5 unit tests per feature (read it before contributing)

## How to reference these docs

- **Inside this repo:** use relative links, e.g. `[architecture](docs/architecture.md)` from the root, or `[relations](relations.md)` between docs.
- **To a section:** append the heading anchor, e.g. `docs/milestones.md#milestones`.
- **From another project:** use plain text `Kiroku/docs/<doc>.md` or the GitHub URL `https://github.com/Skpow1234/Kiroku/blob/main/docs/<doc>.md`. Repos are independent; the sibling-folder layout (`Foundation/`) is only a local convenience.
- **In chat or commits:** use the short form `Kiroku/docs/<doc>.md` (for example `Kiroku/docs/tech-stack.md`).

## Tech stack at a glance

C17. See [docs/tech-stack.md](docs/tech-stack.md) for details.

Build and run: [docs/development.md](docs/development.md) (Podman `Containerfile` included).
