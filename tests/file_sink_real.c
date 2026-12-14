/* integration: the FILE* sink against a real, named file (write, flush, reopen, append, failure). */
#include "test_util.h"

#define PATH "kiroku_it_file.log"

static KirokuTime g_now = {KT_T0, 123456789u, 0};

static KirokuLogger open_logger(KirokuSink *sink, FILE *fp)
{
    KirokuConfig cfg;
    KirokuLogger lg;

    *sink = kiroku_sink_file(fp);
    memset(&cfg, 0, sizeof cfg);
    cfg.level = KIROKU_LEVEL_TRACE;
    cfg.sink = sink;
    cfg.clock = kt_fixed_clock;
    cfg.clock_ctx = &g_now;
    KT_CHECK_INT(kiroku_logger_init(&lg, &cfg), 0);
    return lg;
}

static size_t read_file(const char *mode_path, char *out, size_t cap)
{
    FILE *fp = fopen(mode_path, "rb");
    size_t n = 0;

    if (fp != NULL) {
        n = fread(out, 1, cap - 1u, fp);
        fclose(fp);
    }
    out[n] = '\0';
    return n;
}

static void write_close_reopen_read_back(void)
{
    char got[512];
    KirokuSink sink;
    KirokuLogger lg;
    FILE *fp = fopen(PATH, "wb");

    KT_CHECK(fp != NULL);
    if (fp == NULL) {
        return;
    }
    lg = open_logger(&sink, fp);
    KIROKU_INFO(&lg, "one", KIROKU_FIELDS(kiroku_i64("n", 1)));
    KIROKU_WARN(&lg, "two", KIROKU_NOFIELDS);
    fclose(fp);
    read_file(PATH, got, sizeof got);
    KT_CHECK_STR(got, KT_TS0 " INFO  \"one\" n=1\n" KT_TS0 " WARN  \"two\"\n");
    remove(PATH);
}

static void every_record_is_flushed_before_the_file_is_closed(void)
{
    char got[512];
    KirokuSink sink;
    KirokuLogger lg;
    FILE *fp = fopen(PATH, "wb");

    KT_CHECK(fp != NULL);
    if (fp == NULL) {
        return;
    }
    lg = open_logger(&sink, fp);
    KIROKU_ERROR(&lg, "crash soon", KIROKU_NOFIELDS);
    /* The writer is still open and nothing was flushed by the caller. */
    read_file(PATH, got, sizeof got);
    KT_CHECK_STR(got, KT_TS0 " ERROR \"crash soon\"\n");
    fclose(fp);
    remove(PATH);
}

static void append_mode_accumulates_across_loggers(void)
{
    char got[512];
    KirokuSink sink;
    KirokuLogger lg;
    FILE *fp = fopen(PATH, "wb");

    KT_CHECK(fp != NULL);
    if (fp == NULL) {
        return;
    }
    lg = open_logger(&sink, fp);
    KIROKU_INFO(&lg, "first run", KIROKU_NOFIELDS);
    fclose(fp);

    fp = fopen(PATH, "ab");
    KT_CHECK(fp != NULL);
    if (fp == NULL) {
        return;
    }
    lg = open_logger(&sink, fp);
    KIROKU_INFO(&lg, "second run", KIROKU_NOFIELDS);
    fclose(fp);

    read_file(PATH, got, sizeof got);
    KT_CHECK_STR(got, KT_TS0 " INFO  \"first run\"\n" KT_TS0 " INFO  \"second run\"\n");
    remove(PATH);
}

static void write_failure_is_reported(void)
{
    char got[64];
    KirokuSink sink;
    KirokuLogger lg;
    FILE *fp = fopen(PATH, "wb");

    KT_CHECK(fp != NULL);
    if (fp == NULL) {
        return;
    }
    fclose(fp);
    fp = fopen(PATH, "rb"); /* read-only stream: every write must fail */
    KT_CHECK(fp != NULL);
    if (fp == NULL) {
        return;
    }
    lg = open_logger(&sink, fp);
    KT_CHECK_INT(kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "x", NULL, 0), KIROKU_ERR_SINK);
    fclose(fp);
    KT_CHECK_INT(read_file(PATH, got, sizeof got), 0);
    remove(PATH);
}

static void large_hostile_batch_stays_line_per_record(void)
{
    char got[1 << 16];
    KirokuSink sink;
    KirokuLogger lg;
    FILE *fp = fopen(PATH, "wb");
    int i;
    size_t lines = 0;
    size_t n;
    size_t k;

    KT_CHECK(fp != NULL);
    if (fp == NULL) {
        return;
    }
    lg = open_logger(&sink, fp);
    for (i = 0; i < 100; i++) {
        KirokuField f = kiroku_str("v", "x\ny\r\n\x1b[31mz");
        kiroku_log(&lg, KIROKU_LEVEL_INFO, NULL, 0, "batch\n", &f, 1);
    }
    fclose(fp);
    n = read_file(PATH, got, sizeof got);
    for (k = 0; k < n; k++) {
        lines += got[k] == '\n';
        KT_CHECK(got[k] != '\x1b');
    }
    KT_CHECK_INT(lines, 100);
    remove(PATH);
}

int main(void)
{
    static const KtCase cases[] = {
        KT_CASE(write_close_reopen_read_back),
        KT_CASE(every_record_is_flushed_before_the_file_is_closed),
        KT_CASE(append_mode_accumulates_across_loggers),
        KT_CASE(write_failure_is_reported),
        KT_CASE(large_hostile_batch_stays_line_per_record),
    };
    return kt_run("file_sink_real", cases, sizeof cases / sizeof cases[0]);
}
