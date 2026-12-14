# Kiroku - Tech stack

## Tech stack

| Choice | Recommendation |
|--------|----------------|
| Language | **C17** |
| Build | CMake target `kiroku` (static, exported as `Kiroku::kiroku`); deps are fetched by tag via FetchContent (see [development.md](development.md)) |
| Containers | Podman (Linux gcc image via `Containerfile`); see [development.md](development.md) |
| Test | Deterministic unit tests: injected clock + in-memory sink, golden lines per formatter; fuzz harnesses for formatters (M3) |
| Deps | **Zero** deps in the core (C standard library only); optional Irodori styled formatter in a tiny target (`kiroku_irodori`, `KIROKU_WITH_IRODORI`, default OFF), fetched by tag via FetchContent (see [development.md](development.md)) |
| Requires | See [relations.md#requires](relations.md#requires) (the Irodori requirement applies to the optional target only; the core has no gate) |
| Output formats | Plain text, logfmt, JSON lines (one JSON object per line); timestamps in RFC 3339 |
| Platforms | Portable C17 for the core (`FILE*`, callbacks, ring buffer). The fd sink and the default clock use thin platform code (POSIX `write` / Windows `_write`; `timespec_get`) |
| Threads | No thread library: locking is through caller-supplied callbacks |
