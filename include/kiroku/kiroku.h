/*
 * Kiroku - structured, leveled logging for C17.
 *
 * Public header (experimental until v1.0.0, see docs/contract.md).
 *
 * Design in one paragraph: a logger is a caller-owned struct; a record is formatted completely into
 * a bounded buffer (stack buffer by default, never the heap) and handed to a sink in ONE write call.
 * The message is a plain string, never a format string; variable data goes in typed fields. Every
 * message, key and value is escaped by the formatter, so a value can never forge a second record,
 * inject a control character or a terminal escape sequence.
 */
#ifndef KIROKU_KIROKU_H
#define KIROKU_KIROKU_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------------------------------------
 * Version
 * ---------------------------------------------------------------------------------------------- */

#define KIROKU_VERSION_MAJOR 0
#define KIROKU_VERSION_MINOR 1
#define KIROKU_VERSION_PATCH 0
#define KIROKU_VERSION_STRING "0.1.0"

/* ------------------------------------------------------------------------------------------------
 * Limits (see docs/contract.md, Decisions)
 * ---------------------------------------------------------------------------------------------- */

/* Size of the stack buffer used when a logger has no buffer of its own. This is a build-time option
 * of the library (CMake cache variable KIROKU_STACK_BUF_SIZE); it is propagated to consumers. */
#ifndef KIROKU_STACK_BUF_SIZE
#define KIROKU_STACK_BUF_SIZE 1024
#endif
#define KIROKU_MIN_BUF_SIZE 64          /* smallest buffer a logger accepts */
#define KIROKU_MAX_STACK_BUF_SIZE 16384 /* hard ceiling for the stack buffer */
#if KIROKU_STACK_BUF_SIZE < KIROKU_MIN_BUF_SIZE || KIROKU_STACK_BUF_SIZE > KIROKU_MAX_STACK_BUF_SIZE
#error "KIROKU_STACK_BUF_SIZE must be between KIROKU_MIN_BUF_SIZE (64) and 16384"
#endif

#define KIROKU_MAX_KEY_LEN 32  /* longer field keys are cut to this many bytes */
#define KIROKU_MAX_FIELDS 64   /* more fields in one call are rejected */
#define KIROKU_TIME_BUF_SIZE 32 /* buffer size kiroku_time_rfc3339 needs */

/* Compile-time level floor: KIROKU_<LEVEL> macros below this level become dead code the compiler
 * removes (constant condition; the arguments are never evaluated). Define it as one of the
 * KIROKU_LEVEL_* values (as an integer), default TRACE = 0. */
#ifndef KIROKU_COMPILE_LEVEL
#define KIROKU_COMPILE_LEVEL 0
#endif

/* ------------------------------------------------------------------------------------------------
 * Result codes: 0 on success, a negative value on failure.
 * ---------------------------------------------------------------------------------------------- */

#define KIROKU_OK 0
#define KIROKU_ERR_ARG (-1)  /* invalid argument: nothing was written */
#define KIROKU_ERR_SINK (-2) /* the sink reported a write failure */

/* ------------------------------------------------------------------------------------------------
 * Levels
 * ---------------------------------------------------------------------------------------------- */

typedef enum KirokuLevel {
    KIROKU_LEVEL_TRACE = 0,
    KIROKU_LEVEL_DEBUG = 1,
    KIROKU_LEVEL_INFO = 2,
    KIROKU_LEVEL_WARN = 3,
    KIROKU_LEVEL_ERROR = 4,
    KIROKU_LEVEL_FATAL = 5,
    KIROKU_LEVEL_OFF = 6 /* threshold that disables everything; not a level of a record */
} KirokuLevel;

/* Lowercase name ("trace" .. "fatal", "off"); "unknown" for a value outside the enum. Never NULL. */
const char *kiroku_level_name(KirokuLevel level);

/* ------------------------------------------------------------------------------------------------
 * Time
 * ---------------------------------------------------------------------------------------------- */

typedef struct KirokuTime {
    int64_t unix_sec;       /* seconds since 1970-01-01T00:00:00Z */
    uint32_t nsec;          /* 0 .. 999999999 */
    int32_t utc_offset_sec; /* offset to print; a multiple of 60 within +-86340, 0 prints "Z" */
} KirokuTime;

typedef KirokuTime (*KirokuClockFn)(void *ctx);

/* Default clock: wall-clock UTC (C11 timespec_get), offset 0. On failure it returns the epoch. */
KirokuTime kiroku_clock_utc(void *ctx);

/* Writes an RFC 3339 timestamp with millisecond precision ("2026-12-14T06:34:00.123Z" or
 * "...+05:30") plus a NUL into out. Returns its length (without the NUL), or KIROKU_ERR_ARG when
 * t / out is NULL, out_size < KIROKU_TIME_BUF_SIZE, nsec >= 1e9, the offset is not a multiple of 60
 * seconds or exceeds +-86340, or the local time is outside 0000-01-01 .. 9999-12-31. */
int kiroku_time_rfc3339(const KirokuTime *t, char *out, size_t out_size);

/* ------------------------------------------------------------------------------------------------
 * Fields: constructors return a small struct by value. Strings and bytes are BORROWED: they must
 * stay valid until kiroku_log returns.
 * ---------------------------------------------------------------------------------------------- */

typedef enum KirokuFieldType {
    KIROKU_FIELD_STR = 1,
    KIROKU_FIELD_I64 = 2,
    KIROKU_FIELD_U64 = 3,
    KIROKU_FIELD_F64 = 4,
    KIROKU_FIELD_BOOL = 5,
    KIROKU_FIELD_HEX = 6,
    KIROKU_FIELD_ERR = 7
} KirokuFieldType;

typedef struct KirokuField {
    const char *key; /* NUL-terminated, non-empty; unsafe bytes are replaced, see docs/contract.md */
    KirokuFieldType type;
    union {
        struct {
            const char *p;
            size_t n;
            int terminated; /* non-zero: NUL-terminated, n unused */
        } str;
        int64_t i;
        uint64_t u;
        double f;
        int b;
        struct {
            const void *p;
            size_t n;
        } hex;
    } v;
} KirokuField;

KirokuField kiroku_str(const char *key, const char *value);  /* NULL value is logged as (null) */
KirokuField kiroku_strn(const char *key, const char *value, size_t len); /* len bytes, may hold NULs */
KirokuField kiroku_i64(const char *key, int64_t value);
KirokuField kiroku_u64(const char *key, uint64_t value);
KirokuField kiroku_f64(const char *key, double value);
KirokuField kiroku_bool(const char *key, int value);
KirokuField kiroku_hex(const char *key, const void *bytes, size_t len); /* NULL bytes only with len 0 */
KirokuField kiroku_err(const char *key, int code);                      /* errno or application code */

/* ------------------------------------------------------------------------------------------------
 * Records, formatters, sinks
 * ---------------------------------------------------------------------------------------------- */

typedef struct KirokuRecord {
    KirokuLevel level;
    KirokuTime time;
    const char *file; /* reserved for caller capture (M1); not rendered by the text formatter */
    int line;
    const char *msg;
    const KirokuField *fields;
    size_t nfields;
} KirokuRecord;

/* A formatter writes exactly one record, ending in '\n' and followed by a NUL (not counted), into
 * buf (buf_size >= KIROKU_MIN_BUF_SIZE), never writes more than buf_size bytes, and stores the
 * length in *out_len. Returns 0 or KIROKU_ERR_ARG (invalid field). It must not allocate. */
typedef struct KirokuFormatter {
    const char *name;
    int (*format)(const KirokuRecord *rec, char *buf, size_t buf_size, size_t *out_len);
} KirokuFormatter;

extern const KirokuFormatter kiroku_format_text;

/* One whole record per call, including the trailing newline; data[len] is a NUL. Return 0 on
 * success, non-zero on failure. */
typedef int (*KirokuWriteFn)(void *ctx, const char *data, size_t len);

typedef struct KirokuSink {
    KirokuWriteFn write;
    void *ctx;
} KirokuSink;

/* A sink with a NULL FILE* / callback is returned as is and rejected by kiroku_logger_init. */
KirokuSink kiroku_sink_file(FILE *fp); /* fwrite + fflush after every record */
KirokuSink kiroku_sink_callback(KirokuWriteFn fn, void *ctx);
KirokuSink kiroku_sink_null(void); /* accepts and discards everything */

/* ------------------------------------------------------------------------------------------------
 * Logger
 * ---------------------------------------------------------------------------------------------- */

typedef struct KirokuConfig {
    KirokuLevel level;               /* threshold: records below it are dropped */
    const KirokuSink *sink;          /* required; must outlive the logger */
    const KirokuFormatter *format;   /* NULL = kiroku_format_text; must outlive the logger */
    KirokuClockFn clock;             /* NULL = kiroku_clock_utc */
    void *clock_ctx;
    char *buf;                       /* NULL = bounded stack buffer of KIROKU_STACK_BUF_SIZE */
    size_t buf_size;                 /* >= KIROKU_MIN_BUF_SIZE with buf, must be 0 without */
    void (*lock)(void *ctx);         /* optional; set both or neither */
    void (*unlock)(void *ctx);
    void *lock_ctx;
} KirokuConfig;

typedef struct KirokuLogger {
    KirokuLevel level;
    const KirokuSink *sink;
    const KirokuFormatter *format;
    KirokuClockFn clock;
    void *clock_ctx;
    char *buf;
    size_t buf_size;
    void (*lock)(void *ctx);
    void (*unlock)(void *ctx);
    void *lock_ctx;
} KirokuLogger;

/* Copies cfg into lg. Returns 0 or KIROKU_ERR_ARG (lg / cfg / sink NULL, sink->write NULL, level
 * outside TRACE..OFF, buf and buf_size inconsistent or too small, only one of lock / unlock set);
 * on failure lg is zeroed, and a zeroed logger rejects every kiroku_log call. */
int kiroku_logger_init(KirokuLogger *lg, const KirokuConfig *cfg);

/* Changes the threshold. NULL lg or a value outside TRACE..OFF is ignored. */
void kiroku_set_level(KirokuLogger *lg, KirokuLevel level);

/* 1 when a record of this level would be emitted, else 0. NULL lg, or a level outside
 * TRACE..FATAL, gives 0. */
static inline int kiroku_enabled(const KirokuLogger *lg, KirokuLevel level)
{
    return lg != NULL && (int)level >= (int)lg->level && (int)level >= (int)KIROKU_LEVEL_TRACE &&
           (int)level < (int)KIROKU_LEVEL_OFF;
}

/* Formats and writes one record. msg is a plain string, NEVER a format string.
 * Returns 0 on success or when the level is disabled, KIROKU_ERR_ARG for invalid input (lg or msg
 * NULL, level outside TRACE..FATAL, fields NULL with nfields > 0, nfields > KIROKU_MAX_FIELDS, an
 * invalid field), KIROKU_ERR_SINK when the sink failed. A record that does not fit the buffer is
 * truncated and marked, never overflowed. kiroku_log never terminates the process, not even for
 * FATAL. file / line are reserved for caller capture and not rendered yet. */
int kiroku_log(KirokuLogger *lg, KirokuLevel level, const char *file, int line, const char *msg,
               const KirokuField *fields, size_t nfields);

/* ------------------------------------------------------------------------------------------------
 * Macros: the level check runs BEFORE msg and the fields are evaluated.
 *
 *   KIROKU_INFO(lg, "connected", KIROKU_FIELDS(kiroku_str("peer", name), kiroku_i64("ms", 12)));
 *   KIROKU_DEBUG(lg, "tick", KIROKU_NOFIELDS);
 *
 * KIROKU_FIELDS(...) needs at least one field; use KIROKU_NOFIELDS for none (an empty initializer
 * is not valid C17, so a separate token is the portable way). lg is evaluated at most once and
 * must be a KirokuLogger pointer. The macros ignore the result of kiroku_log.
 * ---------------------------------------------------------------------------------------------- */

#define KIROKU_FIELDS(...)                                                                         \
    (const KirokuField[]){__VA_ARGS__}, sizeof((const KirokuField[]){__VA_ARGS__}) / sizeof(KirokuField)
#define KIROKU_NOFIELDS ((const KirokuField *)NULL), (size_t)0

/* The last argument (KIROKU_FIELDS(...) or KIROKU_NOFIELDS) expands to TWO function arguments, so it
 * is forwarded through the variadic tail of these macros. */
#define KIROKU_LOG_(lg, lvl, msg, ...)                                                             \
    do {                                                                                           \
        if ((int)(lvl) >= (int)KIROKU_COMPILE_LEVEL) {                                             \
            KirokuLogger *kiroku_lg_ = (lg);                                                       \
            if (kiroku_enabled(kiroku_lg_, (lvl))) {                                               \
                (void)kiroku_log(kiroku_lg_, (lvl), __FILE__, __LINE__, (msg), __VA_ARGS__);       \
            }                                                                                      \
        }                                                                                          \
    } while (0)

#define KIROKU_TRACE(lg, msg, ...) KIROKU_LOG_(lg, KIROKU_LEVEL_TRACE, msg, __VA_ARGS__)
#define KIROKU_DEBUG(lg, msg, ...) KIROKU_LOG_(lg, KIROKU_LEVEL_DEBUG, msg, __VA_ARGS__)
#define KIROKU_INFO(lg, msg, ...) KIROKU_LOG_(lg, KIROKU_LEVEL_INFO, msg, __VA_ARGS__)
#define KIROKU_WARN(lg, msg, ...) KIROKU_LOG_(lg, KIROKU_LEVEL_WARN, msg, __VA_ARGS__)
#define KIROKU_ERROR(lg, msg, ...) KIROKU_LOG_(lg, KIROKU_LEVEL_ERROR, msg, __VA_ARGS__)
#define KIROKU_FATAL(lg, msg, ...) KIROKU_LOG_(lg, KIROKU_LEVEL_FATAL, msg, __VA_ARGS__)

#ifdef __cplusplus
}
#endif

#endif /* KIROKU_KIROKU_H */
