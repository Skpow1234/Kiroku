#include "kiroku_internal.h"

#include <string.h>

/* ---------------------------------------------------------------------------
 * Bounded writer
 * ------------------------------------------------------------------------ */

void kiroku_w_init(KirokuWriter *w, char *buf, size_t buf_size)
{
    w->buf = buf;
    w->limit = buf_size - 2u; /* callers guarantee buf_size >= KIROKU_MIN_BUF_SIZE */
    w->len = 0;
    w->overflow = 0;
    w->safe_len = 0;
    w->safe_close = 0;
}

void kiroku_w_put(KirokuWriter *w, const char *s, size_t n)
{
    if (w->overflow) {
        return;
    }
    if (n > w->limit - w->len) {
        w->overflow = 1;
        return;
    }
    memcpy(w->buf + w->len, s, n);
    w->len += n;
}

void kiroku_w_puts(KirokuWriter *w, const char *s)
{
    kiroku_w_put(w, s, strlen(s));
}

void kiroku_w_putc(KirokuWriter *w, char c)
{
    kiroku_w_put(w, &c, 1);
}

void kiroku_w_checkpoint(KirokuWriter *w, int in_quote)
{
    size_t need = in_quote ? 1u : 0u;

    if (w->overflow) {
        return;
    }
    /* The position is only safe while the closing quote and the marker still fit. */
    if (w->len + need + KIROKU_TRUNC_MARK_LEN <= w->limit) {
        w->safe_len = w->len;
        w->safe_close = need;
    }
}

size_t kiroku_w_finish(KirokuWriter *w)
{
    if (w->overflow) {
        w->len = w->safe_len;
        if (w->safe_close) {
            w->buf[w->len++] = '"';
        }
        memcpy(w->buf + w->len, KIROKU_TRUNC_MARK, KIROKU_TRUNC_MARK_LEN);
        w->len += KIROKU_TRUNC_MARK_LEN;
    }
    /* len <= limit = buf_size - 2 here, so the newline and the NUL both fit. */
    w->buf[w->len++] = '\n';
    w->buf[w->len] = '\0';
    return w->len;
}

/* ---------------------------------------------------------------------------
 * UTF-8 and escaping
 * ------------------------------------------------------------------------ */

static const char HEXDIGITS[] = "0123456789abcdef";

/* Can the byte at index i be read? NUL-terminated strings end at the NUL, counted ones at n. */
static int can_read(const unsigned char *p, size_t i, size_t n, int terminated)
{
    return terminated ? (p[i] != 0u) : (i < n);
}

/* Length (2..4) of the strictly valid UTF-8 sequence starting at p[0] (p[0] >= 0x80), or 0 when
 * it is invalid: stray continuation, overlong form, surrogate, above U+10FFFF, truncated. Sets
 * *risky for code points that must not reach a terminal or a viewer unescaped. */
static size_t utf8_seq(const unsigned char *p, size_t n, int terminated, int *risky)
{
    unsigned b0 = p[0];
    size_t len;
    unsigned lo = 0x80u;
    unsigned hi = 0xBFu;
    unsigned long cp;
    size_t k;

    *risky = 0;
    if (b0 >= 0xC2u && b0 <= 0xDFu) {
        len = 2;
    } else if (b0 >= 0xE0u && b0 <= 0xEFu) {
        len = 3;
        if (b0 == 0xE0u) {
            lo = 0xA0u;
        } else if (b0 == 0xEDu) {
            hi = 0x9Fu;
        }
    } else if (b0 >= 0xF0u && b0 <= 0xF4u) {
        len = 4;
        if (b0 == 0xF0u) {
            lo = 0x90u;
        } else if (b0 == 0xF4u) {
            hi = 0x8Fu;
        }
    } else {
        return 0;
    }

    cp = b0 & (len == 2 ? 0x1Fu : (len == 3 ? 0x0Fu : 0x07u));
    for (k = 1; k < len; k++) {
        unsigned b;
        if (!can_read(p, k, n, terminated)) {
            return 0;
        }
        b = p[k];
        if (b < (k == 1 ? lo : 0x80u) || b > (k == 1 ? hi : 0xBFu)) {
            return 0;
        }
        cp = (cp << 6) | (b & 0x3Fu);
    }

    if ((cp >= 0x80ul && cp <= 0x9Ful) ||                    /* C1 controls */
        (cp >= 0x200Bul && cp <= 0x200Ful) ||                /* zero width, LRM, RLM */
        (cp >= 0x2028ul && cp <= 0x202Eul) ||                /* line / paragraph, bidi embeddings */
        (cp >= 0x2066ul && cp <= 0x2069ul) || cp == 0xFEFFul /* bidi isolates, BOM */) {
        *risky = 1;
    }
    return len;
}

static void put_hex_byte(char *out, unsigned b)
{
    out[0] = '\\';
    out[1] = 'x';
    out[2] = HEXDIGITS[(b >> 4) & 0xFu];
    out[3] = HEXDIGITS[b & 0xFu];
}

void kiroku_esc_body(KirokuWriter *w, const char *s, size_t n, int terminated)
{
    const unsigned char *p = (const unsigned char *)s;
    size_t i = 0;

    while (!w->overflow && can_read(p, i, n, terminated)) {
        unsigned b = p[i];
        char tmp[16];
        size_t tn = 0;
        size_t adv = 1;

        if (b >= 0x20u && b < 0x7Fu) {
            if (b == '"' || b == '\\') {
                tmp[tn++] = '\\';
            }
            tmp[tn++] = (char)b;
        } else if (b < 0x80u) { /* control byte or DEL */
            if (b == '\n') {
                tmp[tn++] = '\\';
                tmp[tn++] = 'n';
            } else if (b == '\r') {
                tmp[tn++] = '\\';
                tmp[tn++] = 'r';
            } else if (b == '\t') {
                tmp[tn++] = '\\';
                tmp[tn++] = 't';
            } else {
                put_hex_byte(tmp, b);
                tn = 4;
            }
        } else {
            int risky = 0;
            size_t len = utf8_seq(p + i, n - i, terminated, &risky);
            if (len == 0u) { /* invalid byte: escape just this one */
                put_hex_byte(tmp, b);
                tn = 4;
            } else if (risky) {
                size_t k;
                for (k = 0; k < len; k++) {
                    put_hex_byte(tmp + 4u * k, p[i + k]);
                }
                tn = 4u * len;
                adv = len;
            } else {
                memcpy(tmp, p + i, len);
                tn = len;
                adv = len;
            }
        }
        kiroku_w_put(w, tmp, tn);
        i += adv;
        kiroku_w_checkpoint(w, 1);
    }
}

static int is_bare_char(unsigned c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
           c == '.' || c == ':' || c == '/' || c == '@' || c == '%' || c == '+' || c == ',' ||
           c == '-';
}

int kiroku_esc_is_bare(const char *s, size_t n, int terminated, size_t cap)
{
    const unsigned char *p = (const unsigned char *)s;
    size_t i = 0;

    while (can_read(p, i, n, terminated)) {
        if (i >= cap) {
            break;
        }
        if (!is_bare_char(p[i])) {
            return 0;
        }
        i++;
    }
    return i > 0u;
}

void kiroku_esc_bare(KirokuWriter *w, const char *s, size_t n, int terminated)
{
    const unsigned char *p = (const unsigned char *)s;
    size_t i = 0;

    while (!w->overflow && can_read(p, i, n, terminated)) {
        if (!is_bare_char(p[i])) { /* defensive: is_bare only looked at a prefix */
            w->overflow = 1;
            return;
        }
        kiroku_w_putc(w, (char)p[i]);
        i++;
        kiroku_w_checkpoint(w, 0);
    }
}
