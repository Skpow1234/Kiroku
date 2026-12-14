/* Invariants every record produced by the text formatter must satisfy, whatever the input. Shared
 * by the hostile-input unit tests and the fuzz harness. */
#ifndef KIROKU_RECORD_CHECK_H
#define KIROKU_RECORD_CHECK_H

#include <stddef.h>

/* Returns 0 when `rec` (len bytes, followed by a NUL) is a well-formed single-line record that fits a
 * buffer of buf_size bytes; otherwise a non-zero code naming the violated rule. */
static inline int kt_record_violation(const char *rec, size_t len, size_t buf_size)
{
    const unsigned char *p = (const unsigned char *)rec;
    size_t i = 0;

    if (len == 0u || len >= buf_size) {
        return 1; /* empty, or does not leave room for the NUL inside the buffer */
    }
    if (p[len - 1u] != '\n' || p[len] != 0u) {
        return 2; /* not newline terminated / not NUL terminated */
    }
    while (i + 1u < len) { /* everything before the final newline */
        unsigned b = p[i];
        if (b < 0x20u || b == 0x7Fu) {
            return 3; /* control byte, including a second newline or ESC */
        }
        if (b < 0x80u) {
            i++;
            continue;
        }
        {
            size_t k;
            size_t n;
            unsigned long cp;
            if (b >= 0xC2u && b <= 0xDFu) {
                n = 2;
                cp = b & 0x1Fu;
            } else if (b >= 0xE0u && b <= 0xEFu) {
                n = 3;
                cp = b & 0x0Fu;
            } else if (b >= 0xF0u && b <= 0xF4u) {
                n = 4;
                cp = b & 0x07u;
            } else {
                return 4; /* invalid lead byte */
            }
            if (i + n >= len) {
                return 5; /* truncated sequence */
            }
            for (k = 1; k < n; k++) {
                if ((p[i + k] & 0xC0u) != 0x80u) {
                    return 5;
                }
                cp = (cp << 6) | (p[i + k] & 0x3Fu);
            }
            if ((n == 2 && cp < 0x80ul) || (n == 3 && cp < 0x800ul) || (n == 4 && cp < 0x10000ul) ||
                cp > 0x10FFFFul || (cp >= 0xD800ul && cp <= 0xDFFFul)) {
                return 6; /* overlong, out of range or surrogate */
            }
            if ((cp >= 0x80ul && cp <= 0x9Ful) || (cp >= 0x200Bul && cp <= 0x200Ful) ||
                (cp >= 0x2028ul && cp <= 0x202Eul) || (cp >= 0x2066ul && cp <= 0x2069ul) ||
                cp == 0xFEFFul) {
                return 7; /* C1 control / bidi / line separator survived unescaped */
            }
            i += n;
        }
    }
    return 0;
}

#endif /* KIROKU_RECORD_CHECK_H */
