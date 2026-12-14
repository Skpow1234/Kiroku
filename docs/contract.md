# Kiroku - Contract

Public surface and versioning policy. **M0 (v0.1.0) is implemented**: levels, the plain text formatter,
the `FILE*` / callback / null sinks, the injectable clock, typed fields, caller or stack buffers and the
log-injection protections described below. Everything is still marked experimental. The parts of
[architecture.md](architecture.md) that are not listed under "Implemented API" are plans for M1-M3 and may
change before their release.

## Public headers

| Header | Purpose | Stability |
|--------|---------|-----------|
| `include/kiroku/kiroku.h` | Main public header. **Implemented (M0, v0.1.0):** version macros, limits, result codes, `KirokuLevel`, `KirokuTime` / `KirokuClockFn` / `kiroku_clock_utc` / `kiroku_time_rfc3339`, `KirokuField` and the `kiroku_str` / `_strn` / `_i64` / `_u64` / `_f64` / `_bool` / `_hex` / `_err` constructors, `KirokuRecord`, `KirokuFormatter` and `kiroku_format_text`, `KirokuSink` and `kiroku_sink_file` / `_callback` / `_null`, `KirokuConfig`, `KirokuLogger`, `kiroku_logger_init`, `kiroku_set_level`, `kiroku_enabled`, `kiroku_log`, the `KIROKU_<LEVEL>` / `KIROKU_FIELDS` / `KIROKU_NOFIELDS` macros. **Planned:** `kiroku_sensitive` (M2), `kiroku_logger_child` and `capture_caller` (M1), `kiroku_format_logfmt` / `_json` (M1), `kiroku_sink_fd` (M1), `kiroku_sink_ring` and the ring buffer (M2), the redaction hook (M2), the optional default logger | experimental; M0 part implemented |
| `include/kiroku/irodori.h` | Optional styled console formatter (planned, M2): `KirokuIrodoriConfig`, `kiroku_irodori_formatter`, `kiroku_irodori_apply_no_color`. Only built when `KIROKU_WITH_IRODORI=ON`; includes `<irodori/irodori.h>` | experimental, not implemented (the option exists and stops configuration with a clear error until M2) |

The core header contains no Irodori types. The optional header is separate, is never included by
`kiroku.h`, and is consumed through FetchContent like the rest (see
[development.md](development.md#dependencies)).

---

## Implemented API (v0.1.0)

| Symbol | What it does | Status |
|--------|--------------|--------|
| `KirokuLevel` (`KIROKU_LEVEL_TRACE` .. `_FATAL`, `_OFF`), `kiroku_level_name` | Levels 0..5 and the `off` threshold (6); lowercase names | experimental, implemented |
| `kiroku_enabled`, `kiroku_set_level` | Level check (inline) and runtime threshold change | experimental, implemented |
| `KIROKU_TRACE` .. `KIROKU_FATAL`, `KIROKU_FIELDS(...)`, `KIROKU_NOFIELDS`, `KIROKU_COMPILE_LEVEL` | Macros that check the level before evaluating the message and the fields; compile-time floor | experimental, implemented |
| `KirokuTime`, `KirokuClockFn`, `kiroku_clock_utc`, `kiroku_time_rfc3339` | Injectable clock, default UTC clock, RFC 3339 formatting (millisecond precision) | experimental, implemented |
| `KirokuField`, `kiroku_str`, `kiroku_strn`, `kiroku_i64`, `kiroku_u64`, `kiroku_f64`, `kiroku_bool`, `kiroku_hex`, `kiroku_err` | Typed fields, constructors return structs by value, strings and bytes borrowed | experimental, implemented (rendered by the text formatter) |
| `KirokuRecord`, `KirokuFormatter`, `kiroku_format_text` | Formatter interface and the plain text formatter | experimental, implemented |
| `KirokuSink`, `KirokuWriteFn`, `kiroku_sink_file`, `kiroku_sink_callback`, `kiroku_sink_null` | Sinks | experimental, implemented |
| `KirokuConfig`, `KirokuLogger`, `kiroku_logger_init`, `kiroku_log` | Caller-owned logger, caller or stack buffer, optional lock hooks | experimental, implemented |
| `KIROKU_OK`, `KIROKU_ERR_ARG`, `KIROKU_ERR_SINK` | Result codes | experimental, implemented |
| `KIROKU_VERSION_MAJOR` / `_MINOR` / `_PATCH` / `_STRING` | Version macros (checked against CMake by a unit test) | experimental, implemented |
| `KIROKU_STACK_BUF_SIZE`, `KIROKU_MIN_BUF_SIZE`, `KIROKU_MAX_STACK_BUF_SIZE`, `KIROKU_MAX_KEY_LEN`, `KIROKU_MAX_FIELDS`, `KIROKU_TIME_BUF_SIZE` | Limits | experimental, implemented |
| Everything else (`src/`, `kiroku_internal.h`, `kiroku_w_*`, `kiroku_esc_*`, `kiroku_fmt_*`) | Internal | no promises |

---

## Versioning

- Release tags follow the Foundation scheme: M0 -> `v0.1.0`, M1 -> `v0.2.0`,
  M2 -> `v0.3.0`, M3 -> `v0.4.0`.
- `v1.0.0` = success metrics met (see [milestones.md](milestones.md)) and the
  contract declared stable.
- All 0.x releases: a minor bump MAY break the API.
- Version macros in `kiroku.h`: `KIROKU_VERSION_MAJOR`,
  `KIROKU_VERSION_MINOR`, `KIROKU_VERSION_PATCH`, `KIROKU_VERSION_STRING`.
- Exported CMake target: `Kiroku::kiroku`; the plain target `kiroku` is
  also created. The optional target is `kiroku_irodori` (alias `Kiroku::irodori`, planned for M2).
- Consumers pin an **exact tag** (their `KIROKU_TAG`).
- Upgrade flow: tag Kiroku first, then consumers bump their `KIROKU_TAG`.
  Kiroku itself bumps `IRODORI_TAG` only when the optional target needs a newer Irodori.

---

## API stability

| API group | Status | Notes |
|-----------|--------|-------|
| Levels and level check (`KirokuLevel`, `kiroku_enabled`, `KIROKU_<LEVEL>` macros) | experimental, implemented (M0) | Obvious core; the first candidate to be declared stable |
| Logger (`KirokuConfig`, `KirokuLogger`, `kiroku_logger_init`, `kiroku_log`) | experimental, implemented (M0) | Core; struct layouts may change in 0.x |
| Fields (`KirokuField`, constructors) | experimental, implemented (M0, text formatter only) | `kiroku_sensitive` is planned for M2; typed fields in logfmt / JSON arrive with M1 |
| Child loggers (`kiroku_logger_child`) | experimental, planned (M1) | Preset-field limit and lifetime rules not final |
| Clock and time (`KirokuTime`, `KirokuClockFn`) | experimental, implemented (M0) | |
| Sinks (`FILE*`, callback, null) | experimental, implemented (M0) | The fd sink is planned for M1 |
| Ring-buffer sink and read-out API | experimental, planned (M2) | Read-out shape is an open item |
| Formatters: text | experimental, implemented (M0) | Exact line layout may change in 0.x |
| Formatters: logfmt, JSON lines | experimental, planned (M1) | Field order is an open item; the reserved-key rule below is expected to carry over |
| Redaction hook | experimental, planned (M2) | |
| Default logger (`kiroku_default`, `kiroku_set_default`) | experimental, planned | Existence and default build setting undecided |
| Styled console formatter (`kiroku_irodori`, `kiroku/irodori.h`) | experimental, planned (M2) | Optional target, OFF by default |
| Version macros | experimental, implemented (M0) | Names fixed by the Foundation scheme |
| Anything not declared in `kiroku.h` / `irodori.h` | internal | No promises |

Everything is `experimental` until v1.0.0.

---

## Conventions

- Symbol prefix `kiroku_` (types `Kiroku*`, macros `KIROKU_*`).
- **Ownership / lifetime:** loggers, sinks, formatters and the ring buffer are caller-owned structs;
  Kiroku allocates nothing and frees nothing. A logger stores **pointers** to its sink and formatter,
  which must outlive it. Field strings and byte pointers are **borrowed**: they must stay valid until
  `kiroku_log` returns, except the preset fields of a child logger (M1), which must stay valid for the
  lifetime of that logger.
- **Error handling:** functions return `int`: `0` on success, a negative code on failure
  (`KIROKU_ERR_ARG` invalid argument, `KIROKU_ERR_SINK` sink write failure). Invalid input is
  **rejected**, never sanitized into something else (exceptions: escaping of log content, which is the
  point of the library, and field keys, see Decisions). A logging call never aborts and never writes past a
  buffer; a failing sink makes `kiroku_log` return an error, the caller may ignore it.
- **Bounded output:** a record never exceeds the buffer size; it is truncated and marked
  (`truncated=1` in text) instead.
- **No allocation** while logging; no `printf`-style format taken from the caller.
- **Thread safety:** no hidden shared state. Distinct loggers with distinct sinks may be used from
  distinct threads. A logger shared between threads, or several loggers sharing one sink, must be
  configured with the same `lock` / `unlock` callbacks; without them concurrent use is undefined.
  Kiroku starts no threads. The lock is held while the clock is read, the record is formatted and it is
  written. (Multi-threaded tests are an M3 deliverable; M0 verifies the lock/unlock sequence only.)
- **No hidden global state:** the only global is the optional default logger, and only if that option
  exists (see Open items). Kiroku never reads the environment in the core and never opens a file or a
  terminal on its own.
- **No console I/O** unless the caller passes `stdout` / `stderr` as a sink.
- Static library only: source compatibility, no ABI promise.

---

## Compatibility

| Kiroku | Works with |
|--------|------------|
| core (v0.1.0) | no upstream; C17 with gcc 15 (Linux, MinGW) and MSVC; C standard library only |
| `kiroku_irodori` (optional), planned for v0.3.0 | Irodori >= v0.2.0 (M1: truncate / pad / degrade exist); to be built and tested against exactly `IRODORI_TAG` = `v0.2.0` |

Mirrors the [Requires](relations.md#requires) table. See `CHANGELOG.md` at the repo root for
per-release changes.

---

## Decisions

Decided with the M0 implementation (v0.1.0). Each one is implemented and covered by unit tests.

### Call shape, fields and keys

- **Zero-field call (C17, no compiler extension):** the last argument of every `KIROKU_<LEVEL>` macro is
  either `KIROKU_FIELDS(f1, f2, ...)` (at least one field) or the separate token `KIROKU_NOFIELDS`.
  Both expand to two function arguments (pointer, count); the field list is a compound literal whose
  count is a `sizeof` expression, so the fields are not evaluated for counting. An empty `KIROKU_FIELDS()`
  is not valid C17 and is not supported. The macros forward the tail through `__VA_ARGS__` and use no
  `##__VA_ARGS__` or statement expressions. `kiroku_log(..., NULL, 0)` is the same call without macros.
- **Message:** a plain string, never a format string. `NULL` is rejected (`KIROKU_ERR_ARG`).
- **Keys:** bytes in `[A-Za-z0-9_.-]` are kept, every other byte (control bytes, spaces, `=`, quotes,
  non-ASCII) becomes `_`, and a key is cut to `KIROKU_MAX_KEY_LEN` = 32 bytes. A `NULL` or empty key rejects
  the whole call.
- **Reserved keys:** `ts`, `level`, `msg`, `file`, `line` and `truncated` (exact match, case-sensitive,
  checked after sanitizing) are emitted with the prefix `f_` (`f_msg=...`). They are never rejected and never
  dropped, and a caller can never forge the `truncated=1` marker.
- **Duplicate keys:** all are kept, in call order. Nothing is merged, overwritten or rejected. (Duplicates
  between preset fields and call fields stay open until child loggers exist, see Open items.)
- **Field count:** at most `KIROKU_MAX_FIELDS` = 64 per call; more rejects the call. `fields == NULL` with
  a non-zero count is rejected.
- **Values:** `kiroku_str(key, NULL)` is logged as `(null)`; `kiroku_strn` takes an explicit length and may
  contain NUL bytes (they are escaped); `kiroku_hex` needs a non-`NULL` pointer unless the length is 0 and
  prints lowercase hex (`""` for no bytes); `kiroku_bool` prints `true` / `false` (any non-zero is true);
  `kiroku_err` prints the code as a signed decimal.
- **Double:** the shortest decimal text that parses back to the identical value, independent of the C
  locale (no `,` decimal separator). Decimal exponents -5 .. 16 are written positionally (`0.000015`,
  `10000000000000000`), others as `1e+17` / `1.5e-7`. Negative zero is `-0`. NaN is `nan`, infinity `inf` /
  `-inf` (bare tokens, never quoted). How JSON will encode non-finite numbers is decided with M1.

### Text layout and escaping

- **Layout:** `<timestamp> <LEVEL> "<message>" key=value key="quoted value" ...` followed by `\n`. The level is
  uppercase and fixed width (`TRACE`, `DEBUG`, `INFO `, `WARN `, `ERROR`, `FATAL`). The message is always
  quoted, so message text can never look like a field.
- **Value quoting:** a string value is written bare only when it is non-empty and uses only
  `[A-Za-z0-9_.:/@%+,-]`; every other string is quoted. Numbers, booleans and hex are always bare.
- **Escapes (inside quotes):** `\n`, `\r`, `\t`, `\\`, `\"`, and `\xNN` (lowercase) for every other control
  byte (0x00-0x1F, ESC, DEL 0x7F), for every byte that is not valid UTF-8 (one escape per bad byte: stray or
  missing continuation bytes, overlong forms, surrogates, above U+10FFFF, truncated sequences), and for
  the code points that can hide or fake text in a terminal or viewer: C1 controls U+0080-U+009F,
  U+200B-U+200F, U+2028-U+202E, U+2066-U+2069 and U+FEFF (escaped byte by byte). All other valid UTF-8 passes through
  unchanged. A record therefore contains no control byte except its final newline, no ESC and only valid UTF-8.
- **Timestamp precision:** milliseconds, truncated (not rounded), RFC 3339 with `Z` for a zero offset or
  `+hh:mm` / `-hh:mm`. Years 0000-9999. The default clock (`kiroku_clock_utc`, C11 `timespec_get`) returns
  UTC with offset 0; a local offset comes from an injected clock. An invalid time from a clock (nanoseconds
  >= 1e9, an offset that is not a multiple of 60 s or exceeds +-23:59, a date outside the supported years) never
  fails the call: the record is written with the timestamp `0000-00-00T00:00:00.000Z`.
- **Level names:** lowercase from `kiroku_level_name` (and later in logfmt / JSON); fixed-width uppercase in text.

### Buffers and truncation

- **Buffers:** the default is a stack buffer of `KIROKU_STACK_BUF_SIZE` = 1024 bytes inside `kiroku_log` (CMake
  cache variable of the same name; the accepted range is 64 .. `KIROKU_MAX_STACK_BUF_SIZE` = 16384, anything else is
  a compile error). A caller buffer needs at least `KIROKU_MIN_BUF_SIZE` = 64 bytes; a size without a
  buffer, or a buffer without a size, is rejected by `kiroku_logger_init`. A record, newline included,
  is at most `buf_size - 1` bytes, followed by a NUL that is not counted in `len`. No heap use.
- **Truncation (text):** the record is cut at a whole unit: a complete UTF-8 character, a complete escape
  sequence, a hex byte, or a whole field (numbers, booleans and keys are never cut). If the cut is inside quotes
  the closing quote is added, then ` truncated=1`, then the newline. A record is only marked when something did
  not fit; one that fits exactly is not. 64 bytes are always enough for the timestamp, level and the marker.

### Logger, sinks, errors

- **Sink semantics:** one `write` call per record, containing the whole line including the newline, with a
  NUL at `data[len]`. `0` means success, anything else becomes `KIROKU_ERR_SINK`. A failing sink does not
  disable the logger and is not retried. `kiroku_sink_file(NULL)` and a `NULL` callback are rejected by
  `kiroku_logger_init`. Sinks and formatters are caller-owned and must outlive the loggers using them.
- **Flush policy:** the `FILE*` sink calls `fflush` after every record, so a crash never loses a record that was
  reported as written. A callback decides its own buffering. Callers who need throughput can pass their own
  callback.
- **Fatal behavior:** `KIROKU_LEVEL_FATAL` is a level like the others. Kiroku never exits, aborts or flushes the
  process on its own.
- **Error reporting:** `kiroku_log` returns `0` when a record was written or the level is disabled
  (a disabled call does not look at its other arguments), `KIROKU_ERR_ARG` for `NULL` logger or message, a level
  outside TRACE..FATAL, an invalid field, too many fields, an uninitialized or zeroed logger, or a custom
  formatter that fails or returns a bad length, and `KIROKU_ERR_SINK` for a failing sink. Nothing reaches the sink
  on `KIROKU_ERR_ARG`. Kiroku never prints diagnostics itself. `kiroku_logger_init` zeroes the logger on
  failure, and a zeroed logger rejects every call.
- **Locking:** optional `lock` / `unlock` callbacks, set together or not at all; held around reading the clock,
  formatting and writing, not taken for disabled levels, released on every error path, never nested by Kiroku.
- **Defaults:** `format == NULL` means `kiroku_format_text`; `clock == NULL` means `kiroku_clock_utc`; a
  zero-initialized `KirokuConfig` has threshold TRACE.
- **Fuzz harness shape:** a function `kiroku_fuzz_one(data, size)` in `tests/fuzz_text.c`, exported as
  `LLVMFuzzerTestOneInput` when built with `-DKIROKU_FUZZ_LIBFUZZER`, plus a standalone driver
  (`fuzz_text [N | corpus files]`). It is an opt-in target (`-DKIROKU_BUILD_FUZZ=ON`) with the CTest label `fuzz`,
  not part of the default run.

### Carried over from the pre-M0 proposals (unchanged)

- **One write per record**, **messages are plain strings**, **caller-supplied locking**, **no thread library**,
  **injectable time** (formatters never call the system clock or time zone code).

### Proposed for M1 (not implemented yet)

- logfmt keeps the text rules; JSON uses `\u00NN` for control bytes and `\ufffd` for invalid UTF-8, drops trailing
  fields and adds `"truncated":true` so every line stays valid JSON.

---

## Open items

- Whether the optional default logger exists at all, and whether it is compiled in by default.
- Child loggers (M1): maximum preset fields per child (default 8 proposed), preset keys vs call keys when
  they are equal (keep both is the M0 rule for call fields), and how long preset field memory must live.
- JSON / logfmt (M1): confirmation that the reserved-key prefix and key sanitizing carry over unchanged,
  the JSON representation of `nan` and infinities, and the field order.
- Caller capture (M1): how `file` / `line` are rendered and whether the path is shortened.
- Ring-buffer API: copy-out vs borrowed pointers, how a UI thread reads it while another thread
  writes, and what happens to records larger than the ring.
- Redaction hook shape (and `kiroku_sensitive`): a marker flag only, a callback `(key) -> replacement`, or
  both; the default replacement text.
- Whether Kiroku offers a helper that opens a log file with restrictive permissions (core stays
  portable) or leaves it to the caller.
- Whether a local-offset clock helper is offered (the default clock is UTC only).
- Whether `NO_COLOR` handling belongs in `kiroku_irodori` (proposed) or is left to the caller entirely.
- Whether the styled formatter pads keys with Irodori's width functions (wide characters) or stays ASCII.
- Windows: fd sink semantics (`_write` / handles).
- Fuzzing scope for M3: the M0 harness covers the text formatter and the escape layer; the other formatters
  join it with M1.
