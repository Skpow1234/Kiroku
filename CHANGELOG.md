# Changelog

All notable changes to this project are documented here. Versions follow the
policy in [docs/contract.md](docs/contract.md).

## [Unreleased]

## [0.1.0] - 2026-12-14

First code release: milestone M0 (levels, text formatter, sinks, clock).

### Added

- CMake project `Kiroku` 0.1.0 with the static library target `kiroku` (alias `Kiroku::kiroku`, exported on
  install), the options `KIROKU_WARNINGS_AS_ERRORS`, `KIROKU_BUILD_TESTS`, `KIROKU_BUILD_EXAMPLES`,
  `KIROKU_BUILD_FUZZ` (opt-in) and `KIROKU_WITH_IRODORI` (default OFF; reserved, stops with an error until the
  optional target exists in M2), and the cache variable `KIROKU_STACK_BUF_SIZE`. The core needs only the C
  standard library and fetches nothing.
- Public header `include/kiroku/kiroku.h`: version macros, levels (`trace` .. `fatal`, `off`), per-logger
  threshold, `kiroku_enabled`, the `KIROKU_<LEVEL>` macros (the level is checked before the message and
  the fields are evaluated; compile-time floor `KIROKU_COMPILE_LEVEL`), `KIROKU_FIELDS` / `KIROKU_NOFIELDS`.
- Loggers: `kiroku_logger_init` with a caller buffer or a bounded stack buffer (default 1024 bytes), optional
  `lock` / `unlock` hooks, `kiroku_log`, `kiroku_set_level`, result codes `KIROKU_OK`, `KIROKU_ERR_ARG`,
  `KIROKU_ERR_SINK`.
- Plain text formatter `kiroku_format_text`: one line per record, bounded size, truncated and marked
  (`truncated=1`) at a whole-unit boundary, never overflowing the buffer.
- Typed fields (`kiroku_str`, `_strn`, `_i64`, `_u64`, `_f64`, `_bool`, `_hex`, `_err`) rendered by the text
  formatter.
- Log-injection protection: the message, keys and values are escaped (newlines, control bytes, ESC and ANSI
  sequences, NUL, invalid UTF-8, C1 / bidi / line-separator code points), keys are restricted, reserved keys are
  prefixed with `f_`, so a value can never forge a record or inject a terminal escape sequence.
- Sinks: `kiroku_sink_file` (`FILE*`, flushed after every record), `kiroku_sink_callback`, `kiroku_sink_null`.
- Injectable clock (`KirokuClockFn`), default UTC clock `kiroku_clock_utc`, RFC 3339 timestamps with
  millisecond precision in UTC and with an offset (`kiroku_time_rfc3339`).
- Tests: 11 unit executables (153 cases, CTest label `unit`), 2 integration executables and the example run
  (label `integration`), an opt-in fuzz harness for the text formatter and escape layer (label `fuzz`).
- Example `examples/stderr_demo.c` (logs to stderr, no dependencies).
- GitHub Actions CI: Linux gcc 15 with `-Werror`, Windows MSVC build with `ctest -L unit`.
- Contract decisions recorded in [docs/contract.md](docs/contract.md#decisions): zero-field macro shape,
  reserved and duplicate keys, number formatting, flush policy, timestamp precision, fatal behavior, sink
  semantics, error reporting, buffer sizes.

### Not in this release

Child loggers, the logfmt and JSON formatters, the fd sink, caller capture (M1); the styled console formatter,
ring buffer and redaction (M2); thread-safety tests, soak tests and fuzzing of the other formatters (M3).
