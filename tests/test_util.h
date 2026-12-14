/* Tiny test helper: no framework. Each test file lists its cases and calls kt_run(). */
#ifndef KIROKU_TEST_UTIL_H
#define KIROKU_TEST_UTIL_H

#include "kiroku/kiroku.h"

#include <stdio.h>
#include <string.h>

static int kt_failures_in_case_ = 0;

#define KT_CHECK(cond)                                                                             \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            fprintf(stderr, "  %s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond);             \
            kt_failures_in_case_++;                                                                \
        }                                                                                          \
    } while (0)

#define KT_CHECK_INT(actual, expected)                                                             \
    do {                                                                                           \
        long long kt_a_ = (long long)(actual);                                                     \
        long long kt_e_ = (long long)(expected);                                                   \
        if (kt_a_ != kt_e_) {                                                                      \
            fprintf(stderr, "  %s:%d: %s == %lld, expected %lld\n", __FILE__, __LINE__, #actual,   \
                    kt_a_, kt_e_);                                                                 \
            kt_failures_in_case_++;                                                                \
        }                                                                                          \
    } while (0)

#define KT_CHECK_STR(actual, expected)                                                             \
    do {                                                                                           \
        const char *kt_a_ = (actual);                                                              \
        const char *kt_e_ = (expected);                                                            \
        if (kt_a_ == NULL || strcmp(kt_a_, kt_e_) != 0) {                                          \
            fprintf(stderr, "  %s:%d: %s\n    actual:   [%s]\n    expected: [%s]\n", __FILE__,     \
                    __LINE__, #actual, kt_a_ ? kt_a_ : "(null)", kt_e_);                           \
            kt_failures_in_case_++;                                                                \
        }                                                                                          \
    } while (0)

typedef struct KtCase {
    const char *name;
    void (*fn)(void);
} KtCase;

#define KT_CASE(fn) {#fn, fn}

static inline int kt_run(const char *suite, const KtCase *cases, size_t n)
{
    size_t i;
    size_t passed = 0;

    for (i = 0; i < n; i++) {
        kt_failures_in_case_ = 0;
        cases[i].fn();
        if (kt_failures_in_case_ == 0) {
            passed++;
            printf("ok   %s.%s\n", suite, cases[i].name);
        } else {
            printf("FAIL %s.%s\n", suite, cases[i].name);
        }
    }
    printf("%s: %zu/%zu cases passed\n", suite, passed, n);
    return passed == n ? 0 : 1;
}

/* ---- fixed clock + capturing callback sink -------------------------------------------------- */

/* 2026-12-14T06:34:00Z */
#define KT_T0 1797230040LL
#define KT_TS0 "2026-12-14T06:34:00.123Z"

static inline KirokuTime kt_fixed_clock(void *ctx)
{
    return *(const KirokuTime *)ctx;
}

typedef struct KtCapture {
    char data[16384]; /* every record written, concatenated */
    size_t len;
    char last[4096]; /* the last record only */
    size_t last_len;
    int calls;
    int fail; /* non-zero: the sink reports failure */
    int nul_ok;
} KtCapture;

static inline int kt_capture_write(void *ctx, const char *d, size_t n)
{
    KtCapture *c = (KtCapture *)ctx;

    c->calls++;
    c->nul_ok = d[n] == '\0';
    if (c->len + n < sizeof c->data) {
        memcpy(c->data + c->len, d, n);
        c->len += n;
        c->data[c->len] = '\0';
    }
    c->last_len = n < sizeof c->last - 1 ? n : sizeof c->last - 1;
    memcpy(c->last, d, c->last_len);
    c->last[c->last_len] = '\0';
    return c->fail ? 1 : 0;
}

typedef struct KtFx {
    KtCapture cap;
    KirokuSink sink;
    KirokuTime now;
    KirokuLogger lg;
} KtFx;

/* Logger at `level` with the fixed clock (2026-12-14T06:34:00.123Z, UTC) and the capture sink.
 * buf == NULL uses the stack buffer. */
static inline void kt_fx_init(KtFx *f, KirokuLevel level, char *buf, size_t buf_size)
{
    KirokuConfig cfg;
    int rc;

    memset(f, 0, sizeof *f);
    f->now.unix_sec = KT_T0;
    f->now.nsec = 123456789u;
    f->now.utc_offset_sec = 0;
    f->sink = kiroku_sink_callback(kt_capture_write, &f->cap);
    memset(&cfg, 0, sizeof cfg);
    cfg.level = level;
    cfg.sink = &f->sink;
    cfg.clock = kt_fixed_clock;
    cfg.clock_ctx = &f->now;
    cfg.buf = buf;
    cfg.buf_size = buf_size;
    rc = kiroku_logger_init(&f->lg, &cfg);
    if (rc != 0) {
        fprintf(stderr, "kt_fx_init failed: %d\n", rc);
        kt_failures_in_case_++;
    }
}

#endif /* KIROKU_TEST_UTIL_H */
