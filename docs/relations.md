# Kiroku - Relations

## Requires

| Dependency | Kind | Min version | Linked in | Used for |
|------------|------|-------------|-----------|----------|
| none (core) | - | - | core | The core uses only the C standard library; it contains no Irodori types and fetches nothing |
| Irodori | optional | v0.2.0 (M1: truncate / pad / color degrade exist) | optional target `kiroku_irodori` (option `KIROKU_WITH_IRODORI`, default OFF) | Styled console formatter: colored levels, dim timestamps, aligned keys, degraded to the caller's `irodori_color_level` (`kiroku_irodori.c`, header `kiroku/irodori.h`). Pinned by `IRODORI_TAG` = `v0.2.0` in `cmake/Dependencies.cmake` (planned); fetched only when the option is ON |

Summary: **Requires: nothing** for the core; Irodori >= v0.2.0 only when `KIROKU_WITH_IRODORI=ON`.

Not dependencies: Kuchi, Chakai, Ishidatami, any runtime, any terminal library, threads, a network. Irodori
has no upstream of its own, so nothing is fetched transitively. This table is the only place
dependencies are stated authoritatively; other docs point here.

---

## Layering rules

| May depend on | Must not |
|---------------|----------|
| Nothing in the core (C standard library only, own structs) | Irodori, Kuchi, Chakai or any other repo; writing to the terminal; threads that the caller did not ask for |
| Irodori (styles, width, degrade) **only** in the optional `kiroku_irodori` target, when `KIROKU_WITH_IRODORI=ON` | Irodori types or headers in the core; making Irodori required to build or unit-test the core |

Kiroku only knows its upstream (see [Requires](#requires)). It makes no promises about its consumers.

---

## Place in the stack

```text
 (informational) apps, runtimes, tools         <- consumers, not a promise
        │   pass a logger / a sink around
        │
      Kiroku   ← you are here
        ├── core: levels, fields, loggers, sinks, formatters; requires nothing
        └── kiroku_irodori (optional styled console formatter, KIROKU_WITH_IRODORI=ON)
                │
                ▼  UPSTREAM (requires Irodori >= v0.2.0)
             Irodori  (styles, width, color degrade)
```

Only the optional target points upstream to Irodori; the core has no upstream. The caller (an app or a
runtime) decides the color level and passes it in; Kiroku never learns about terminal capability
detection libraries.

---

## Relation to other packages

| Package | Relationship |
|---------|----------------|
| **Irodori** | Upstream, optional: styles the console formatter (see [Requires](#requires)) |
| **Kogatana** | Informational: its `log` command or output could use Kiroku |
| **Chakai** | Informational: a debug sink of a Chakai-based app could be a Kiroku logger; Chakai does not link Kiroku |
| **Enpei / Kura** | Informational: session logs could be written through Kiroku |
| **Koe** | Informational: a possible user |
| **Apps** | Informational: any C17 program that wants structured logs, especially full-screen TUIs that log to a file or a ring buffer (see [architecture.md](architecture.md#use-case-logging-from-a-full-screen-tui)) |
| **Kuchi / Ishidatami / Todomari / Ryouiki / Toi** | Not depended on |

Consumer rows are informational, not a promise.
