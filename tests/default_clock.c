/* integration: the real default clock (wall time, not deterministic, so not a unit test). */
#include "test_util.h"

static KtCapture g_cap;

static KirokuLogger make(const KirokuSink *sink)
{
    KirokuConfig cfg;
    KirokuLogger lg;

    memset(&cfg, 0, sizeof cfg);
    cfg.level = KIROKU_LEVEL_TRACE;
    cfg.sink = sink; /* clock NULL: the default clock */
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), 0);
    return lg;
}

static int looks_like_rfc3339_utc(const char *s)
{
    static const char shape[] = "dddd-dd-ddTdd:dd:dd.dddZ";
    size_t i;

    for (i = 0; shape[i] != '\0'; i++) {
        if (shape[i] == 'd' ? (s[i] < '0' || s[i] > '9') : s[i] != shape[i]) {
            return 0;
        }
    }
    return 1;
}

static void default_clock_stamps_the_record_in_utc(void)
{
    KirokuSink sink = kiroku_sink_callback(kt_capture_write, &g_cap);
    KirokuLogger lg;

    memset(&g_cap, 0, sizeof g_cap);
    lg = make(&sink);
    KT_CHECK_INT(kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "now", NULL, 0), 0);
    KT_CHECK(looks_like_rfc3339_utc(g_cap.last));
}

static void default_clock_is_recent(void)
{
    KirokuTime t = kiroku_clock_utc(NULL);

    KT_CHECK(t.unix_sec > 1767225600LL); /* after 2026-01-01 */
    KT_CHECK(t.unix_sec < 4102444800LL); /* before 2100-01-01 */
    KT_CHECK_INT(t.utc_offset_sec, 0);
}

static void default_clock_does_not_go_backwards_within_a_run(void)
{
    KirokuTime a = kiroku_clock_utc(NULL);
    KirokuTime b = kiroku_clock_utc(NULL);

    KT_CHECK(b.unix_sec > a.unix_sec || (b.unix_sec == a.unix_sec && b.nsec >= a.nsec));
}

static void default_clock_year_is_plausible_in_the_record(void)
{
    KirokuSink sink = kiroku_sink_callback(kt_capture_write, &g_cap);
    KirokuLogger lg;

    memset(&g_cap, 0, sizeof g_cap);
    lg = make(&sink);
    kiroku_log(&lg, KIROKU_LEVEL_WARN, NULL, 0, "year", NULL, 0);
    KT_CHECK(strncmp(g_cap.last, "20", 2) == 0);
}

static void default_clock_records_have_the_level_after_the_timestamp(void)
{
    KirokuSink sink = kiroku_sink_callback(kt_capture_write, &g_cap);
    KirokuLogger lg;

    memset(&g_cap, 0, sizeof g_cap);
    lg = make(&sink);
    kiroku_log(&lg, KIROKU_LEVEL_ERROR, NULL, 0, "lvl", NULL, 0);
    KT_CHECK(strncmp(g_cap.last + 25, "ERROR \"lvl\"\n", 12) == 0);
}

int main(void)
{
    static const KtCase cases[] = {
        KT_CASE(default_clock_stamps_the_record_in_utc),
        KT_CASE(default_clock_is_recent),
        KT_CASE(default_clock_does_not_go_backwards_within_a_run),
        KT_CASE(default_clock_year_is_plausible_in_the_record),
        KT_CASE(default_clock_records_have_the_level_after_the_timestamp),
    };
    return kt_run("default_clock", cases, sizeof cases / sizeof cases[0]);
}
