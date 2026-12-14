#include "kiroku_internal.h"

#include <string.h>

const char *kiroku_level_name(KirokuLevel level)
{
    switch (level) {
    case KIROKU_LEVEL_TRACE:
        return "trace";
    case KIROKU_LEVEL_DEBUG:
        return "debug";
    case KIROKU_LEVEL_INFO:
        return "info";
    case KIROKU_LEVEL_WARN:
        return "warn";
    case KIROKU_LEVEL_ERROR:
        return "error";
    case KIROKU_LEVEL_FATAL:
        return "fatal";
    case KIROKU_LEVEL_OFF:
        return "off";
    default:
        return "unknown";
    }
}

static int valid_threshold(KirokuLevel level)
{
    return (int)level >= (int)KIROKU_LEVEL_TRACE && (int)level <= (int)KIROKU_LEVEL_OFF;
}

int kiroku_logger_init(KirokuLogger *lg, const KirokuConfig *cfg)
{
    if (lg == NULL) {
        return KIROKU_ERR_ARG;
    }
    memset(lg, 0, sizeof *lg);
    if (cfg == NULL || cfg->sink == NULL || cfg->sink->write == NULL || !valid_threshold(cfg->level) ||
        (cfg->buf == NULL && cfg->buf_size != 0u) ||
        (cfg->buf != NULL && cfg->buf_size < KIROKU_MIN_BUF_SIZE) ||
        ((cfg->lock == NULL) != (cfg->unlock == NULL))) {
        return KIROKU_ERR_ARG;
    }
    lg->level = cfg->level;
    lg->sink = cfg->sink;
    lg->format = cfg->format != NULL ? cfg->format : &kiroku_format_text;
    lg->clock = cfg->clock != NULL ? cfg->clock : kiroku_clock_utc;
    lg->clock_ctx = cfg->clock_ctx;
    lg->buf = cfg->buf;
    lg->buf_size = cfg->buf_size;
    lg->lock = cfg->lock;
    lg->unlock = cfg->unlock;
    lg->lock_ctx = cfg->lock_ctx;
    if (lg->format->format == NULL) {
        memset(lg, 0, sizeof *lg);
        return KIROKU_ERR_ARG;
    }
    return KIROKU_OK;
}

void kiroku_set_level(KirokuLogger *lg, KirokuLevel level)
{
    if (lg != NULL && valid_threshold(level)) {
        lg->level = level;
    }
}

int kiroku_log(KirokuLogger *lg, KirokuLevel level, const char *file, int line, const char *msg,
               const KirokuField *fields, size_t nfields)
{
    char stack_buf[KIROKU_STACK_BUF_SIZE];
    KirokuRecord rec;
    char *buf;
    size_t buf_size;
    size_t len = 0;
    int rc;

    if (lg == NULL || (int)level < (int)KIROKU_LEVEL_TRACE || (int)level >= (int)KIROKU_LEVEL_OFF) {
        return KIROKU_ERR_ARG;
    }
    if ((int)level < (int)lg->level) {
        return KIROKU_OK; /* disabled: nothing else is looked at */
    }
    if (lg->sink == NULL || lg->sink->write == NULL || lg->format == NULL ||
        lg->format->format == NULL || lg->clock == NULL || msg == NULL ||
        (lg->buf != NULL && lg->buf_size < KIROKU_MIN_BUF_SIZE) || nfields > KIROKU_MAX_FIELDS ||
        (nfields > 0u && fields == NULL)) {
        return KIROKU_ERR_ARG;
    }

    if (lg->buf != NULL) {
        buf = lg->buf;
        buf_size = lg->buf_size;
    } else {
        buf = stack_buf;
        buf_size = sizeof stack_buf;
    }

    if (lg->lock != NULL) {
        lg->lock(lg->lock_ctx);
    }

    rec.level = level;
    rec.time = lg->clock(lg->clock_ctx);
    rec.file = file;
    rec.line = line;
    rec.msg = msg;
    rec.fields = fields;
    rec.nfields = nfields;

    rc = lg->format->format(&rec, buf, buf_size, &len);
    if (rc == KIROKU_OK && (len == 0u || len >= buf_size)) {
        rc = KIROKU_ERR_ARG; /* a misbehaving custom formatter: never hand a bad length to a sink */
    } else if (rc == KIROKU_OK) {
        rc = lg->sink->write(lg->sink->ctx, buf, len) == 0 ? KIROKU_OK : KIROKU_ERR_SINK;
    } else {
        rc = KIROKU_ERR_ARG;
    }

    if (lg->unlock != NULL) {
        lg->unlock(lg->lock_ctx);
    }
    return rc;
}
