# Kiroku - Contract

Public surface and versioning policy. **Nothing is implemented yet**: every header below is an API
sketch derived from [architecture.md](architecture.md), marked experimental, and may change before the
first release. Deviations will be listed here once code exists.

## Public headers

| Header | Purpose | Stability |
|--------|---------|-----------|
| `include/kiroku/kiroku.h` | Main public header (planned, M0-M2): `KirokuLevel`, `KirokuField` and the `kiroku_str` / `_i64` / `_u64` / `_f64` / `_bool` / `_hex` / `_err` / `_sensitive` constructors, `KirokuTime` and `KirokuClockFn`, `KirokuConfig`, `KirokuLogger`, `kiroku_logger_init` / `_child`, `kiroku_set_level`, `kiroku_enabled`, `kiroku_log`, the `KIROKU_<LEVEL>` macros, sinks (`kiroku_sink_file` / `_fd` / `_callback` / `_ring` / `_null`), formatters (`kiroku_format_text` / `_logfmt` / `_json`), the ring buffer, the redaction hook, the optional default logger, version macros | experimental, not implemented |
| `include/kiroku/irodori.h` | Optional styled console formatter (planned, M2): `KirokuIrodoriConfig`, `kiroku_irodori_formatter`, `kiroku_irodori_apply_no_color`. Only built when `KIROKU_WITH_IRODORI=ON`; includes `<irodori/irodori.h>` | experimental, not implemented |

The core header contains no Irodori types. The optional header is separate, is never included by
`kiroku.h`, and is consumed through FetchContent like the rest (see
[development.md](development.md#dependencies)).

---

## Versioning

- Release tags follow the Foundation scheme: M0 -> `v0.1.0`, M1 -> `v0.2.0`,
  M2 -> `v0.3.0`, M3 -> `v0.4.0`.
- `v1.0.0` = success metrics met (see [milestones.md](milestones.md)) and the
  contract declared stable.
- All 0.x releases: a minor bump MAY break the API.
- Version macros in `kiroku.h`: `KIROKU_VERSION_MAJOR`,
  `KIROKU_VERSION_MINOR`, `KIROKU_VERSION_PATCH`.
- Exported CMake target: `Kiroku::kiroku`; the plain target `kiroku` is
  also created. The optional target is `kiroku_irodori` (alias `Kiroku::irodori`).
- Consumers pin an **exact tag** (their `KIROKU_TAG`).
- Upgrade flow: tag Kiroku first, then consumers bump their `KIROKU_TAG`.
  Kiroku itself bumps `IRODORI_TAG` only when the optional target needs a newer Irodori.

---

## API stability

| API group | Status | Notes |
|-----------|--------|-------|
| Levels and level check (`KirokuLevel`, `kiroku_enabled`, `KIROKU_<LEVEL>` macros) | experimental | Obvious core; the first candidate to be declared stable |
| Logger (`KirokuConfig`, `KirokuLogger`, `kiroku_logger_init`, `kiroku_log`) | experimental | Core; struct layouts may change in 0.x |
| Fields (`KirokuField`, constructors, `kiroku_sensitive`) | experimental | Planned for M1; the set of types is from the product definition |
| Child loggers (`kiroku_logger_child`) | experimental | Planned for M1; preset-field limit and lifetime rules not final |
| Clock and time (`KirokuTime`, `KirokuClockFn`) | experimental | M0 |
| Sinks (`FILE*`, fd, callback, null) | experimental | M0 / M1 |
| Ring-buffer sink and read-out API | experimental | M2; read-out shape is an open item |
| Formatters: text | experimental | M0; exact line layout may change in 0.x |
| Formatters: logfmt, JSON lines | experimental | M1; field order and reserved keys are open items |
| Redaction hook | experimental | M2 |
| Default logger (`kiroku_default`, `kiroku_set_default`) | experimental | Existence and default build setting undecided |
| Styled console formatter (`kiroku_irodori`, `kiroku/irodori.h`) | experimental | Optional target, OFF by default, M2 |
| Version macros | experimental | Names fixed by the Foundation scheme |
| Anything not declared in `kiroku.h` / `irodori.h` | internal | No promises |

Everything is `experimental` until v1.0.0.

---

## Conventions

- Symbol prefix `kiroku_` (types `Kiroku*`, macros `KIROKU_*`).
- **Ownership / lifetime:** loggers, sinks, formatters and the ring buffer are caller-owned structs;
  Kiroku allocates nothing and frees nothing. Field strings and byte pointers are **borrowed**: they must
  stay valid until `kiroku_log` returns, except the preset fields of a child logger, which must stay
  valid for the lifetime of that logger. A child must not outlive its parent's sink and formatter.
- **Error handling:** functions return `int`: `0` on success, a negative code on failure (invalid
  argument, sink write failure). Invalid input is **rejected**, never sanitized into something else
  (exception: escaping of log content, which is the point of the library). A logging call never
  aborts and never writes past a buffer; a failing sink makes `kiroku_log` return an error, the caller
  may ignore it.
- **Bounded output:** a record never exceeds the buffer size; it is truncated and marked
  (`truncated=1`; in JSON `"truncated":true`) instead.
- **No allocation** while logging; no `printf`-style format taken from the caller.
- **Thread safety:** no hidden shared state. Distinct loggers with distinct sinks may be used from
  distinct threads. A logger shared between threads, or several loggers sharing one sink, must be
  configured with the same `lock` / `unlock` callbacks; without them concurrent use is undefined.
  Kiroku starts no threads. The lock is held while formatting and writing one record.
- **No hidden global state:** the only global is the optional default logger, and only if that option
  exists (see Open items). Kiroku never reads the environment in the core and never opens a file or a
  terminal on its own.
- **No console I/O** unless the caller passes `stdout` / `stderr` as a sink.
- Static library only: source compatibility, no ABI promise.

---

## Compatibility

| Kiroku | Works with |
|--------|------------|
| core (current: documentation only) | no upstream |
| `kiroku_irodori` (optional), planned for v0.3.0 | Irodori >= v0.2.0 (M1: truncate / pad / degrade exist); to be built and tested against exactly `IRODORI_TAG` = `v0.2.0` |

Mirrors the [Requires](relations.md#requires) table. See `CHANGELOG.md` at the repo root for
per-release changes.

---

## Decisions (proposed before M0)

Not final: proposals recorded so the first implementation starts from a stated position. They become
decisions when M0 / M1 land and this section is updated.

- **Buffers:** bounded stack buffer, default `KIROKU_STACK_BUF_SIZE` = 1024 bytes (compile-time
  option, with a hard ceiling), optional caller buffer per logger; no heap while logging.
- **Truncation:** truncate and mark, JSON stays valid.
- **Messages:** plain strings, never format strings; data goes in fields.
- **Locking:** caller-supplied lock / unlock callbacks, off by default; no thread library.
- **Time:** the clock returns `KirokuTime` (seconds, nanoseconds, UTC offset); formatters never call
  the system clock or time zone code, so injected clocks give identical output everywhere. The default
  clock may use platform code.
- **Timestamp format:** RFC 3339, `Z` for UTC or `+hh:mm` / `-hh:mm`, millisecond precision by default.
- **Level names:** lowercase in logfmt / JSON (`trace` .. `fatal`); fixed-width uppercase in text.
- **One write per record:** the formatted record, including the trailing newline, goes to the sink in
  a single call.
- **Escaping:** `\n`, `\r`, `\t`, `\\`, `\"` and `\xNN` for other control bytes; JSON uses `\u00NN` and
  `\ufffd` for invalid UTF-8.

---

## Open items

- Whether the optional default logger exists at all, and whether it is compiled in by default.
- Final macro shape for fields (`KIROKU_FIELDS(...)` / `KIROKU_NOFIELDS`) and how to support a call with
  zero fields portably in C17 without a GNU extension.
- Handling of field keys that collide with the reserved keys (`ts`, `level`, `msg`, `file`, `line`):
  rename, prefix or reject.
- Duplicate keys between preset fields and call fields: keep both, last wins, or reject.
- Maximum preset fields per child logger (default 8 proposed) and maximum key length.
- Default `KIROKU_STACK_BUF_SIZE` and the compile-time ceiling.
- Ring-buffer API: copy-out vs borrowed pointers, how a UI thread reads it while another thread
  writes, and what happens to records larger than the ring.
- Redaction hook shape: a marker flag only, a callback `(key) -> replacement`, or both; the default
  replacement text.
- Whether Kiroku offers a helper that opens a log file with restrictive permissions (core stays
  portable) or leaves it to the caller.
- Flush policy: flush on every record, on `error` and above, or never (caller decides).
- Precision of timestamps (milliseconds vs nanoseconds) and the local-offset source of the default
  clock.
- Representation of `double` (shortest round-trip vs fixed precision; NaN and infinity in JSON).
- Whether `NO_COLOR` handling belongs in `kiroku_irodori` (proposed) or is left to the caller entirely.
- Whether the styled formatter pads keys with Irodori's width functions (wide characters) or stays ASCII.
- Whether `fatal` terminates the process (proposed: no, Kiroku never exits or aborts on its own).
- Windows: fd sink semantics (`_write` / handles) and the default clock's local offset.
- The fuzzing harness: a function taking (data, size) vs a plain corpus runner, and whether it gets a
  CTest label.
