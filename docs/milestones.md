# Kiroku - Milestones

## Milestones

| Milestone | Release tag | Requires (upstream) |
|-----------|-------------|---------------------|
| M0 — Levels, text, sinks, clock | v0.1.0 | none |
| M1 — Typed fields, child loggers, logfmt, JSON, escaping | v0.2.0 | none |
| M2 — Styled console formatter, ring buffer, redaction | v0.3.0 | Irodori >= v0.2.0 (optional target `kiroku_irodori` only) |
| M3 — Hardening | v0.4.0 | none |

See [relations.md#requires](relations.md#requires) for the authoritative dependency table.
Features beyond M3 are in [roadmap.md](roadmap.md).

### M0 — Levels, text, sinks, clock (release: v0.1.0)
**Goal:** Leveled logging to a `FILE*` or a callback, in plain text, with a clock the caller can inject, testable without a terminal.

**Deliverables:**
- [ ] Levels (`trace` .. `fatal`, `off`), per-logger threshold, level-check macros that skip argument evaluation
- [ ] Plain text formatter with bounded record size (truncate and mark)
- [ ] Sinks: `FILE*`, callback, null
- [ ] Injectable clock; RFC 3339 timestamps in UTC and with an offset
- [ ] Logger init with caller-provided or bounded stack buffer
- [ ] Unit tests with a fixed clock and a callback sink that captures records
- [ ] Example that logs to stderr (no dependencies)

**Verify:** `ctest -L unit` passes; with a fixed clock a record is byte-for-byte identical on every run; a disabled level does not evaluate its arguments.
**Requires:** none.

### M1 — Typed fields, child loggers, logfmt, JSON, escaping (release: v0.2.0)
**Goal:** Typed key-value fields in three formats, safe against log injection.

**Deliverables:**
- [ ] Typed fields: string, int64, uint64, double, bool, bytes-as-hex, error code
- [ ] Child loggers with preset fields (bounded, borrowed)
- [ ] logfmt formatter and JSON lines formatter (always valid JSON, also when truncated)
- [ ] Escaping of newlines, control characters, ANSI escapes and invalid UTF-8 in keys and values
- [ ] fd sink
- [ ] Optional caller / file / line capture

**Verify:** `ctest -L unit` passes; every JSON line parses; no input byte sequence produces a second line or a raw ESC in any formatter's output.
**Requires:** none.

### M2 — Styled console formatter, ring buffer, redaction (release: v0.3.0)
**Goal:** A colored console formatter (optional), an in-memory sink for UI widgets and tests, and a way to keep secrets out of logs.

**Deliverables:**
- [ ] Optional target `kiroku_irodori` (`KIROKU_WITH_IRODORI`, default OFF): colored levels, dim timestamps, aligned keys; honors the color level and `NO_COLOR`
- [ ] In-memory ring-buffer sink (caller-provided memory, oldest records dropped, read-out API)
- [ ] Redaction hook: fields marked sensitive are replaced before formatting
- [ ] Example that logs to a ring buffer and prints it (the TUI pattern, no TUI required)
- [ ] Document the TUI logging pattern and the optional default logger decision

**Verify:** with the option ON, `ctest -L unit` covers colored output per color level and `NO_COLOR`; with the option OFF the core builds and passes with nothing fetched; the ring-buffer example prints the last N records.
**Requires:** Irodori >= v0.2.0 (truncate / pad / degrade exist), only for the optional `kiroku_irodori` target.

### M3 — Hardening (release: v0.4.0)
**Goal:** Prove the formatters and the locking option hold up under hostile input and concurrency.

**Deliverables:**
- [ ] Thread-safety tests (several threads, one logger with a lock, one sink)
- [ ] Fuzzing harnesses for the formatters and the escape layer
- [ ] Size caps verified: record, preset fields, key length, ring capacity
- [ ] Soak: millions of records with no growth in memory
- [ ] Sanitizer runs (address, undefined) in the verification recipe

**Verify:** the soak and size-cap tests (`ctest -L unit`) pass; the thread tests (`ctest -L integration`) pass repeatedly; the fuzz harnesses run clean for a fixed budget.
**Requires:** none.

---

## Success metrics

1. A disabled level costs one comparison and evaluates none of its arguments.
2. No hidden heap allocation while logging; the record size is bounded and documented.
3. Tests are deterministic: injected clock + in-memory sink, no terminal, no network.
4. No input value (newlines, control characters, ANSI escapes, invalid UTF-8) can forge or split a record.
5. Every JSON line parses, including truncated ones.
6. Sensitive fields never reach any sink.
7. Kiroku compiles with the optional target OFF and the core fetches nothing.
8. No Kiroku core translation unit includes an Irodori header.

---

## Suggested start

Guidance, not a requirement: the core milestones (M0, M1, M3) need no upstream and can start any
time. The styled console formatter (M2) is only worth building once Irodori has truncate / pad /
degrade (Irodori >= v0.2.0). Start with M0 because a bounded text record and a fake clock are the
foundation every later formatter and test builds on.
