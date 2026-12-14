/* unit: logger init, buffers, lock hooks, custom formatter, error reporting. */
#include "record_check.h"
#include "test_util.h"

static KtCapture g_cap;
static KirokuSink g_sink;
static KirokuTime g_now;

static void setup(KirokuConfig *cfg)
{
    memset(&g_cap, 0, sizeof g_cap);
    g_sink = kiroku_sink_callback(kt_capture_write, &g_cap);
    g_now.unix_sec = KT_T0;
    g_now.nsec = 123456789u;
    g_now.utc_offset_sec = 0;
    memset(cfg, 0, sizeof *cfg);
    cfg->level = KIROKU_LEVEL_TRACE;
    cfg->sink = &g_sink;
    cfg->clock = kt_fixed_clock;
    cfg->clock_ctx = &g_now;
}

static void init_applies_defaults(void)
{
    KirokuConfig cfg;
    KirokuLogger lg;

    setup(&cfg);
    cfg.clock = NULL;
    cfg.format = NULL;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), 0);
    KT_CHECK(lg.format == &kiroku_format_text);
    KT_CHECK(lg.clock == kiroku_clock_utc);
    KT_CHECK(lg.buf == NULL);
    KT_CHECK_INT(lg.level, KIROKU_LEVEL_TRACE);
    KT_CHECK(lg.sink == &g_sink);
}

static void init_rejects_null_arguments(void)
{
    KirokuConfig cfg;
    KirokuLogger lg;

    setup(&cfg);
    KT_CHECK_INT(kiroku_logger_init(NULL, &cfg), KIROKU_ERR_ARG);
    KT_CHECK_INT(kiroku_logger_init(&lg, NULL), KIROKU_ERR_ARG);
    cfg.sink = NULL;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), KIROKU_ERR_ARG);
}

static void failed_init_leaves_a_logger_that_rejects_everything(void)
{
    KirokuConfig cfg;
    KirokuLogger lg;

    setup(&cfg);
    memset(&lg, 0xFF, sizeof lg);
    cfg.sink = NULL;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), KIROKU_ERR_ARG);
    KT_CHECK_INT(kiroku_log(&lg, KIROKU_LEVEL_FATAL, NULL, 0, "x", NULL, 0), KIROKU_ERR_ARG);
    KT_CHECK_INT(g_cap.calls, 0);
}

static void zero_initialized_logger_is_rejected_not_crashed(void)
{
    KirokuLogger lg;

    memset(&lg, 0, sizeof lg);
    KT_CHECK_INT(kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "x", NULL, 0), KIROKU_ERR_ARG);
}

static void init_checks_the_threshold_range(void)
{
    KirokuConfig cfg;
    KirokuLogger lg;

    setup(&cfg);
    cfg.level = KIROKU_LEVEL_OFF;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), 0);
    cfg.level = (KirokuLevel)7;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), KIROKU_ERR_ARG);
    cfg.level = (KirokuLevel)-1;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), KIROKU_ERR_ARG);
}

static void buffer_size_rules(void)
{
    KirokuConfig cfg;
    KirokuLogger lg;
    static char buf[256];

    setup(&cfg);
    cfg.buf = buf;
    cfg.buf_size = KIROKU_MIN_BUF_SIZE - 1u;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), KIROKU_ERR_ARG);
    cfg.buf_size = KIROKU_MIN_BUF_SIZE;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), 0);
    cfg.buf_size = 0;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), KIROKU_ERR_ARG);
    cfg.buf = NULL;
    cfg.buf_size = 128; /* a size without a buffer is ambiguous: rejected */
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), KIROKU_ERR_ARG);
    cfg.buf_size = 0;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), 0);
}

static void caller_buffer_receives_the_record(void)
{
    KirokuConfig cfg;
    KirokuLogger lg;
    static char buf[200];

    setup(&cfg);
    memset(buf, 0, sizeof buf);
    cfg.buf = buf;
    cfg.buf_size = sizeof buf;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), 0);
    kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "in buf", NULL, 0);
    KT_CHECK_STR(buf, KT_TS0 " INFO  \"in buf\"\n");
    KT_CHECK(g_cap.last_len == strlen(buf));
    kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "second", NULL, 0);
    KT_CHECK_STR(buf, KT_TS0 " INFO  \"second\"\n"); /* the buffer is reused per record */
}

static void config_is_copied_at_init(void)
{
    KirokuConfig cfg;
    KirokuLogger lg;

    setup(&cfg);
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), 0);
    cfg.level = KIROKU_LEVEL_OFF;
    cfg.clock = NULL;
    kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "still on", NULL, 0);
    KT_CHECK_INT(g_cap.calls, 1);
    KT_CHECK(strstr(g_cap.last, KT_TS0) == g_cap.last);
}

/* ---- lock hooks ----------------------------------------------------------------------------- */

static char g_events[64];
static int g_depth;

static void ev(char c)
{
    size_t n = strlen(g_events);

    if (n + 1 < sizeof g_events) {
        g_events[n] = c;
        g_events[n + 1] = '\0';
    }
}

static void lock_fn(void *ctx)
{
    (void)ctx;
    g_depth++;
    ev('L');
}

static void unlock_fn(void *ctx)
{
    (void)ctx;
    g_depth--;
    ev('U');
}

static int ev_write(void *ctx, const char *d, size_t n)
{
    (void)ctx;
    (void)d;
    (void)n;
    ev(g_depth == 1 ? 'W' : 'w'); /* 'W' = written while the lock is held */
    return 0;
}

static KirokuTime ev_clock(void *ctx)
{
    (void)ctx;
    ev(g_depth == 1 ? 'C' : 'c');
    return g_now;
}

static void lock_wraps_clock_format_and_write(void)
{
    KirokuConfig cfg;
    KirokuLogger lg;
    KirokuSink sink = kiroku_sink_callback(ev_write, NULL);

    setup(&cfg);
    cfg.sink = &sink;
    cfg.clock = ev_clock;
    cfg.lock = lock_fn;
    cfg.unlock = unlock_fn;
    g_events[0] = '\0';
    g_depth = 0;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), 0);
    kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "x", NULL, 0);
    KT_CHECK_STR(g_events, "LCWU");
    KT_CHECK_INT(g_depth, 0);
}

static void lock_is_not_taken_for_disabled_levels(void)
{
    KirokuConfig cfg;
    KirokuLogger lg;

    setup(&cfg);
    cfg.level = KIROKU_LEVEL_ERROR;
    cfg.lock = lock_fn;
    cfg.unlock = unlock_fn;
    g_events[0] = '\0';
    g_depth = 0;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), 0);
    kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "x", NULL, 0);
    KT_CHECK_STR(g_events, "");
}

static void lock_is_released_after_a_sink_failure_and_a_bad_field(void)
{
    KirokuConfig cfg;
    KirokuLogger lg;
    KirokuField bad = kiroku_i64(NULL, 1);

    setup(&cfg);
    cfg.lock = lock_fn;
    cfg.unlock = unlock_fn;
    g_events[0] = '\0';
    g_depth = 0;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), 0);
    g_cap.fail = 1;
    KT_CHECK_INT(kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "x", NULL, 0), KIROKU_ERR_SINK);
    KT_CHECK_INT(g_depth, 0);
    KT_CHECK_INT(kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "x", &bad, 1), KIROKU_ERR_ARG);
    KT_CHECK_INT(g_depth, 0);
    KT_CHECK_STR(g_events, "LULU");
}

static void lock_and_unlock_must_be_set_together(void)
{
    KirokuConfig cfg;
    KirokuLogger lg;

    setup(&cfg);
    cfg.lock = lock_fn;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), KIROKU_ERR_ARG);
    cfg.lock = NULL;
    cfg.unlock = unlock_fn;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), KIROKU_ERR_ARG);
}

/* ---- custom formatter ----------------------------------------------------------------------- */

static int fmt_ok(const KirokuRecord *r, char *buf, size_t sz, size_t *out_len)
{
    (void)sz;
    memcpy(buf, "custom\n", 8);
    *out_len = 7;
    return r->msg != NULL ? 0 : KIROKU_ERR_ARG;
}

static int fmt_bad_len(const KirokuRecord *r, char *buf, size_t sz, size_t *out_len)
{
    (void)r;
    (void)buf;
    *out_len = sz + 10u; /* a misbehaving formatter */
    return 0;
}

static int fmt_fails(const KirokuRecord *r, char *buf, size_t sz, size_t *out_len)
{
    (void)r;
    (void)buf;
    (void)sz;
    (void)out_len;
    return 5;
}

static void custom_formatter_is_used(void)
{
    KirokuConfig cfg;
    KirokuLogger lg;
    KirokuFormatter f = {"custom", fmt_ok};

    setup(&cfg);
    cfg.format = &f;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), 0);
    KT_CHECK_INT(kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "x", NULL, 0), 0);
    KT_CHECK_STR(g_cap.last, "custom\n");
}

static void misbehaving_formatters_never_reach_the_sink(void)
{
    KirokuConfig cfg;
    KirokuLogger lg;
    KirokuFormatter bad_len = {"bad_len", fmt_bad_len};
    KirokuFormatter fails = {"fails", fmt_fails};

    setup(&cfg);
    cfg.format = &bad_len;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), 0);
    KT_CHECK_INT(kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "x", NULL, 0), KIROKU_ERR_ARG);
    cfg.format = &fails;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), 0);
    KT_CHECK_INT(kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "x", NULL, 0), KIROKU_ERR_ARG);
    KT_CHECK_INT(g_cap.calls, 0);
}

static void formatter_without_a_function_is_rejected(void)
{
    KirokuConfig cfg;
    KirokuLogger lg;
    KirokuFormatter none = {"none", NULL};

    setup(&cfg);
    cfg.format = &none;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), KIROKU_ERR_ARG);
}

static void text_formatter_rejects_bad_direct_calls(void)
{
    char buf[KIROKU_MIN_BUF_SIZE];
    size_t len = 0;
    KirokuRecord r;

    memset(&r, 0, sizeof r);
    r.msg = "m";
    r.level = KIROKU_LEVEL_INFO;
    KT_CHECK_INT(kiroku_format_text.format(&r, buf, sizeof buf, &len), 0);
    KT_CHECK_INT(kt_record_violation(buf, len, sizeof buf), 0);
    KT_CHECK_INT(kiroku_format_text.format(&r, buf, sizeof buf - 1u, &len), KIROKU_ERR_ARG);
    KT_CHECK_INT(kiroku_format_text.format(&r, NULL, sizeof buf, &len), KIROKU_ERR_ARG);
    KT_CHECK_INT(kiroku_format_text.format(&r, buf, sizeof buf, NULL), KIROKU_ERR_ARG);
    KT_CHECK_INT(kiroku_format_text.format(NULL, buf, sizeof buf, &len), KIROKU_ERR_ARG);
    r.level = KIROKU_LEVEL_OFF;
    KT_CHECK_INT(kiroku_format_text.format(&r, buf, sizeof buf, &len), KIROKU_ERR_ARG);
}

int main(void)
{
    static const KtCase cases[] = {
        KT_CASE(init_applies_defaults),
        KT_CASE(init_rejects_null_arguments),
        KT_CASE(failed_init_leaves_a_logger_that_rejects_everything),
        KT_CASE(zero_initialized_logger_is_rejected_not_crashed),
        KT_CASE(init_checks_the_threshold_range),
        KT_CASE(buffer_size_rules),
        KT_CASE(caller_buffer_receives_the_record),
        KT_CASE(config_is_copied_at_init),
        KT_CASE(lock_wraps_clock_format_and_write),
        KT_CASE(lock_is_not_taken_for_disabled_levels),
        KT_CASE(lock_is_released_after_a_sink_failure_and_a_bad_field),
        KT_CASE(lock_and_unlock_must_be_set_together),
        KT_CASE(custom_formatter_is_used),
        KT_CASE(misbehaving_formatters_never_reach_the_sink),
        KT_CASE(formatter_without_a_function_is_rejected),
        KT_CASE(text_formatter_rejects_bad_direct_calls),
    };
    return kt_run("logger_init", cases, sizeof cases / sizeof cases[0]);
}
