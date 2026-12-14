#include "kiroku_internal.h"

#include <time.h>

KirokuTime kiroku_clock_utc(void *ctx)
{
    KirokuTime t;
    struct timespec ts;

    (void)ctx;
    t.unix_sec = 0;
    t.nsec = 0;
    t.utc_offset_sec = 0;
    if (timespec_get(&ts, TIME_UTC) == TIME_UTC) {
        t.unix_sec = (int64_t)ts.tv_sec;
        if (ts.tv_nsec >= 0 && ts.tv_nsec < 1000000000L) {
            t.nsec = (uint32_t)ts.tv_nsec;
        }
    }
    return t;
}

/* 0000-01-01T00:00:00Z and 9999-12-31T23:59:59Z as Unix seconds (proleptic Gregorian calendar). */
#define KIROKU_MIN_LOCAL (-62167219200LL)
#define KIROKU_MAX_LOCAL (253402300799LL)

/* Days since 1970-01-01 to a civil date (integer-only civil calendar algorithm, valid for the whole range). */
static void civil_from_days(int64_t z, int64_t *y, unsigned *m, unsigned *d)
{
    int64_t era;
    unsigned doe;
    unsigned yoe;
    unsigned doy;
    unsigned mp;

    z += 719468;
    era = (z >= 0 ? z : z - 146096) / 146097;
    doe = (unsigned)(z - era * 146097);
    yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
    doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
    mp = (5u * doy + 2u) / 153u;
    *d = doy - (153u * mp + 2u) / 5u + 1u;
    *m = mp < 10u ? mp + 3u : mp - 9u;
    *y = (int64_t)yoe + era * 400 + (*m <= 2u ? 1 : 0);
}

static char *put2(char *o, unsigned v)
{
    *o++ = (char)('0' + (v / 10u) % 10u);
    *o++ = (char)('0' + v % 10u);
    return o;
}

int kiroku_time_rfc3339(const KirokuTime *t, char *out, size_t out_size)
{
    int64_t local;
    int64_t days;
    int64_t sod;
    int64_t year;
    unsigned month;
    unsigned day;
    unsigned ms;
    int32_t off;
    char *o = out;

    if (t == NULL || out == NULL || out_size < KIROKU_TIME_BUF_SIZE) {
        return KIROKU_ERR_ARG;
    }
    off = t->utc_offset_sec;
    if (t->nsec >= 1000000000u || off % 60 != 0 || off > 86340 || off < -86340) {
        return KIROKU_ERR_ARG;
    }
    /* Range check before the addition, so it cannot overflow. */
    if (t->unix_sec < KIROKU_MIN_LOCAL - 86400 || t->unix_sec > KIROKU_MAX_LOCAL + 86400) {
        return KIROKU_ERR_ARG;
    }
    local = t->unix_sec + off;
    if (local < KIROKU_MIN_LOCAL || local > KIROKU_MAX_LOCAL) {
        return KIROKU_ERR_ARG;
    }

    days = local / 86400;
    sod = local % 86400;
    if (sod < 0) {
        sod += 86400;
        days -= 1;
    }
    civil_from_days(days, &year, &month, &day);
    ms = t->nsec / 1000000u;

    o = put2(o, (unsigned)(year / 100));
    o = put2(o, (unsigned)(year % 100));
    *o++ = '-';
    o = put2(o, month);
    *o++ = '-';
    o = put2(o, day);
    *o++ = 'T';
    o = put2(o, (unsigned)(sod / 3600));
    *o++ = ':';
    o = put2(o, (unsigned)((sod / 60) % 60));
    *o++ = ':';
    o = put2(o, (unsigned)(sod % 60));
    *o++ = '.';
    *o++ = (char)('0' + (ms / 100u) % 10u);
    o = put2(o, ms % 100u);
    if (off == 0) {
        *o++ = 'Z';
    } else {
        unsigned a = (unsigned)(off < 0 ? -off : off);
        *o++ = off < 0 ? '-' : '+';
        o = put2(o, a / 3600u);
        *o++ = ':';
        o = put2(o, (a / 60u) % 60u);
    }
    *o = '\0';
    return (int)(o - out);
}
