/* unit: FILE*, callback and null sinks (anonymous temporary file at most; no named files). */
#include "record_check.h"
#include "test_util.h"

#include <stdlib.h>

static KirokuLogger make_logger(const KirokuSink *sink, KirokuTime *now, KirokuLevel level)
{
    KirokuConfig cfg;
    KirokuLogger lg;

    memset(&cfg, 0, sizeof cfg);
    cfg.level = level;
    cfg.sink = sink;
    cfg.clock = kt_fixed_clock;
    cfg.clock_ctx = now;
    if (kiroku_logger_init(&lg, &cfg) != 0) {
        fprintf(stderr, "  make_logger failed\n");
        kt_failures_in_case_++;
    }
    return lg;
}

static KirokuTime fixed_now(void)
{
    KirokuTime t;

    t.unix_sec = KT_T0;
    t.nsec = 123456789u;
    t.utc_offset_sec = 0;
    return t;
}

/* Reads everything written to fp so far. */
static const char *slurp(FILE *fp)
{
    static char out[8192];
    size_t n;

    fflush(fp);
    rewind(fp);
    n = fread(out, 1, sizeof out - 1, fp);
    out[n] = '\0';
    fseek(fp, 0, SEEK_END);
    return out;
}

/* ---- FILE* sink ----------------------------------------------------------------------------- */

static void file_sink_writes_one_record(void)
{
    FILE *fp = tmpfile();
    KirokuSink sink = kiroku_sink_file(fp);
    KirokuTime now = fixed_now();
    KirokuLogger lg;

    KT_CHECK(fp != NULL);
    if (fp == NULL) {
        return;
    }
    lg = make_logger(&sink, &now, KIROKU_LEVEL_INFO);
    KT_CHECK_INT(kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "to file", NULL, 0), 0);
    KT_CHECK_STR(slurp(fp), KT_TS0 " INFO  \"to file\"\n");
    fclose(fp);
}

static void file_sink_keeps_record_order(void)
{
    FILE *fp = tmpfile();
    KirokuSink sink = kiroku_sink_file(fp);
    KirokuTime now = fixed_now();
    KirokuLogger lg;
    int i;

    KT_CHECK(fp != NULL);
    if (fp == NULL) {
        return;
    }
    lg = make_logger(&sink, &now, KIROKU_LEVEL_TRACE);
    for (i = 0; i < 3; i++) {
        KirokuField f = kiroku_i64("i", i);
        kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "n", &f, 1);
    }
    KT_CHECK_STR(slurp(fp), KT_TS0 " INFO  \"n\" i=0\n" KT_TS0 " INFO  \"n\" i=1\n" KT_TS0
                                    " INFO  \"n\" i=2\n");
    fclose(fp);
}

static void file_sink_hostile_value_is_still_one_line(void)
{
    FILE *fp = tmpfile();
    KirokuSink sink = kiroku_sink_file(fp);
    KirokuTime now = fixed_now();
    KirokuLogger lg;
    KirokuField f = kiroku_str("v", "a\r\nFAKE\x1b[1m");
    const char *got;
    int lines = 0;

    KT_CHECK(fp != NULL);
    if (fp == NULL) {
        return;
    }
    lg = make_logger(&sink, &now, KIROKU_LEVEL_TRACE);
    kiroku_log(&lg, KIROKU_LEVEL_WARN, NULL, 0, "x", &f, 1);
    got = slurp(fp);
    for (; *got; got++) {
        lines += *got == '\n';
    }
    KT_CHECK_INT(lines, 1);
    fclose(fp);
}

static void file_sink_disabled_level_writes_nothing(void)
{
    FILE *fp = tmpfile();
    KirokuSink sink = kiroku_sink_file(fp);
    KirokuTime now = fixed_now();
    KirokuLogger lg;

    KT_CHECK(fp != NULL);
    if (fp == NULL) {
        return;
    }
    lg = make_logger(&sink, &now, KIROKU_LEVEL_ERROR);
    kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "quiet", NULL, 0);
    KT_CHECK_STR(slurp(fp), "");
    fclose(fp);
}

static void file_sink_truncated_record_still_ends_in_a_newline(void)
{
    FILE *fp = tmpfile();
    KirokuSink sink = kiroku_sink_file(fp);
    KirokuTime now = fixed_now();
    KirokuLogger lg;
    static char big[3000];
    const char *got;

    KT_CHECK(fp != NULL);
    if (fp == NULL) {
        return;
    }
    memset(big, 'b', sizeof big - 1);
    lg = make_logger(&sink, &now, KIROKU_LEVEL_TRACE);
    kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, big, NULL, 0);
    got = slurp(fp);
    KT_CHECK_INT(kt_record_violation(got, strlen(got), KIROKU_STACK_BUF_SIZE), 0);
    fclose(fp);
}

static void file_sink_struct_and_null_file(void)
{
    KirokuSink a = kiroku_sink_file(stderr);
    KirokuSink b = kiroku_sink_file(NULL);
    KirokuConfig cfg;
    KirokuLogger lg;

    KT_CHECK(a.write != NULL);
    KT_CHECK(a.ctx == (void *)stderr);
    KT_CHECK(b.write == NULL);
    memset(&cfg, 0, sizeof cfg);
    cfg.sink = &b;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), KIROKU_ERR_ARG); /* a NULL FILE* is rejected */
}

static void two_loggers_one_file_never_interleave_inside_a_line(void)
{
    FILE *fp = tmpfile();
    KirokuSink sink = kiroku_sink_file(fp);
    KirokuTime now = fixed_now();
    KirokuLogger a;
    KirokuLogger b;

    KT_CHECK(fp != NULL);
    if (fp == NULL) {
        return;
    }
    a = make_logger(&sink, &now, KIROKU_LEVEL_TRACE);
    b = make_logger(&sink, &now, KIROKU_LEVEL_TRACE);
    kiroku_log(&a, KIROKU_LEVEL_INFO, NULL, 0, "from a", NULL, 0);
    kiroku_log(&b, KIROKU_LEVEL_INFO, NULL, 0, "from b", NULL, 0);
    kiroku_log(&a, KIROKU_LEVEL_INFO, NULL, 0, "again a", NULL, 0);
    KT_CHECK_STR(slurp(fp), KT_TS0 " INFO  \"from a\"\n" KT_TS0 " INFO  \"from b\"\n" KT_TS0
                                    " INFO  \"again a\"\n");
    fclose(fp);
}

/* ---- callback sink -------------------------------------------------------------------------- */

typedef struct Probe {
    int calls;
    size_t last_len;
    int saw_nul;
    int saw_newline_last;
    int ret;
    void *seen_ctx;
} Probe;

static int probe_write(void *ctx, const char *data, size_t len)
{
    Probe *p = (Probe *)ctx;

    p->calls++;
    p->last_len = len;
    p->saw_nul = data[len] == '\0';
    p->saw_newline_last = len > 0 && data[len - 1] == '\n';
    p->seen_ctx = ctx;
    return p->ret;
}

static void callback_gets_one_whole_record_per_call(void)
{
    Probe p;
    KirokuSink sink;
    KirokuTime now = fixed_now();
    KirokuLogger lg;
    KirokuField f = kiroku_str("k", "v");

    memset(&p, 0, sizeof p);
    sink = kiroku_sink_callback(probe_write, &p);
    lg = make_logger(&sink, &now, KIROKU_LEVEL_TRACE);
    KT_CHECK_INT(kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "m", &f, 1), 0);
    KT_CHECK_INT(p.calls, 1);
    KT_CHECK_INT(p.last_len, strlen(KT_TS0 " INFO  \"m\" k=v\n"));
    KT_CHECK_INT(p.saw_newline_last, 1);
}

static void callback_data_is_nul_terminated_after_len(void)
{
    Probe p;
    KirokuSink sink;
    KirokuTime now = fixed_now();
    KirokuLogger lg;

    memset(&p, 0, sizeof p);
    sink = kiroku_sink_callback(probe_write, &p);
    lg = make_logger(&sink, &now, KIROKU_LEVEL_TRACE);
    kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "m", NULL, 0);
    KT_CHECK_INT(p.saw_nul, 1);
}

static void callback_receives_its_context(void)
{
    Probe p;
    KirokuSink sink;

    memset(&p, 0, sizeof p);
    sink = kiroku_sink_callback(probe_write, &p);
    KT_CHECK(sink.write == probe_write);
    KT_CHECK(sink.ctx == &p);
}

static void callback_failure_becomes_a_sink_error(void)
{
    Probe p;
    KirokuSink sink;
    KirokuTime now = fixed_now();
    KirokuLogger lg;

    memset(&p, 0, sizeof p);
    p.ret = -7;
    sink = kiroku_sink_callback(probe_write, &p);
    lg = make_logger(&sink, &now, KIROKU_LEVEL_TRACE);
    KT_CHECK_INT(kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "m", NULL, 0), KIROKU_ERR_SINK);
    p.ret = 0;
    KT_CHECK_INT(kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "m", NULL, 0), 0);
    KT_CHECK_INT(p.calls, 2); /* a failure does not disable the sink */
}

static void callback_is_not_called_for_disabled_levels_or_bad_input(void)
{
    Probe p;
    KirokuSink sink;
    KirokuTime now = fixed_now();
    KirokuLogger lg;

    memset(&p, 0, sizeof p);
    sink = kiroku_sink_callback(probe_write, &p);
    lg = make_logger(&sink, &now, KIROKU_LEVEL_WARN);
    kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "m", NULL, 0);
    kiroku_log(&lg, KIROKU_LEVEL_WARN, NULL, 0, NULL, NULL, 0);
    KT_CHECK_INT(p.calls, 0);
}

static void null_callback_is_rejected_at_init(void)
{
    KirokuSink sink = kiroku_sink_callback(NULL, NULL);
    KirokuConfig cfg;
    KirokuLogger lg;

    memset(&cfg, 0, sizeof cfg);
    cfg.sink = &sink;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), KIROKU_ERR_ARG);
}

static void callbacks_of_two_loggers_see_records_in_call_order(void)
{
    KtCapture cap;
    KirokuSink sink;
    KirokuTime now = fixed_now();
    KirokuLogger a;
    KirokuLogger b;

    memset(&cap, 0, sizeof cap);
    sink = kiroku_sink_callback(kt_capture_write, &cap);
    a = make_logger(&sink, &now, KIROKU_LEVEL_TRACE);
    b = make_logger(&sink, &now, KIROKU_LEVEL_TRACE);
    kiroku_log(&a, KIROKU_LEVEL_INFO, NULL, 0, "1", NULL, 0);
    kiroku_log(&b, KIROKU_LEVEL_INFO, NULL, 0, "2", NULL, 0);
    kiroku_log(&a, KIROKU_LEVEL_INFO, NULL, 0, "3", NULL, 0);
    KT_CHECK_INT(cap.calls, 3);
    KT_CHECK_STR(cap.data, KT_TS0 " INFO  \"1\"\n" KT_TS0 " INFO  \"2\"\n" KT_TS0 " INFO  \"3\"\n");
}

/* ---- null sink ------------------------------------------------------------------------------ */

static void null_sink_accepts_and_discards(void)
{
    KirokuSink sink = kiroku_sink_null();
    KirokuTime now = fixed_now();
    KirokuLogger lg;

    KT_CHECK(sink.write != NULL);
    lg = make_logger(&sink, &now, KIROKU_LEVEL_TRACE);
    KT_CHECK_INT(kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "gone", NULL, 0), 0);
    KT_CHECK_INT(kiroku_log(&lg, KIROKU_LEVEL_FATAL, NULL, 0, "gone too", NULL, 0), 0);
}

static void null_sink_still_validates_arguments(void)
{
    KirokuSink sink = kiroku_sink_null();
    KirokuTime now = fixed_now();
    KirokuLogger lg;

    lg = make_logger(&sink, &now, KIROKU_LEVEL_TRACE);
    KT_CHECK_INT(kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, NULL, NULL, 0), KIROKU_ERR_ARG);
    KT_CHECK_INT(kiroku_log(&lg, KIROKU_LEVEL_OFF, NULL, 0, "x", NULL, 0), KIROKU_ERR_ARG);
}

static void null_sink_is_shareable_between_loggers(void)
{
    KirokuSink sink = kiroku_sink_null();
    KirokuTime now = fixed_now();
    KirokuLogger a = make_logger(&sink, &now, KIROKU_LEVEL_TRACE);
    KirokuLogger b = make_logger(&sink, &now, KIROKU_LEVEL_ERROR);

    KT_CHECK_INT(kiroku_log(&a, KIROKU_LEVEL_INFO, NULL, 0, "a", NULL, 0), 0);
    KT_CHECK_INT(kiroku_log(&b, KIROKU_LEVEL_INFO, NULL, 0, "b", NULL, 0), 0);
    KT_CHECK(a.sink == b.sink);
}

int main(void)
{
    static const KtCase cases[] = {
        KT_CASE(file_sink_writes_one_record),
        KT_CASE(file_sink_keeps_record_order),
        KT_CASE(file_sink_hostile_value_is_still_one_line),
        KT_CASE(file_sink_disabled_level_writes_nothing),
        KT_CASE(file_sink_truncated_record_still_ends_in_a_newline),
        KT_CASE(file_sink_struct_and_null_file),
        KT_CASE(two_loggers_one_file_never_interleave_inside_a_line),
        KT_CASE(callback_gets_one_whole_record_per_call),
        KT_CASE(callback_data_is_nul_terminated_after_len),
        KT_CASE(callback_receives_its_context),
        KT_CASE(callback_failure_becomes_a_sink_error),
        KT_CASE(callback_is_not_called_for_disabled_levels_or_bad_input),
        KT_CASE(null_callback_is_rejected_at_init),
        KT_CASE(callbacks_of_two_loggers_see_records_in_call_order),
        KT_CASE(null_sink_accepts_and_discards),
        KT_CASE(null_sink_still_validates_arguments),
        KT_CASE(null_sink_is_shareable_between_loggers),
    };
    return kt_run("sink_file_callback", cases, sizeof cases / sizeof cases[0]);
}
