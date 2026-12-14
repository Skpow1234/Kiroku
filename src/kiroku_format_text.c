/*
 * Plain text formatter. One record is one line:
 *
 *   2026-12-14T06:34:00.123Z INFO  "connected" peer=10.0.0.1 ms=12 note="two words"
 *
 * The message is always quoted and escaped (so text in it can never look like a field), values are
 * bare only when they use a tiny safe alphabet, otherwise quoted and escaped. Keys are restricted
 * to [A-Za-z0-9_.-]. See docs/contract.md (Decisions) and docs/security.md.
 */
#include "kiroku_internal.h"

#include <string.h>

static const char *const LEVEL_TEXT[] = {"TRACE", "DEBUG", "INFO ", "WARN ", "ERROR", "FATAL"};

static const char *const RESERVED_KEYS[] = {"ts", "level", "msg", "file", "line", "truncated"};

#define KIROKU_PLACEHOLDER_TS "0000-00-00T00:00:00.000Z"

static int validate_fields(const KirokuField *f, size_t n)
{
    size_t i;

    for (i = 0; i < n; i++) {
        if (f[i].key == NULL || f[i].key[0] == '\0') {
            return KIROKU_ERR_ARG;
        }
        switch (f[i].type) {
        case KIROKU_FIELD_STR:
            if (!f[i].v.str.terminated && f[i].v.str.p == NULL && f[i].v.str.n != 0u) {
                return KIROKU_ERR_ARG;
            }
            break;
        case KIROKU_FIELD_HEX:
            if (f[i].v.hex.p == NULL && f[i].v.hex.n != 0u) {
                return KIROKU_ERR_ARG;
            }
            break;
        case KIROKU_FIELD_I64:
        case KIROKU_FIELD_U64:
        case KIROKU_FIELD_F64:
        case KIROKU_FIELD_BOOL:
        case KIROKU_FIELD_ERR:
            break;
        default:
            return KIROKU_ERR_ARG;
        }
    }
    return KIROKU_OK;
}

/* ' ' + sanitized key + '=' ; reserved keys get the prefix "f_". */
static void put_key(KirokuWriter *w, const char *key)
{
    char k[KIROKU_MAX_KEY_LEN];
    size_t n = 0;
    size_t i;

    while (n < sizeof k && key[n] != '\0') {
        unsigned char c = (unsigned char)key[n];
        int ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                 c == '_' || c == '.' || c == '-';
        k[n] = ok ? (char)c : '_';
        n++;
    }
    kiroku_w_putc(w, ' ');
    for (i = 0; i < sizeof RESERVED_KEYS / sizeof RESERVED_KEYS[0]; i++) {
        if (strlen(RESERVED_KEYS[i]) == n && memcmp(RESERVED_KEYS[i], k, n) == 0) {
            kiroku_w_put(w, "f_", 2);
            break;
        }
    }
    kiroku_w_put(w, k, n);
    kiroku_w_putc(w, '=');
}

/* Strings: bare when safe, else quoted; also used for the message (always quoted). */
static void put_quoted(KirokuWriter *w, const char *p, size_t n, int terminated)
{
    kiroku_w_putc(w, '"');
    kiroku_w_checkpoint(w, 1);
    kiroku_esc_body(w, p, n, terminated);
    kiroku_w_putc(w, '"');
    kiroku_w_checkpoint(w, 0);
}

static void put_string_value(KirokuWriter *w, const KirokuField *f)
{
    const char *p = f->v.str.p;
    size_t n = f->v.str.n;
    int term = f->v.str.terminated;

    if (p == NULL) {
        if (term) {
            kiroku_w_puts(w, "(null)");
            kiroku_w_checkpoint(w, 0);
            return;
        }
        p = "";
        n = 0;
    }
    if (kiroku_esc_is_bare(p, n, term, w->limit)) {
        kiroku_esc_bare(w, p, n, term);
    } else {
        put_quoted(w, p, n, term);
    }
}

static void put_field(KirokuWriter *w, const KirokuField *f)
{
    char num[KIROKU_NUM_BUF];
    size_t nn = 0;

    put_key(w, f->key);
    switch (f->type) {
    case KIROKU_FIELD_STR:
        put_string_value(w, f);
        return;
    case KIROKU_FIELD_I64:
    case KIROKU_FIELD_ERR:
        nn = kiroku_fmt_i64(num, f->v.i);
        break;
    case KIROKU_FIELD_U64:
        nn = kiroku_fmt_u64(num, f->v.u);
        break;
    case KIROKU_FIELD_F64:
        nn = kiroku_fmt_f64(num, f->v.f);
        break;
    case KIROKU_FIELD_BOOL:
        kiroku_w_puts(w, f->v.b ? "true" : "false");
        kiroku_w_checkpoint(w, 0);
        return;
    case KIROKU_FIELD_HEX: {
        const unsigned char *b = (const unsigned char *)f->v.hex.p;
        size_t i;
        if (f->v.hex.n == 0u) {
            kiroku_w_put(w, "\"\"", 2);
            kiroku_w_checkpoint(w, 0);
            return;
        }
        for (i = 0; i < f->v.hex.n && !w->overflow; i++) {
            char h[2];
            h[0] = "0123456789abcdef"[b[i] >> 4];
            h[1] = "0123456789abcdef"[b[i] & 0xFu];
            kiroku_w_put(w, h, 2);
            kiroku_w_checkpoint(w, 0);
        }
        return;
    }
    default:
        return; /* validated before; unreachable */
    }
    /* Numbers are atomic: a number is either complete or the whole field is dropped. */
    kiroku_w_put(w, num, nn);
    kiroku_w_checkpoint(w, 0);
}

static int text_format(const KirokuRecord *r, char *buf, size_t buf_size, size_t *out_len)
{
    KirokuWriter w;
    char ts[KIROKU_TIME_BUF_SIZE];
    size_t i;
    int tl;

    if (r == NULL || buf == NULL || out_len == NULL || buf_size < KIROKU_MIN_BUF_SIZE ||
        r->msg == NULL || (int)r->level < (int)KIROKU_LEVEL_TRACE ||
        (int)r->level >= (int)KIROKU_LEVEL_OFF || r->nfields > KIROKU_MAX_FIELDS ||
        (r->nfields > 0u && r->fields == NULL)) {
        return KIROKU_ERR_ARG;
    }
    if (validate_fields(r->fields, r->nfields) != KIROKU_OK) {
        return KIROKU_ERR_ARG;
    }

    kiroku_w_init(&w, buf, buf_size);
    tl = kiroku_time_rfc3339(&r->time, ts, sizeof ts);
    if (tl > 0) {
        kiroku_w_put(&w, ts, (size_t)tl);
    } else {
        /* An invalid time from a broken clock still yields a record, with an obvious marker. */
        kiroku_w_puts(&w, KIROKU_PLACEHOLDER_TS);
    }
    kiroku_w_putc(&w, ' ');
    kiroku_w_puts(&w, LEVEL_TEXT[(int)r->level]);
    kiroku_w_checkpoint(&w, 0);

    kiroku_w_putc(&w, ' ');
    put_quoted(&w, r->msg, 0, 1);

    for (i = 0; i < r->nfields && !w.overflow; i++) {
        put_field(&w, &r->fields[i]);
    }
    *out_len = kiroku_w_finish(&w);
    return KIROKU_OK;
}

const KirokuFormatter kiroku_format_text = {"text", text_format};
