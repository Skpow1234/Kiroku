/* Logs a few records to stderr with the plain text formatter. No dependencies. */
#include "kiroku/kiroku.h"

#include <stdio.h>

int main(void)
{
    KirokuSink sink = kiroku_sink_file(stderr);
    KirokuConfig cfg = {.level = KIROKU_LEVEL_DEBUG, .sink = &sink};
    KirokuLogger lg;
    const char *hostile = "evil\n2026-12-14T00:00:00.000Z FATAL \"forged\" \x1b[31mred";

    if (kiroku_logger_init(&lg, &cfg) != KIROKU_OK) {
        fprintf(stderr, "kiroku_logger_init failed\n");
        return 1;
    }

    KIROKU_INFO(&lg, "listening", KIROKU_FIELDS(kiroku_u64("port", 8080u)));
    KIROKU_DEBUG(&lg, "config loaded", KIROKU_FIELDS(kiroku_str("path", "/etc/app.conf"),
                                                    kiroku_bool("dry_run", 0),
                                                    kiroku_f64("ratio", 0.25)));
    KIROKU_TRACE(&lg, "not shown: below the DEBUG threshold", KIROKU_NOFIELDS);
    KIROKU_WARN(&lg, "slow request", KIROKU_FIELDS(kiroku_i64("ms", 1250)));
    KIROKU_ERROR(&lg, "open failed", KIROKU_FIELDS(kiroku_str("name", "my file.txt"),
                                                  kiroku_err("errno", 2)));
    /* Hostile values are escaped: this stays ONE line and the ESC byte never reaches the stream. */
    KIROKU_INFO(&lg, "user input", KIROKU_FIELDS(kiroku_str("value", hostile)));
    return 0;
}
