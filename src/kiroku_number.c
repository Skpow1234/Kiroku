#include "kiroku_internal.h"

#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

size_t kiroku_fmt_u64(char *out, uint64_t v)
{
    char tmp[24];
    size_t n = 0;
    size_t i;

    do {
        tmp[n++] = (char)('0' + (int)(v % 10u));
        v /= 10u;
    } while (v != 0u);
    for (i = 0; i < n; i++) {
        out[i] = tmp[n - 1 - i];
    }
    return n;
}

size_t kiroku_fmt_i64(char *out, int64_t v)
{
    if (v < 0) {
        /* Unsigned negation is well defined, also for INT64_MIN. */
        uint64_t u = (uint64_t)0 - (uint64_t)v;
        out[0] = '-';
        return 1u + kiroku_fmt_u64(out + 1, u);
    }
    return kiroku_fmt_u64(out, (uint64_t)v);
}

static size_t put_lit(char *out, const char *s)
{
    size_t n = strlen(s);
    memcpy(out, s, n);
    return n;
}

size_t kiroku_fmt_f64(char *out, double v)
{
    char tmp[64];
    char dig[24];
    size_t nd;
    size_t epos;
    size_t o = 0;
    size_t i;
    int prec;
    int neg;
    long e10;

    if (v != v) {
        return put_lit(out, "nan");
    }
    if (v > DBL_MAX) {
        return put_lit(out, "inf");
    }
    if (v < -DBL_MAX) {
        return put_lit(out, "-inf");
    }

    /* Shortest precision whose "%e" text parses back to v. Both calls use the same locale, so the
     * decimal point is consistent; the digits are then re-assembled without it. */
    prec = 0;
    for (;;) {
        int n = snprintf(tmp, sizeof tmp, "%.*e", prec, v);
        if (n <= 0 || (size_t)n >= sizeof tmp) {
            return put_lit(out, "0"); /* cannot happen for a finite double */
        }
        if (prec >= 16 || strtod(tmp, NULL) == v) {
            epos = (size_t)n;
            while (epos > 0 && tmp[epos - 1] != 'e') {
                epos--;
            }
            if (epos == 0) {
                return put_lit(out, "0");
            }
            epos--; /* index of the 'e' */
            break;
        }
        prec++;
    }

    neg = tmp[0] == '-';
    dig[0] = tmp[neg ? 1 : 0];
    nd = 1;
    for (i = 0; i < (size_t)prec; i++) {
        dig[nd++] = tmp[epos - (size_t)prec + i];
    }
    e10 = strtol(tmp + epos + 1, NULL, 10);
    while (nd > 1 && dig[nd - 1] == '0') {
        nd--;
    }

    if (neg) {
        out[o++] = '-';
    }
    if (dig[0] == '0') {
        out[o++] = '0';
        return o;
    }
    if (e10 >= -5 && e10 <= 16) {
        if (e10 >= 0) {
            size_t ip = (size_t)e10 + 1u;
            for (i = 0; i < ip; i++) {
                out[o++] = i < nd ? dig[i] : '0';
            }
            if (nd > ip) {
                out[o++] = '.';
                for (i = ip; i < nd; i++) {
                    out[o++] = dig[i];
                }
            }
        } else {
            size_t zeros = (size_t)(-e10 - 1);
            out[o++] = '0';
            out[o++] = '.';
            for (i = 0; i < zeros; i++) {
                out[o++] = '0';
            }
            for (i = 0; i < nd; i++) {
                out[o++] = dig[i];
            }
        }
    } else {
        out[o++] = dig[0];
        if (nd > 1) {
            out[o++] = '.';
            for (i = 1; i < nd; i++) {
                out[o++] = dig[i];
            }
        }
        out[o++] = 'e';
        out[o++] = e10 < 0 ? '-' : '+';
        o += kiroku_fmt_u64(out + o, (uint64_t)(e10 < 0 ? -e10 : e10));
    }
    return o;
}
