# Kiroku

**記録** — *record / log*  
Structured, leveled logging for C17 programs. C17 static library.

**Requires:** nothing (core); Irodori >= v0.2.0 only for the optional `kiroku_irodori` styled console formatter target (`KIROKU_WITH_IRODORI`, default OFF).

## Status

Documentation baseline only: there is no code, no `CMakeLists.txt` and no tests yet. Every API in
these docs is a sketch, marked experimental and not implemented. See
[docs/milestones.md](docs/milestones.md) for the plan (M0 -> v0.1.0).

## Documentation

All project documentation lives in [`docs/`](docs/).

| Doc | What it covers |
|-----|----------------|
| [docs/overview.md](docs/overview.md) | What the project is, in/out of scope, summary |
| [docs/architecture.md](docs/architecture.md) | Suggested layout, API sketch, buffer and threading decisions, best approaches, tradeoffs |
| [docs/relations.md](docs/relations.md) | Requires table, place in the stack and relation to other packages |
| [docs/contract.md](docs/contract.md) | Public headers (API sketch), versioning, API stability, open items |
| [docs/tech-stack.md](docs/tech-stack.md) | Language (C17), build, platform and library choices |
| [docs/milestones.md](docs/milestones.md) | Milestones M0-M3 and success metrics |
| [docs/roadmap.md](docs/roadmap.md) | Backlog of features beyond M3 (not a commitment) |
| [docs/security.md](docs/security.md) | Log injection, redaction, size caps, file permissions |
| [docs/development.md](docs/development.md) | Build, test and run locally (Podman and native gcc), dependencies, standalone mode |

## Root files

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
