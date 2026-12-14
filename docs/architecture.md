# Kiroku - Architecture

Everything below is a **design sketch**. The M0 parts are implemented in v0.1.0 (the layout below and the
note after the API sketch say which); names, signatures and defaults may still change before v1.0.0 (see
[contract.md](contract.md)).

## Suggested layout

Status tags: `[exists: M0]` is implemented in v0.1.0, `[planned: Mn]` arrives with that milestone.

```text
kiroku/
  include/kiroku/kiroku.h               [exists: M0] main public header: levels, fields, logger, sinks, formatters, macros, version macros
  include/kiroku/irodori.h              [planned: M2] optional styled console formatter (only with KIROKU_WITH_IRODORI=ON)
  src/
    kiroku_internal.h                   [exists: M0] internal: bounded record writer, escape and number helpers
    kiroku_logger.c                     [exists: M0] logger objects, level check, record assembly, dispatch
    kiroku_time.c                       [exists: M0] default UTC clock, RFC 3339 formatting (UTC / offset)
    kiroku_format_text.c                [exists: M0] plain text formatter
    kiroku_sink.c                       [exists: M0] FILE*, callback, null sinks (the fd sink is added in M1)
    kiroku_field.c                      [exists: M0] typed field constructors (child loggers: planned M1)
    kiroku_escape.c                     [exists: M0] bounded writer, escaping of control characters, ANSI escapes, invalid UTF-8 (used by the text formatter; logfmt / JSON reuse it in M1)
    kiroku_number.c                     [exists: M0] integer and double formatting (locale independent)
    kiroku_format_logfmt.c              [planned: M1] logfmt formatter
    kiroku_format_json.c                [planned: M1] JSON lines formatter
    kiroku_ring.c                       [planned: M2] in-memory ring buffer sink
    kiroku_redact.c                     [planned: M2] redaction hook
    kiroku_irodori.c                    [planned: M2] optional: target kiroku_irodori, KIROKU_WITH_IRODORI=ON
  tests/
    test_util.h                         [exists: M0] tiny assert helper, fixed clock, capture sink (no framework)
    record_check.h                      [exists: M0] invariants every record must satisfy (shared with the fuzz harness)
    level_filter.c                      [exists: M0] unit: thresholds, disabled levels, macros do not evaluate arguments
    level_floor.c                       [exists: M0] unit: compile-time floor (built with KIROKU_COMPILE_LEVEL=3)
    format_text.c                       [exists: M0] unit: plain text layout, keys, reserved and duplicate keys
    clock_time.c                        [exists: M0] unit: injected clock, RFC 3339, UTC / offset
    sink_file_callback.c                [exists: M0] unit: FILE*, callback and null sinks
    fields_typed.c                      [exists: M0] unit: every field type (text formatter)
    escaping.c                          [exists: M0] unit: newlines, control chars, ANSI, UTF-8 (text formatter)
    truncation.c                        [exists: M0] unit: bounded records, marker, guard bytes
    hostile_input.c                     [exists: M0] unit: huge values, many fields, random bytes, limits
    logger_init.c                       [exists: M0] unit: init rules, caller buffer, lock hooks, custom formatter
    version_api.c                       [exists: M0] unit: version macros, limits, constants
    file_sink_real.c                    [exists: M0] integration: named file, flush, append, failure
    default_clock.c                     [exists: M0] integration: the real wall clock
    fuzz_text.c                         [exists: M0] opt-in fuzz harness for the text formatter and escape layer (-DKIROKU_BUILD_FUZZ=ON, label fuzz)
    child_logger.c                      [planned: M1] unit: preset fields, nesting, limits
    format_logfmt.c / format_json.c     [planned: M1] unit: layout and validity
    ring_sink.c                         [planned: M2] unit: wrap-around, oldest dropped, read-out
    redaction.c                         [planned: M2] unit: sensitive keys never reach any sink
    irodori_format.c                    [planned: M2] unit: colored output per color level, NO_COLOR (KIROKU_WITH_IRODORI=ON)
    threads.c                           [planned: M3] integration: concurrent loggers with a lock
    fuzz_*.c (other formatters)         [planned: M3] fuzz harnesses for logfmt / JSON (opt-in, not part of default CTest)
    soak.c                              [planned: M3] unit: millions of records, bounded memory
    fakes/                              [none: the core has no upstream behavior to fake, see development.md]
  examples/
    stderr_demo.c                       [exists: M0] logs to stderr, no dependencies
    tui_ring_demo.c                     [planned: M2] logs to a ring buffer and prints it, no TUI needed
  cmake/Dependencies.cmake              [planned: M2] only fetches Irodori (IRODORI_TAG) when KIROKU_WITH_IRODORI=ON
  .github/workflows/ci.yml              [exists: M0] Linux gcc 15 (-Werror) and Windows MSVC
  docs/                                 [exists]
  CMakeLists.txt                        [exists: M0]
  CHANGELOG.md                          [exists]
  CONTRIBUTING.md                       [exists]
  Containerfile                         [exists]
  .gitignore                            [exists]
  README.md                             [exists]
```
The core (`kiroku_*.c` except `kiroku_irodori.c`) includes only the C standard library and has no Irodori
types; only `kiroku_irodori.c` uses Irodori. See [relations.md#requires](relations.md#requires).

---

## Data flow

```text
 caller                        Kiroku (core)                                   outside
 ------                        -------------                                   -------
 KIROKU_INFO(lg, "msg", ...) -> level check (inline, before evaluating fields)
                                  | enabled?
                                  v
                               record = { level, time (clock), msg, file:line,
                                          preset fields + call fields }
                                  |
                                  v   redaction hook (sensitive keys)
                               formatter -> bytes in a bounded buffer
                                  |          (escape every key / value, cap the size)
                                  v
                               sink.write(bytes of ONE record, incl. the newline)
                                  |
              +-------------+-----+-------+-------------+
              v             v             v             v
           FILE*            fd         callback    ring buffer / null
                                                   (UI widget reads it)
```

One record is formatted completely, then handed to the sink in **one** write call. A sink never sees
half a line, which is what keeps lines from interleaving when several loggers share a sink.

---

## API sketch

```c
/* levels */
typedef enum {
    KIROKU_LEVEL_TRACE, KIROKU_LEVEL_DEBUG, KIROKU_LEVEL_INFO,
    KIROKU_LEVEL_WARN,  KIROKU_LEVEL_ERROR, KIROKU_LEVEL_FATAL,
    KIROKU_LEVEL_OFF                       /* threshold that disables everything */
} KirokuLevel;

/* typed fields: constructors return small structs by value; strings and bytes are BORROWED */
typedef struct KirokuField KirokuField;
KirokuField kiroku_str (const char *key, const char *value);
KirokuField kiroku_i64 (const char *key, int64_t value);
KirokuField kiroku_u64 (const char *key, uint64_t value);
KirokuField kiroku_f64 (const char *key, double value);
KirokuField kiroku_bool(const char *key, int value);
KirokuField kiroku_hex (const char *key, const void *bytes, size_t len);
KirokuField kiroku_err (const char *key, int code);            /* error code: errno or app code */
KirokuField kiroku_sensitive(KirokuField f);                   /* marks a field for the redaction hook */

/* time: the caller may inject the clock */
typedef struct { int64_t unix_sec; uint32_t nsec; int32_t utc_offset_sec; } KirokuTime;
typedef KirokuTime (*KirokuClockFn)(void *ctx);

/* sinks and formatters are small caller-owned structs */
typedef int (*KirokuWriteFn)(void *ctx, const char *data, size_t len);  /* one whole record */
KirokuSink kiroku_sink_file(FILE *fp);
KirokuSink kiroku_sink_fd(int fd);
KirokuSink kiroku_sink_callback(KirokuWriteFn fn, void *ctx);
KirokuSink kiroku_sink_ring(KirokuRing *ring);
KirokuSink kiroku_sink_null(void);

extern const KirokuFormatter kiroku_format_text;      /* M0 */
extern const KirokuFormatter kiroku_format_logfmt;    /* M1 */
extern const KirokuFormatter kiroku_format_json;      /* M1 */

/* logger: caller-owned struct, no allocation */
typedef struct {
    KirokuLevel         level;       /* threshold */
    const KirokuSink   *sink;
    const KirokuFormatter *format;
    KirokuClockFn       clock;       /* NULL = default clock */
    void               *clock_ctx;
    char               *buf;         /* NULL = bounded stack buffer of KIROKU_STACK_BUF_SIZE */
    size_t              buf_size;
    void              (*lock)(void *ctx);    /* optional per-logger lock, NULL = none */
    void              (*unlock)(void *ctx);
    void               *lock_ctx;
    int                 capture_caller;      /* file / line in the record */
} KirokuConfig;

int  kiroku_logger_init(KirokuLogger *lg, const KirokuConfig *cfg);
int  kiroku_logger_child(KirokuLogger *child, const KirokuLogger *parent,
                         const KirokuField *preset, size_t n);
void kiroku_set_level(KirokuLogger *lg, KirokuLevel level);

static inline int kiroku_enabled(const KirokuLogger *lg, KirokuLevel level);

/* message is a plain string, NEVER a format string */
int  kiroku_log(KirokuLogger *lg, KirokuLevel level, const char *file, int line,
                const char *msg, const KirokuField *fields, size_t nfields);

/* macros: the level check runs BEFORE the fields are evaluated */
KIROKU_INFO(lg, "connected", KIROKU_FIELDS(kiroku_str("peer", name), kiroku_i64("ms", 12)));
KIROKU_ERROR(lg, "open failed", KIROKU_FIELDS(kiroku_err("errno", errno)));
KIROKU_DEBUG(lg, "tick", KIROKU_NOFIELDS);

/* optional default logger (compile-time option, off the hot path of everything else) */
KirokuLogger *kiroku_default(void);
void          kiroku_set_default(KirokuLogger *lg);
```

**Implemented in v0.1.0 (M0), and how it differs from the sketch:** `KirokuLevel`, the clock, `kiroku_str` /
`_i64` / `_u64` / `_f64` / `_bool` / `_hex` / `_err`, `kiroku_sink_file` / `_callback` / `_null`,
`kiroku_format_text`, `KirokuConfig` (without `capture_caller`), `KirokuLogger`, `kiroku_logger_init`,
`kiroku_set_level`, `kiroku_enabled`, `kiroku_log` and the level macros. Additions: `kiroku_strn` (counted string),
`kiroku_clock_utc`, `kiroku_time_rfc3339`, `kiroku_level_name`, `KirokuRecord`, `KIROKU_NOFIELDS`, result codes
and limit macros; `kiroku_log` rejects `msg == NULL`. Not yet present: `kiroku_sensitive`, `kiroku_logger_child`,
`kiroku_sink_fd`, `kiroku_sink_ring`, `kiroku_format_logfmt` / `_json`, `kiroku_default` /
`kiroku_set_default`. The exact list is in [contract.md](contract.md#implemented-api-v010).

Optional styled console formatter (`include/kiroku/irodori.h`, target `kiroku_irodori`, planned for M2):

```c
#include <kiroku/irodori.h>           /* needs <irodori/irodori.h>; target kiroku_irodori */

typedef struct {
    irodori_color_level color;        /* chosen by the caller (app / Chakai maps its capability level) */
    int                 key_width;    /* alignment column for keys, 0 = none */
    /* style overrides per level and for the timestamp: planned */
} KirokuIrodoriConfig;

KirokuFormatter kiroku_irodori_formatter(const KirokuIrodoriConfig *cfg);
irodori_color_level kiroku_irodori_apply_no_color(irodori_color_level detected);
```

`kiroku_irodori_apply_no_color` returns `IRODORI_COLOR_NONE` when the `NO_COLOR` environment variable
is set and non-empty, else the level it was given. It is the **only** place Kiroku reads the
environment, and it lives in the optional target, not in the core.

---

## Decisions (the M0 ones are final for v0.1.0 and recorded in [contract.md](contract.md#decisions))

**Buffers: no hidden heap on the hot path.** The formatter writes one record into a buffer of fixed
size. By default that is a **stack buffer of `KIROKU_STACK_BUF_SIZE` bytes (default 1024)** inside
`kiroku_log`; a logger may instead be given a caller buffer (`buf`, `buf_size`), used while the
logger's lock is held. Kiroku never calls `malloc` / `free` while logging. A record that does not fit is
**truncated, never overflowed**: the JSON formatter drops trailing fields and adds `"truncated":true`
so the line stays valid JSON; text and logfmt cut at a whole-character boundary and end with
`truncated=1`. The newline is always present. A hard compile-time ceiling keeps the stack buffer sane.

**Thread safety is explicit and opt-in.** A logger with no lock is **not** safe to share between threads
(the shared buffer and sink may be touched by two threads at once). A logger configured with
`lock` / `unlock` callbacks serializes format + write on that logger; the callbacks come from the
caller, so the core needs no thread library and stays portable. Several loggers (parent and children)
that share one sink need the **same** lock or a sink that is itself safe. Details and guarantees:
[contract.md](contract.md#conventions).

**No hidden global state.** Everything lives in caller-owned structs. The one exception is the optional
default logger (`kiroku_default` / `kiroku_set_default`), behind a compile-time option, off by default
until decided (see [contract.md](contract.md#open-items)).

**Fields, not format strings.** The message is a plain string; variable data goes into typed fields.
There is no printf-style entry point that takes a caller-controlled format, so format-string bugs are
impossible by construction (see [security.md](security.md)).

**Borrowed field memory.** Constructors store pointers, not copies. Field values only need to stay alive
until `kiroku_log` returns. Preset fields of a child logger are borrowed for the **lifetime of that
logger** (documented; a fixed maximum, default 8, avoids allocation).

**Escaping belongs to the formatters.** Every key and value passes through the escape layer before it
reaches a buffer; a sink never has to sanitize. See [security.md](security.md).

---

## Use case: logging from a full-screen TUI

A full-screen terminal UI owns the screen. Writing a log line to stdout or stderr puts text in the middle
of the drawing and corrupts the display, so such an app must not log to the terminal. The pattern:

```text
 app (full-screen TUI)
   |   KIROKU_INFO(lg, "synced", ...)
   v
 Kiroku logger ----> ring-buffer sink (last N records, in memory) ----> log panel widget
        |                                                               (the app draws it)
        +-----------> FILE* / fd sink (a log file) ----> tail it in another terminal
```

- **Log file:** open a file (restrictive permissions, see [security.md](security.md)), wrap it with
  `kiroku_sink_file`, read it with `tail -f` from a second terminal.
- **Ring buffer:** `kiroku_sink_ring` keeps the last records in caller-provided memory; a widget in the
  app reads them and draws them like any other text (the app styles them; the optional `kiroku_irodori`
  formatter can pre-style the lines).
- **Both at once:** a logger has one sink; fan-out to several sinks is a small callback sink that
  forwards to both (a built-in tee sink is on the [roadmap](roadmap.md)).
- **Runtime debug sinks (informational):** a runtime that offers a debug log hook can use a Kiroku
  logger as that hook's sink. Kiroku does not depend on any runtime and makes no promise about one.

---

## Best approaches

1. **Check the level first** - the macro tests the threshold before building any field, so a disabled
   `trace` line costs one comparison.
2. **Fields over format strings** - typed, escaped, and impossible to turn into a format-string bug.
3. **One record, one write** - format fully, then write once; lines never interleave.
4. **Bounded everywhere** - bounded record, bounded preset fields, bounded ring; truncate and say so.
5. **Injectable time** - a clock callback makes every test deterministic.
6. **No global state in the core** - the default logger is a convenience, never a requirement.
7. **Escape on output** - sinks and callers do not have to remember to sanitize.
8. **Never touch the terminal** - Kiroku writes bytes to a sink the caller chose.
9. **Optional styling** - the core output is plain; color is a separate target.

---

## Tradeoffs

| Topic | Tradeoff |
|-------|----------|
| Fields API vs printf-style message | Safety and structure vs convenience of `log("x=%d", x)`; chosen: fields only |
| Stack buffer vs heap | Hot-path speed and no allocation vs a hard per-record size limit; chosen: bounded stack buffer, optional caller buffer |
| Truncate vs drop vs grow | Always something logged vs completeness; chosen: truncate and mark |
| Caller-supplied lock vs built-in mutex | Portable core without a thread library vs the caller must wire a lock; chosen: callbacks, a built-in lock may come later |
| Borrowed vs copied field strings | No allocation vs lifetime rules for preset fields; chosen: borrowed, documented |
| One sink per logger vs fan-out list | Simple and cheap vs convenience; chosen: one sink, tee as a sink |
| Compile-time level floor | Zero cost for stripped levels vs cannot enable them at run time |
| Glue in Kiroku vs in the app | Convenience vs a core free of Irodori; chosen: optional target, OFF by default, the core never sees Irodori |
| Reading `NO_COLOR` | One env read vs apps that forget it; chosen: only in the optional target, applied to the level the caller passes |
