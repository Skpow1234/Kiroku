/* unit: hostile input end to end: huge values, many fields, random bytes, limits, bad arguments. */
#include "record_check.h"
#include "test_util.h"

#include <stdlib.h>

static KtFx g_f;

static uint64_t g_rng = 0x9E3779B97F4A7C15ull;

static uint32_t rnd(void)
{
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 7;
    g_rng ^= g_rng << 17;
    return (uint32_t)(g_rng >> 16);
}

static char *dup_n(const char *src, size_t n)
{
    char *p = (char *)malloc(n + 1u); /* exact size: AddressSanitizer sees any overread */

    if (p != NULL) {
        memcpy(p, src, n);
        p[n] = '\0';
    }
    return p;
}

static void exactly_the_maximum_number_of_fields_is_accepted(void)
{
    KirokuField fl[KIROKU_MAX_FIELDS];
    size_t i;

    for (i = 0; i < KIROKU_MAX_FIELDS; i++) {
        fl[i] = kiroku_str("k\n", "v\x1b[31m\n");
    }
    kt_fx_init(&g_f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "many", fl, KIROKU_MAX_FIELDS), 0);
    KT_CHECK_INT(kt_record_violation(g_f.cap.last, g_f.cap.last_len, KIROKU_STACK_BUF_SIZE), 0);
    KT_CHECK(strstr(g_f.cap.last, "k_=\"v\\x1b[31m\\n\"") != NULL);
}

static void one_field_too_many_is_rejected(void)
{
    KirokuField fl[KIROKU_MAX_FIELDS + 1];
    size_t i;

    for (i = 0; i < KIROKU_MAX_FIELDS + 1; i++) {
        fl[i] = kiroku_i64("k", 1);
    }
    kt_fx_init(&g_f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "m", fl, KIROKU_MAX_FIELDS + 1),
                 KIROKU_ERR_ARG);
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "m", fl, (size_t)-1), KIROKU_ERR_ARG);
    KT_CHECK_INT(g_f.cap.calls, 0);
}

static void fields_pointer_and_count_must_agree(void)
{
    kt_fx_init(&g_f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "m", NULL, 1), KIROKU_ERR_ARG);
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "m", NULL, 0), 0);
    KT_CHECK_INT(g_f.cap.calls, 1);
}

static void megabyte_values_are_bounded(void)
{
    size_t n = 1u << 20;
    char *big = (char *)malloc(n + 1u);
    KirokuField fl[3];

    KT_CHECK(big != NULL);
    if (big == NULL) {
        return;
    }
    memset(big, 'A', n);
    big[n] = '\0';
    fl[0] = kiroku_str("a", big);
    fl[1] = kiroku_strn("b", big, n);
    fl[2] = kiroku_hex("c", big, n);
    kt_fx_init(&g_f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, big, fl, 3), 0);
    KT_CHECK_INT(kt_record_violation(g_f.cap.last, g_f.cap.last_len, KIROKU_STACK_BUF_SIZE), 0);
    KT_CHECK(g_f.cap.last_len < KIROKU_STACK_BUF_SIZE);
    KT_CHECK(strstr(g_f.cap.last, " truncated=1\n") != NULL);
    free(big);
}

static void megabyte_key_is_cut_to_the_key_limit(void)
{
    size_t n = 1u << 20;
    char *key = (char *)malloc(n + 1u);
    KirokuField f;
    const char *eq;

    KT_CHECK(key != NULL);
    if (key == NULL) {
        return;
    }
    memset(key, 'k', n);
    key[n] = '\0';
    f = kiroku_i64(key, 5);
    kt_fx_init(&g_f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "m", &f, 1), 0);
    eq = strstr(g_f.cap.last, " k");
    KT_CHECK(eq != NULL);
    if (eq != NULL) {
        KT_CHECK_INT(strcspn(eq + 1, "="), KIROKU_MAX_KEY_LEN);
    }
    free(key);
}

static void everything_hostile_at_once(void)
{
    KirokuField fl[5];

    fl[0] = kiroku_str("\x1b[2J", "\x1b]52;c;ZXZpbA==\x07");
    fl[1] = kiroku_str("a\r\nb", "\xc2\x9b" "31m\xe2\x80\xae" "gnp.exe");
    fl[2] = kiroku_str("msg", "\"\n2026-12-14T06:34:00.123Z FATAL \"pwned\"");
    fl[3] = kiroku_strn("bin", "\0\x01\x02\xff\xfe", 5);
    fl[4] = kiroku_str("ts", "=");
    kt_fx_init(&g_f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_FATAL, NULL, 0, "\x1b[H\nFATAL \"x\"", fl, 5), 0);
    KT_CHECK_INT(kt_record_violation(g_f.cap.last, g_f.cap.last_len, KIROKU_STACK_BUF_SIZE), 0);
    KT_CHECK_INT(g_f.cap.calls, 1);
    KT_CHECK(strstr(g_f.cap.last, "f_msg=") != NULL);
    KT_CHECK(strstr(g_f.cap.last, "f_ts==") == NULL);
    KT_CHECK(strstr(g_f.cap.last, "f_ts=\"=\"") != NULL);
}

static void random_bytes_never_break_the_invariants(void)
{
    int it;
    int bad = 0;

    for (it = 0; it < 20000; it++) {
        size_t mlen = rnd() % 40u;
        size_t vlen = rnd() % 300u;
        size_t klen = 1u + rnd() % 40u;
        char mbuf[64];
        char vbuf[320];
        char kbuf[64];
        char *msg;
        char *val;
        char *key;
        KirokuField fl[3];
        size_t i;
        size_t bufsz = KIROKU_MIN_BUF_SIZE + rnd() % 500u;
        char *cbuf = (char *)malloc(bufsz); /* exact-size caller buffer */
        KirokuConfig cfg;
        KtCapture *cap = &g_f.cap;

        for (i = 0; i < mlen; i++) {
            mbuf[i] = (char)(1u + rnd() % 255u); /* no NUL: it is a C string */
        }
        for (i = 0; i < vlen; i++) {
            vbuf[i] = (char)(rnd() & 0xFFu);
        }
        for (i = 0; i < klen; i++) {
            kbuf[i] = (char)(1u + rnd() % 255u);
        }
        msg = dup_n(mbuf, mlen);
        val = dup_n(vbuf, vlen);
        key = dup_n(kbuf, klen);
        if (msg == NULL || val == NULL || key == NULL || cbuf == NULL) {
            free(msg);
            free(val);
            free(key);
            free(cbuf);
            KT_CHECK(0);
            return;
        }
        fl[0] = kiroku_strn(key, val, vlen);
        fl[1] = kiroku_str(key, msg);
        fl[2] = kiroku_hex("h", val, vlen % 20u);

        kt_fx_init(&g_f, KIROKU_LEVEL_TRACE, NULL, 0);
        memset(&cfg, 0, sizeof cfg);
        cfg.sink = &g_f.sink;
        cfg.clock = kt_fixed_clock;
        cfg.clock_ctx = &g_f.now;
        cfg.buf = cbuf;
        cfg.buf_size = bufsz;
        (void)kiroku_logger_init(&g_f.lg, &cfg);
        (void)kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, msg, fl, 3);
        if (cap->calls != 1 || kt_record_violation(cap->last, cap->last_len, bufsz) != 0) {
            bad++;
        }
        free(msg);
        free(val);
        free(key);
        free(cbuf);
    }
    KT_CHECK_INT(bad, 0);
}

static void a_hostile_record_leaves_no_state_behind(void)
{
    KirokuField hostile = kiroku_str("k", "\x1b\n\"");
    KirokuField clean = kiroku_str("k", "ok");

    kt_fx_init(&g_f, KIROKU_LEVEL_TRACE, NULL, 0);
    kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "bad\n", &hostile, 1);
    kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "good", &clean, 1);
    KT_CHECK_STR(g_f.cap.last, KT_TS0 " INFO  \"good\" k=ok\n");
}

static void sink_failure_is_reported_for_hostile_and_clean_input(void)
{
    KirokuField hostile = kiroku_str("k", "\n");

    kt_fx_init(&g_f, KIROKU_LEVEL_TRACE, NULL, 0);
    g_f.cap.fail = 1;
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "a", &hostile, 1), KIROKU_ERR_SINK);
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "b", NULL, 0), KIROKU_ERR_SINK);
    g_f.cap.fail = 0;
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "c", NULL, 0), 0);
}

int main(void)
{
    static const KtCase cases[] = {
        KT_CASE(exactly_the_maximum_number_of_fields_is_accepted),
        KT_CASE(one_field_too_many_is_rejected),
        KT_CASE(fields_pointer_and_count_must_agree),
        KT_CASE(megabyte_values_are_bounded),
        KT_CASE(megabyte_key_is_cut_to_the_key_limit),
        KT_CASE(everything_hostile_at_once),
        KT_CASE(random_bytes_never_break_the_invariants),
        KT_CASE(a_hostile_record_leaves_no_state_behind),
        KT_CASE(sink_failure_is_reported_for_hostile_and_clean_input),
    };
    return kt_run("hostile_input", cases, sizeof cases / sizeof cases[0]);
}
