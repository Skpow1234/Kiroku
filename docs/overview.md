# Kiroku

**記録** — *record / log*  
Structured, leveled logging for C17 programs. C17 static library.

**Kiroku** turns "something happened" into one well-formed line: a level, a timestamp, a message and
typed key-value fields, written to a sink you choose (a `FILE*`, a file descriptor, a callback, an
in-memory ring buffer or nowhere) through a formatter you choose (plain text, logfmt or JSON lines).
The core needs no dependencies, hides no heap allocation on the hot path, keeps no global state
(except an optional default logger) and costs almost nothing when a level is disabled.

---

## What we are building

A small **structured logging** library that:

1. Filters by level (`trace`, `debug`, `info`, `warn`, `error`, `fatal`) with a cheap check before any field is evaluated
2. Attaches typed fields (string, int64, uint64, double, bool, bytes as hex, error code) instead of formatting free text
3. Lets the caller inject the clock, so output is deterministic in tests (RFC 3339, UTC or local offset)
4. Offers logger objects with preset fields (child loggers) such as `component=net`
5. Writes through pluggable sinks and formatters, always into caller-provided or bounded stack buffers
6. Escapes control characters, newlines and ANSI escapes in values, so a value can never forge a log line
7. Offers an optional styled console formatter (target `kiroku_irodori`) with colored levels and aligned keys
8. Never paints a full-screen UI and never owns a terminal: it only produces bytes for a sink

Typical uses: a full-screen TUI that logs to a file or to a ring buffer a UI widget displays (it cannot
write to stdout/stderr without corrupting the screen), a command-line tool with `--verbose`, a daemon
that writes JSON lines, tests that assert on captured records.

Kiroku is an independent repo, consumable by tag. Its core requires nothing; the optional styled
formatter is described in [relations.md#requires](relations.md#requires).

### In scope

| Area | Details |
|------|---------|
| Levels | `trace`, `debug`, `info`, `warn`, `error`, `fatal`; per-logger threshold; macros with a level check (near-zero cost when disabled) |
| Fields | Typed key-value fields: string, int64, uint64, double, bool, bytes-as-hex, error code |
| Time | Caller-injectable clock; RFC 3339 timestamps in UTC or with a local offset |
| Loggers | Logger objects with preset fields; child loggers inherit and extend them |
| Sinks | `FILE*`, file descriptor, callback, in-memory ring buffer (tests, UI widgets), null |
| Formatters | Plain text, logfmt, JSON lines |
| Buffers | Caller-provided buffer or bounded internal stack buffer; no hidden heap on the hot path |
| Threading | Per-logger lock option (caller-supplied lock callbacks); documented guarantees |
| Capture | Optional caller / file / line capture |
| Styled console | Optional `kiroku_irodori` formatter: colored levels, dim timestamps, aligned keys; honors the color level and `NO_COLOR` (needs Irodori, see [relations.md#requires](relations.md#requires)) |
| Safety | Escaping of control characters and ANSI escapes, redaction hook for sensitive keys, bounded record size, no printf-style user-controlled format |
| Later | Rate limiting / dedupe (see [roadmap.md](roadmap.md)) |

### Out of scope (early)

- Rendering or owning a UI (Irodori styles text; a widget in an app draws the ring buffer)
- Log shipping, network sinks, aggregation or search
- Asynchronous queues, rotation and background threads (see [roadmap.md](roadmap.md))
- A printf-style `log("... %s", user_text)` API (the fields API replaces it on purpose)
- Parsing logs back (a reader/tail helper is on the [roadmap](roadmap.md))

---

## Summary

| Question | Answer |
|----------|--------|
| What is Kiroku? | **Structured, leveled logging** with typed fields and pluggable sinks and formatters |
| MVP? | Levels + text formatter + `FILE*` / callback sinks + injectable clock |
| Must not? | Write to the terminal on its own, allocate on the hot path, or let a value forge a record |
| Motto? | One event, **one line**, safe by construction |
