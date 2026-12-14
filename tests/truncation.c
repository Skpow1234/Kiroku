/* unit: bounded records: truncate at a unit boundary, mark, never overflow the buffer. */
#include "record_check.h"
#include "test_util.h"

#include <stdlib.h>

#define GUARD 64
#define MAXBUF 4096

typedef struct Run {
    unsigned char mem[GUARD + MAXBUF + GUARD];
    KtCapture cap;
    KirokuSink sink;
    KirokuTime now;
    KirokuLogger lg;
} Run;

static Run g_run;

static int guards_intact(const Run *r, size_t buf_size)
{
    size_t i;

    for (i = 0; i < GUARD; i++) {
        if (r->mem[i] != 0xA5u || r->mem[GUARD + buf_size + i] != 0xA5u) {
            return 0;
        }
    }
    return 1;
}

/* Logs one INFO record into a caller buffer of buf_size bytes surrounded by guard bytes. */
static const char *run(size_t buf_size, const char *msg, const KirokuField *f, size_t n)
{
    KirokuConfig cfg;
    int rc;

    memset(&g_run, 0, sizeof g_run);
    memset(g_run.mem, 0xA5, sizeof g_run.mem);
    g_run.now.unix_sec = KT_T0;
    g_run.now.nsec = 123456789u;
    g_run.sink = kiroku_sink_callback(kt_capture_write, &g_run.cap);
    memset(&cfg, 0, sizeof cfg);
    cfg.level = KIROKU_LEVEL_TRACE;
    cfg.sink = &g_run.sink;
    cfg.clock = kt_fixed_clock;
    cfg.clock_ctx = &g_run.now;
    cfg.buf = (char *)g_run.mem + GUARD;
    cfg.buf_size = buf_size;
    rc = kiroku_logger_init(&g_run.lg, &cfg);
    KT_CHECK_INT(rc, 0);
    kiroku_log(&g_run.lg, KIROKU_LEVEL_INFO, NULL, 0, msg, f, n);
    KT_CHECK(guards_intact(&g_run, buf_size));
    return g_run.cap.last;
}

static int ends_with(const char *s, const char *suffix)
{
    size_t a = strlen(s);
    size_t b = strlen(suffix);

    return a >= b && strcmp(s + a - b, suffix) == 0;
}

static char *repeat(char *out, const char *unit, size_t times)
{
    size_t i;

    out[0] = '\0';
    for (i = 0; i < times; i++) {
        strcat(out, unit);
    }
    return out;
}

static void record_that_fits_exactly_is_not_truncated(void)
{
    char msg[64];
    const char *r;

    /* prefix 32 bytes + msg + closing quote + newline = buf_size - 1 for msg of 29 in 64 bytes */
    r = run(64, repeat(msg, "a", 29), NULL, 0);
    KT_CHECK(!ends_with(r, "truncated=1\n"));
    KT_CHECK_INT(strlen(r), 63);
    KT_CHECK_STR(r, KT_TS0 " INFO  \"aaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"\n");
}

static void one_byte_too_long_is_truncated_and_marked(void)
{
    char msg[64];
    const char *r = run(64, repeat(msg, "a", 30), NULL, 0);

    KT_CHECK_STR(r, KT_TS0 " INFO  \"aaaaaaaaaaaaaaaaa\" truncated=1\n");
    KT_CHECK_INT(strlen(r), 63);
}

static void huge_message_in_the_default_stack_buffer(void)
{
    static char msg[6000];
    KtFx f;
    size_t i;

    for (i = 0; i < sizeof msg - 1; i++) {
        msg[i] = 'x';
    }
    msg[sizeof msg - 1] = '\0';
    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_INT(kiroku_log(&f.lg, KIROKU_LEVEL_INFO, NULL, 0, msg, NULL, 0), 0);
    KT_CHECK_INT(f.cap.last_len, KIROKU_STACK_BUF_SIZE - 1);
    KT_CHECK(ends_with(f.cap.last, "x\" truncated=1\n"));
    KT_CHECK_INT(kt_record_violation(f.cap.last, f.cap.last_len, KIROKU_STACK_BUF_SIZE), 0);
}

static void truncation_never_splits_a_utf8_character(void)
{
    char msg[256];
    const char *r;
    size_t sz;

    for (sz = 64; sz < 80; sz++) {
        r = run(sz, repeat(msg, "\xc3\xa9", 100), NULL, 0); /* 100 x e-acute */
        KT_CHECK_INT(kt_record_violation(r, strlen(r), sz), 0);
        KT_CHECK(ends_with(r, "\" truncated=1\n"));
    }
    r = run(64, repeat(msg, "\xf0\x9f\x98\x80", 60), NULL, 0); /* 4-byte characters */
    KT_CHECK_INT(kt_record_violation(r, strlen(r), 64), 0);
}

static void truncation_never_splits_an_escape_sequence(void)
{
    char msg[256];
    size_t sz;

    for (sz = 64; sz < 90; sz++) {
        const char *r = run(sz, repeat(msg, "\n", 100), NULL, 0);
        /* body between the quotes must be whole "\n" pairs; marker follows the closing quote */
        const char *q = strchr(r, '"');
        size_t body = 0;
        KT_CHECK(q != NULL);
        if (q != NULL) {
            const char *p = q + 1;
            while (p[0] == '\\' && p[1] == 'n') {
                p += 2;
                body++;
            }
            KT_CHECK_STR(p, "\" truncated=1\n");
            KT_CHECK(body > 0);
        }
    }
}

static void whole_fields_are_dropped_when_a_number_does_not_fit(void)
{
    KirokuField fl[2];
    const char *r;

    fl[0] = kiroku_i64("a", 1);
    fl[1] = kiroku_u64("big", 12345678901234567890ull);
    r = run(64, "m", fl, 2);
    KT_CHECK_STR(r, KT_TS0 " INFO  \"m\" a=1 truncated=1\n");
}

static void a_field_that_fits_but_leaves_no_room_for_the_marker_is_dropped_too(void)
{
    KirokuField fl[2];
    const char *r;

    /* "a" record is 34 bytes; " count=1234567890" brings it to 51 (fits, but no room for the marker),
     * the next number then overflows, so both are rolled back. */
    fl[0] = kiroku_i64("count", 1234567890);
    fl[1] = kiroku_u64("big", 12345678901234567890ull);
    r = run(64, "a", fl, 2);
    KT_CHECK_STR(r, KT_TS0 " INFO  \"a\" truncated=1\n");
}

static void a_last_field_that_fits_exactly_is_kept(void)
{
    KirokuField fl = kiroku_i64("count", 1234567890);
    const char *r = run(64, "a", &fl, 1);

    KT_CHECK_STR(r, KT_TS0 " INFO  \"a\" count=1234567890\n");
}

static void long_bare_value_is_cut_and_marked(void)
{
    static char val[300];
    KirokuField f;
    const char *r;

    memset(val, 'v', sizeof val - 1);
    f = kiroku_str("k", val);
    r = run(64, "m", &f, 1);
    KT_CHECK(ends_with(r, "vvv truncated=1\n"));
    KT_CHECK(strstr(r, " k=vvv") != NULL);
    KT_CHECK_INT(kt_record_violation(r, strlen(r), 64), 0);
}

static void long_quoted_value_is_cut_with_the_closing_quote(void)
{
    static char val[300];
    KirokuField f;
    const char *r;
    size_t i;

    for (i = 0; i < sizeof val - 1; i++) {
        val[i] = i % 2 ? ' ' : 'w';
    }
    f = kiroku_str("k", val);
    r = run(80, "m", &f, 1);
    KT_CHECK(strstr(r, " k=\"w w w") != NULL);
    KT_CHECK(ends_with(r, "\" truncated=1\n"));
    KT_CHECK_INT(kt_record_violation(r, strlen(r), 80), 0);
}

static void huge_hex_value_is_cut_at_a_byte_boundary(void)
{
    static unsigned char raw[2000];
    KirokuField f;
    const char *r;
    const char *eq;

    memset(raw, 0xab, sizeof raw);
    f = kiroku_hex("h", raw, sizeof raw);
    r = run(100, "m", &f, 1);
    eq = strstr(r, " h=");
    KT_CHECK(eq != NULL);
    if (eq != NULL) {
        size_t digits = strcspn(eq + 3, " ");
        KT_CHECK_INT(digits % 2, 0);
        KT_CHECK(digits > 0);
    }
    KT_CHECK(ends_with(r, " truncated=1\n"));
}

static void every_buffer_size_and_message_length_is_exact(void)
{
    char msg[256];
    size_t bs;
    size_t m;

    for (bs = KIROKU_MIN_BUF_SIZE; bs <= 130; bs++) {
        for (m = 0; m <= 120; m++) {
            const char *r;
            int should_truncate = (m + 34u) > (bs - 1u);
            memset(msg, 'a', m);
            msg[m] = '\0';
            r = run(bs, msg, NULL, 0);
            if (kt_record_violation(r, strlen(r), bs) != 0 ||
                ends_with(r, " truncated=1\n") != should_truncate) {
                fprintf(stderr, "  bs=%zu m=%zu: [%s]\n", bs, m, r);
                KT_CHECK(0);
                return;
            }
        }
    }
}

static void many_large_fields_in_every_small_buffer(void)
{
    static char big[200];
    KirokuField fl[KIROKU_MAX_FIELDS];
    size_t i;
    size_t bs;

    memset(big, 'z', sizeof big - 1);
    for (i = 0; i < KIROKU_MAX_FIELDS; i++) {
        fl[i] = (i % 3 == 0) ? kiroku_str("s", big) : (i % 3 == 1) ? kiroku_f64("f", 1e300 / 7)
                                                                    : kiroku_i64("i", INT64_MIN);
    }
    for (bs = KIROKU_MIN_BUF_SIZE; bs < 400; bs += 7) {
        const char *r = run(bs, "many", fl, KIROKU_MAX_FIELDS);
        KT_CHECK_INT(kt_record_violation(r, strlen(r), bs), 0);
    }
}

static void bigger_caller_buffer_holds_a_bigger_record(void)
{
    static char msg[2001];
    const char *r;

    memset(msg, 'q', sizeof msg - 1);
    r = run(MAXBUF, msg, NULL, 0);
    KT_CHECK(!ends_with(r, "truncated=1\n"));
    KT_CHECK_INT(strlen(r), 2000 + 34);
}

static void attacker_cannot_forge_the_truncation_marker(void)
{
    KirokuField fl[2];
    const char *r;

    fl[0] = kiroku_str("truncated", "1");
    fl[1] = kiroku_str("note", " truncated=1");
    r = run(200, "m", fl, 2);
    KT_CHECK_STR(r, KT_TS0 " INFO  \"m\" f_truncated=1 note=\" truncated=1\"\n");
}

int main(void)
{
    static const KtCase cases[] = {
        KT_CASE(record_that_fits_exactly_is_not_truncated),
        KT_CASE(one_byte_too_long_is_truncated_and_marked),
        KT_CASE(huge_message_in_the_default_stack_buffer),
        KT_CASE(truncation_never_splits_a_utf8_character),
        KT_CASE(truncation_never_splits_an_escape_sequence),
        KT_CASE(whole_fields_are_dropped_when_a_number_does_not_fit),
        KT_CASE(a_field_that_fits_but_leaves_no_room_for_the_marker_is_dropped_too),
        KT_CASE(a_last_field_that_fits_exactly_is_kept),
        KT_CASE(long_bare_value_is_cut_and_marked),
        KT_CASE(long_quoted_value_is_cut_with_the_closing_quote),
        KT_CASE(huge_hex_value_is_cut_at_a_byte_boundary),
        KT_CASE(every_buffer_size_and_message_length_is_exact),
        KT_CASE(many_large_fields_in_every_small_buffer),
        KT_CASE(bigger_caller_buffer_holds_a_bigger_record),
        KT_CASE(attacker_cannot_forge_the_truncation_marker),
    };
    return kt_run("truncation", cases, sizeof cases / sizeof cases[0]);
}
