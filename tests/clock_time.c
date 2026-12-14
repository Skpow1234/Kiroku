/* unit: injectable clock and RFC 3339 timestamps (UTC and with an offset). */
#include "test_util.h"

static const char *fmt(int64_t sec, uint32_t nsec, int32_t off)
{
    static char out[KIROKU_TIME_BUF_SIZE];
    KirokuTime t;
    int n;

    t.unix_sec = sec;
    t.nsec = nsec;
    t.utc_offset_sec = off;
    n = kiroku_time_rfc3339(&t, out, sizeof out);
    return n < 0 ? "ERR" : out;
}

static void epoch_and_known_instants_in_utc(void)
{
    KT_CHECK_STR(fmt(0, 0, 0), "1970-01-01T00:00:00.000Z");
    KT_CHECK_STR(fmt(1700000000, 0, 0), "2023-11-14T22:13:20.000Z");
    KT_CHECK_STR(fmt(KT_T0, 123456789u, 0), "2026-12-14T06:34:00.123Z");
    KT_CHECK_STR(fmt(1735689599, 0, 0), "2024-12-31T23:59:59.000Z");
}

static void leap_days_and_century_rule(void)
{
    KT_CHECK_STR(fmt(951782400, 0, 0), "2000-02-29T00:00:00.000Z");       /* 2000 is a leap year */
    KT_CHECK_STR(fmt(951782400 + 86400, 0, 0), "2000-03-01T00:00:00.000Z");
    KT_CHECK_STR(fmt(4107542400LL, 0, 0), "2100-03-01T00:00:00.000Z");     /* 2100 is not */
    KT_CHECK_STR(fmt(4107542400LL - 1, 0, 0), "2100-02-28T23:59:59.000Z");
}

static void before_the_epoch(void)
{
    KT_CHECK_STR(fmt(-1, 0, 0), "1969-12-31T23:59:59.000Z");
    KT_CHECK_STR(fmt(-86400, 0, 0), "1969-12-31T00:00:00.000Z");
    KT_CHECK_STR(fmt(-86401, 500000000u, 0), "1969-12-30T23:59:59.500Z");
}

static void extremes_of_the_supported_range(void)
{
    KT_CHECK_STR(fmt(-62167219200LL, 0, 0), "0000-01-01T00:00:00.000Z");
    KT_CHECK_STR(fmt(253402300799LL, 999999999u, 0), "9999-12-31T23:59:59.999Z");
}

static void positive_and_negative_offsets(void)
{
    KT_CHECK_STR(fmt(1700000000, 0, 19800), "2023-11-15T03:43:20.000+05:30");
    KT_CHECK_STR(fmt(1700000000, 0, -18000), "2023-11-14T17:13:20.000-05:00");
    KT_CHECK_STR(fmt(0, 0, -60), "1969-12-31T23:59:00.000-00:01");
    KT_CHECK_STR(fmt(0, 0, 86340), "1970-01-01T23:59:00.000+23:59");
    KT_CHECK_STR(fmt(0, 0, -86340), "1969-12-31T00:01:00.000-23:59");
}

static void offset_applies_to_the_local_date(void)
{
    /* 2026-12-31T23:30:00Z is already the next year at +01:00. */
    KT_CHECK_STR(fmt(1798759800, 0, 3600), "2027-01-01T00:30:00.000+01:00");
}

static void milliseconds_are_truncated_not_rounded(void)
{
    KT_CHECK_STR(fmt(0, 999999u, 0), "1970-01-01T00:00:00.000Z");
    KT_CHECK_STR(fmt(0, 1000000u, 0), "1970-01-01T00:00:00.001Z");
    KT_CHECK_STR(fmt(0, 999999999u, 0), "1970-01-01T00:00:00.999Z");
    KT_CHECK_STR(fmt(0, 42000000u, 0), "1970-01-01T00:00:00.042Z");
}

static void invalid_times_are_rejected(void)
{
    KT_CHECK_STR(fmt(0, 1000000000u, 0), "ERR");
    KT_CHECK_STR(fmt(0, 0, 61), "ERR");
    KT_CHECK_STR(fmt(0, 0, 86400), "ERR");
    KT_CHECK_STR(fmt(0, 0, -86400), "ERR");
    KT_CHECK_STR(fmt(253402300800LL, 0, 0), "ERR");
    KT_CHECK_STR(fmt(-62167219201LL, 0, 0), "ERR");
    KT_CHECK_STR(fmt(253402300799LL, 0, 60), "ERR"); /* local time would be year 10000 */
}

static void extreme_integers_do_not_overflow(void)
{
    KT_CHECK_STR(fmt(INT64_MAX, 0, 86340), "ERR");
    KT_CHECK_STR(fmt(INT64_MIN, 0, -86340), "ERR");
    KT_CHECK_STR(fmt(INT64_MAX, 0xFFFFFFFFu, INT32_MAX), "ERR");
    KT_CHECK_STR(fmt(INT64_MIN, 0, INT32_MIN), "ERR");
}

static void bad_arguments(void)
{
    char out[KIROKU_TIME_BUF_SIZE];
    KirokuTime t = {0, 0, 0};

    KT_CHECK_INT(kiroku_time_rfc3339(NULL, out, sizeof out), KIROKU_ERR_ARG);
    KT_CHECK_INT(kiroku_time_rfc3339(&t, NULL, sizeof out), KIROKU_ERR_ARG);
    KT_CHECK_INT(kiroku_time_rfc3339(&t, out, KIROKU_TIME_BUF_SIZE - 1u), KIROKU_ERR_ARG);
    KT_CHECK_INT(kiroku_time_rfc3339(&t, out, sizeof out), 24);
    KT_CHECK_INT(strlen(out), 24);
}

static void length_with_offset(void)
{
    char out[KIROKU_TIME_BUF_SIZE];
    KirokuTime t = {0, 0, 3600};

    KT_CHECK_INT(kiroku_time_rfc3339(&t, out, sizeof out), 29);
    KT_CHECK_INT(out[29], 0);
}

static int g_clock_calls;

static KirokuTime ticking_clock(void *ctx)
{
    KirokuTime t;

    t.unix_sec = *(const int64_t *)ctx + g_clock_calls;
    t.nsec = 5000000u * (uint32_t)g_clock_calls;
    t.utc_offset_sec = 0;
    g_clock_calls++;
    return t;
}

static void injected_clock_is_called_once_per_emitted_record(void)
{
    KtFx f;
    int64_t base = KT_T0;
    KirokuConfig cfg;

    kt_fx_init(&f, KIROKU_LEVEL_INFO, NULL, 0);
    memset(&cfg, 0, sizeof cfg);
    cfg.level = KIROKU_LEVEL_INFO;
    cfg.sink = &f.sink;
    cfg.clock = ticking_clock;
    cfg.clock_ctx = &base;
    g_clock_calls = 0;
    KT_CHECK_INT(kiroku_logger_init(&f.lg, &cfg), 0);

    kiroku_log(&f.lg, KIROKU_LEVEL_DEBUG, NULL, 0, "disabled", NULL, 0);
    KT_CHECK_INT(g_clock_calls, 0); /* a disabled level never reads the clock */
    kiroku_log(&f.lg, KIROKU_LEVEL_INFO, NULL, 0, "one", NULL, 0);
    kiroku_log(&f.lg, KIROKU_LEVEL_INFO, NULL, 0, "two", NULL, 0);
    KT_CHECK_INT(g_clock_calls, 2);
    KT_CHECK_STR(f.cap.data,
                 "2026-12-14T06:34:00.000Z INFO  \"one\"\n2026-12-14T06:34:01.005Z INFO  \"two\"\n");
}

static void fixed_clock_gives_byte_identical_records(void)
{
    KtFx a;
    KtFx b;
    KirokuField fields[2];

    fields[0] = kiroku_str("peer", "10.0.0.1");
    fields[1] = kiroku_f64("ratio", 0.5);
    kt_fx_init(&a, KIROKU_LEVEL_INFO, NULL, 0);
    kt_fx_init(&b, KIROKU_LEVEL_INFO, NULL, 0);
    kiroku_log(&a.lg, KIROKU_LEVEL_WARN, NULL, 0, "same", fields, 2);
    kiroku_log(&b.lg, KIROKU_LEVEL_WARN, NULL, 0, "same", fields, 2);
    kiroku_log(&b.lg, KIROKU_LEVEL_WARN, NULL, 0, "same", fields, 2);
    KT_CHECK_INT(a.cap.last_len, b.cap.last_len);
    KT_CHECK(memcmp(a.cap.last, b.cap.last, a.cap.last_len) == 0);
    KT_CHECK_STR(a.cap.last, KT_TS0 " WARN  \"same\" peer=10.0.0.1 ratio=0.5\n");
}

static void logger_with_offset_clock_prints_the_offset(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_INFO, NULL, 0);
    f.now.utc_offset_sec = 19800;
    kiroku_log(&f.lg, KIROKU_LEVEL_INFO, NULL, 0, "ist", NULL, 0);
    KT_CHECK_STR(f.cap.last, "2026-12-14T12:04:00.123+05:30 INFO  \"ist\"\n");
}

static void broken_clock_gives_a_placeholder_not_a_failure(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_INFO, NULL, 0);
    f.now.nsec = 4000000000u; /* invalid */
    KT_CHECK_INT(kiroku_log(&f.lg, KIROKU_LEVEL_INFO, NULL, 0, "x", NULL, 0), 0);
    KT_CHECK_STR(f.cap.last, "0000-00-00T00:00:00.000Z INFO  \"x\"\n");
    f.now.nsec = 0;
    f.now.unix_sec = INT64_MAX;
    KT_CHECK_INT(kiroku_log(&f.lg, KIROKU_LEVEL_INFO, NULL, 0, "y", NULL, 0), 0);
    KT_CHECK_STR(f.cap.last, "0000-00-00T00:00:00.000Z INFO  \"y\"\n");
}

static void default_clock_returns_a_sane_value(void)
{
    KirokuTime t = kiroku_clock_utc(NULL);

    KT_CHECK(t.nsec < 1000000000u);
    KT_CHECK_INT(t.utc_offset_sec, 0);
}

int main(void)
{
    static const KtCase cases[] = {
        KT_CASE(epoch_and_known_instants_in_utc),
        KT_CASE(leap_days_and_century_rule),
        KT_CASE(before_the_epoch),
        KT_CASE(extremes_of_the_supported_range),
        KT_CASE(positive_and_negative_offsets),
        KT_CASE(offset_applies_to_the_local_date),
        KT_CASE(milliseconds_are_truncated_not_rounded),
        KT_CASE(invalid_times_are_rejected),
        KT_CASE(extreme_integers_do_not_overflow),
        KT_CASE(bad_arguments),
        KT_CASE(length_with_offset),
        KT_CASE(injected_clock_is_called_once_per_emitted_record),
        KT_CASE(fixed_clock_gives_byte_identical_records),
        KT_CASE(logger_with_offset_clock_prints_the_offset),
        KT_CASE(broken_clock_gives_a_placeholder_not_a_failure),
        KT_CASE(default_clock_returns_a_sane_value),
    };
    return kt_run("clock_time", cases, sizeof cases / sizeof cases[0]);
}
