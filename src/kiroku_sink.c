#include "kiroku_internal.h"

static int file_write(void *ctx, const char *data, size_t len)
{
    FILE *fp = (FILE *)ctx;

    if (fwrite(data, 1, len, fp) != len) {
        return -1;
    }
    /* Flush policy: every record is flushed, so a crash never loses an already reported record. */
    return fflush(fp) == 0 ? 0 : -1;
}

static int null_write(void *ctx, const char *data, size_t len)
{
    (void)ctx;
    (void)data;
    (void)len;
    return 0;
}

KirokuSink kiroku_sink_file(FILE *fp)
{
    KirokuSink s;

    s.write = fp != NULL ? file_write : NULL;
    s.ctx = fp;
    return s;
}

KirokuSink kiroku_sink_callback(KirokuWriteFn fn, void *ctx)
{
    KirokuSink s;

    s.write = fn;
    s.ctx = ctx;
    return s;
}

KirokuSink kiroku_sink_null(void)
{
    KirokuSink s;

    s.write = null_write;
    s.ctx = NULL;
    return s;
}
