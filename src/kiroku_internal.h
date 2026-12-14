/*
 * Kiroku internal header: NOT part of the public API, no promises. Only the C standard library.
 */
#ifndef KIROKU_INTERNAL_H
#define KIROKU_INTERNAL_H

#include "kiroku/kiroku.h"

#include <stddef.h>
#include <stdint.h>

/* ---------------------------------------------------------------------------
 * Bounded record writer
 *
 * Content is written in [0, limit]; limit = buf_size - 2 keeps room for the newline and the NUL.
 * When something does not fit, `overflow` is set and every later put is ignored. The writer
 * remembers the last "safe" position: a unit boundary where the record can still be ended with
 * the closing quote (when inside one) and the truncation marker. kiroku_w_finish() rolls back to
 * it on overflow, so a truncated record is always well-formed and always ends in a newline.
 * ------------------------------------------------------------------------ */

#define KIROKU_TRUNC_MARK " truncated=1"
#define KIROKU_TRUNC_MARK_LEN 12u

typedef struct KirokuWriter {
    char *buf;
    size_t limit;
    size_t len;
    int overflow;
    size_t safe_len;
    size_t safe_close; /* 1 when a closing quote must follow safe_len */
} KirokuWriter;

void kiroku_w_init(KirokuWriter *w, char *buf, size_t buf_size);
void kiroku_w_put(KirokuWriter *w, const char *s, size_t n);
void kiroku_w_puts(KirokuWriter *w, const char *s);
void kiroku_w_putc(KirokuWriter *w, char c);
/* Record that everything written so far is a complete unit (in_quote: inside a quoted string). */
void kiroku_w_checkpoint(KirokuWriter *w, int in_quote);
/* Ends the record (marker when truncated), adds '\n' and a NUL; returns the length without NUL. */
size_t kiroku_w_finish(KirokuWriter *w);

/* ---------------------------------------------------------------------------
 * Escaping (kiroku_escape.c). Strings are either NUL-terminated (terminated != 0, n ignored) or
 * counted (n bytes, may contain NULs). Nothing reads past the terminating NUL / the n bytes.
 * ------------------------------------------------------------------------ */

/* Appends the escaped body of a string (no surrounding quotes). Escapes: \n \r \t \\ \" and \xNN
 * (lowercase hex) for control bytes, DEL, bytes that are not valid UTF-8, C1 controls and Unicode
 * line / bidi controls. Whole units only; checkpoints inside a quote after each unit. */
void kiroku_esc_body(KirokuWriter *w, const char *p, size_t n, int terminated);

/* 1 when the string can be written without quotes: non-empty and only [A-Za-z0-9_.:/@%+,-]. At
 * most `cap` bytes are inspected (a longer value is cut by the buffer anyway). */
int kiroku_esc_is_bare(const char *p, size_t n, int terminated, size_t cap);

/* Appends a string that kiroku_esc_is_bare accepted, checkpointing after every byte. */
void kiroku_esc_bare(KirokuWriter *w, const char *p, size_t n, int terminated);

/* ---------------------------------------------------------------------------
 * Number formatting (kiroku_number.c). `out` must hold KIROKU_NUM_BUF bytes; no NUL is written.
 * ------------------------------------------------------------------------ */

#define KIROKU_NUM_BUF 40u

size_t kiroku_fmt_u64(char *out, uint64_t v);
size_t kiroku_fmt_i64(char *out, int64_t v);
/* Shortest decimal text that parses back to the same double (independent of the locale); "nan",
 * "inf" and "-inf" for non-finite values; "0" / "-0" for zeros. */
size_t kiroku_fmt_f64(char *out, double v);

#endif /* KIROKU_INTERNAL_H */
