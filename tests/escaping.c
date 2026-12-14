/* unit: escaping of messages, keys and values (newlines, control bytes, ANSI escapes, UTF-8). */
#include "record_check.h"
#include "test_util.h"

#include <stdlib.h>

static KtFx g_f;

/* Logs msg with one counted string field "v" and returns the record. */
static const char *rec_bytes(const char *msg, const char *bytes, size_t n)
{
    KirokuField f = kiroku_strn("v", bytes, n);

    kt_fx_init(&g_f, KIROKU_LEVEL_TRACE, NULL, 0);
    kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, msg, &f, 1);
    return g_f.cap.last;
}

#define REC(literal) rec_bytes("m", literal, sizeof(literal) - 1u)
#define PFX KT_TS0 " INFO  \"m\" v="

static int lines_in(const char *s)
{
    int n = 0;

    for (; *s; s++) {
        n += *s == '\n';
    }
    return n;
}

static void newline_and_carriage_return_in_a_value(void)
{
    KT_CHECK_STR(REC("a\nb"), PFX "\"a\\nb\"\n");
    KT_CHECK_STR(REC("a\rb"), PFX "\"a\\rb\"\n");
    KT_CHECK_STR(REC("a\r\nb"), PFX "\"a\\r\\nb\"\n");
    KT_CHECK_STR(REC("\n"), PFX "\"\\n\"\n");
}

static void forged_record_in_a_value_stays_one_line(void)
{
    const char *r = REC("x\n2026-12-14T00:00:00.000Z FATAL \"forged\" admin=true");

    KT_CHECK_INT(lines_in(r), 1);
    KT_CHECK_STR(r, PFX "\"x\\n2026-12-14T00:00:00.000Z FATAL \\\"forged\\\" admin=true\"\n");
}

static void forged_record_in_the_message_stays_one_line(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    kiroku_log(&f.lg, KIROKU_LEVEL_INFO, NULL, 0, "hi\n" KT_TS0 " FATAL \"forged\"", NULL, 0);
    KT_CHECK_INT(lines_in(f.cap.last), 1);
    KT_CHECK_STR(f.cap.last, KT_TS0 " INFO  \"hi\\n" KT_TS0 " FATAL \\\"forged\\\"\"\n");
}

static void quote_injection_cannot_add_fields(void)
{
    KT_CHECK_STR(REC("x\" evil=\"1"), PFX "\"x\\\" evil=\\\"1\"\n");
    KT_CHECK_STR(REC("back\\slash"), PFX "\"back\\\\slash\"\n");
    KT_CHECK_STR(REC("end\\"), PFX "\"end\\\\\"\n");
}

static void escape_character_and_ansi_sequences(void)
{
    KT_CHECK_STR(REC("\x1b"), PFX "\"\\x1b\"\n");
    KT_CHECK_STR(REC("\x1b[31mred\x1b[0m"), PFX "\"\\x1b[31mred\\x1b[0m\"\n");
    KT_CHECK_STR(REC("\x1b]0;title\x07"), PFX "\"\\x1b]0;title\\x07\"\n");
    KT_CHECK(strchr(REC("\x1b[2J\x1b[H"), '\x1b') == NULL);
}

static void escape_character_in_the_message(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    kiroku_log(&f.lg, KIROKU_LEVEL_INFO, NULL, 0, "\x1b[31mred", NULL, 0);
    KT_CHECK_STR(f.cap.last, KT_TS0 " INFO  \"\\x1b[31mred\"\n");
}

static void other_control_bytes_and_delete(void)
{
    KT_CHECK_STR(REC("\x01"), PFX "\"\\x01\"\n");
    KT_CHECK_STR(REC("\x07\x08"), PFX "\"\\x07\\x08\"\n");
    KT_CHECK_STR(REC("\x0b\x0c"), PFX "\"\\x0b\\x0c\"\n");
    KT_CHECK_STR(REC("\x1f"), PFX "\"\\x1f\"\n");
    KT_CHECK_STR(REC("\x7f"), PFX "\"\\x7f\"\n");
    KT_CHECK_STR(REC("a\tb"), PFX "\"a\\tb\"\n");
}

static void nul_bytes_in_counted_values(void)
{
    KT_CHECK_STR(REC("\0"), PFX "\"\\x00\"\n");
    KT_CHECK_STR(REC("a\0\0b"), PFX "\"a\\x00\\x00b\"\n");
}

static void invalid_utf8_is_escaped_byte_by_byte(void)
{
    KT_CHECK_STR(REC("\x80"), PFX "\"\\x80\"\n");                  /* stray continuation */
    KT_CHECK_STR(REC("\xff"), PFX "\"\\xff\"\n");
    KT_CHECK_STR(REC("\xc0\xaf"), PFX "\"\\xc0\\xaf\"\n");         /* overlong '/' */
    KT_CHECK_STR(REC("\xe0\x80\x80"), PFX "\"\\xe0\\x80\\x80\"\n"); /* overlong */
    KT_CHECK_STR(REC("\xed\xa0\x80"), PFX "\"\\xed\\xa0\\x80\"\n"); /* surrogate */
    KT_CHECK_STR(REC("\xf4\x90\x80\x80"), PFX "\"\\xf4\\x90\\x80\\x80\"\n"); /* > U+10FFFF */
    KT_CHECK_STR(REC("\xf5\x80\x80\x80"), PFX "\"\\xf5\\x80\\x80\\x80\"\n");
}

static void truncated_utf8_sequences_at_the_end(void)
{
    KT_CHECK_STR(REC("ok\xe2\x82"), PFX "\"ok\\xe2\\x82\"\n");
    KT_CHECK_STR(REC("\xf0\x9f\x98"), PFX "\"\\xf0\\x9f\\x98\"\n");
    KT_CHECK_STR(REC("\xc3"), PFX "\"\\xc3\"\n");
    KT_CHECK_STR(REC("\xc3\x28"), PFX "\"\\xc3(\"\n"); /* bad continuation: '(' stays */
}

static void terminated_strings_stop_at_the_nul_even_inside_a_sequence(void)
{
    static const char raw[] = {(char)0xe2, (char)0x82, 0, (char)0xac, 0}; /* euro sign split by NUL */
    KirokuField f = kiroku_str("v", raw);

    kt_fx_init(&g_f, KIROKU_LEVEL_TRACE, NULL, 0);
    kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "m", &f, 1);
    KT_CHECK_STR(g_f.cap.last, PFX "\"\\xe2\\x82\"\n");
}

static void c1_controls_and_unicode_line_and_bidi_controls_are_escaped(void)
{
    KT_CHECK_STR(REC("\xc2\x85"), PFX "\"\\xc2\\x85\"\n");           /* NEL */
    KT_CHECK_STR(REC("\xc2\x9b"), PFX "\"\\xc2\\x9b\"\n");           /* CSI as one code point */
    KT_CHECK_STR(REC("\xe2\x80\xa8"), PFX "\"\\xe2\\x80\\xa8\"\n");  /* line separator */
    KT_CHECK_STR(REC("\xe2\x80\xae"), PFX "\"\\xe2\\x80\\xae\"\n");  /* right-to-left override */
    KT_CHECK_STR(REC("\xe2\x81\xa6"), PFX "\"\\xe2\\x81\\xa6\"\n");  /* left-to-right isolate */
    KT_CHECK_STR(REC("\xef\xbb\xbf"), PFX "\"\\xef\\xbb\\xbf\"\n");  /* byte order mark */
    KT_CHECK_STR(REC("\xc2\xa0"), PFX "\"\xc2\xa0\"\n");             /* NBSP is plain text */
}

static void control_bytes_in_keys_become_underscores(void)
{
    KtFx f;
    KirokuField fl[2];

    fl[0] = kiroku_i64("a\nb", 1);
    fl[1] = kiroku_i64("\x1b[31m", 2);
    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    kiroku_log(&f.lg, KIROKU_LEVEL_INFO, NULL, 0, "m", fl, 2);
    KT_CHECK_STR(f.cap.last, KT_TS0 " INFO  \"m\" a_b=1 __31m=2\n");
    KT_CHECK_INT(lines_in(f.cap.last), 1);
}

static void every_single_byte_value_gives_a_clean_record(void)
{
    int b;

    for (b = 0; b < 256; b++) {
        char c = (char)b;
        const char *r = rec_bytes("m", &c, 1);
        int v = kt_record_violation(r, strlen(r), KIROKU_STACK_BUF_SIZE);
        if (v != 0) {
            fprintf(stderr, "  byte 0x%02x: violation %d\n", b, v);
            KT_CHECK_INT(v, 0);
        }
    }
}

static void every_two_byte_combination_gives_a_clean_record(void)
{
    int a;
    int b;
    long bad = 0;

    for (a = 0; a < 256; a++) {
        for (b = 0; b < 256; b++) {
            char pair[2];
            const char *r;
            pair[0] = (char)a;
            pair[1] = (char)b;
            r = rec_bytes("m", pair, 2);
            if (kt_record_violation(r, strlen(r), KIROKU_STACK_BUF_SIZE) != 0) {
                bad++;
            }
        }
    }
    KT_CHECK_INT(bad, 0);
}

static void exact_sized_heap_copies_are_never_overrun(void)
{
    /* Run under AddressSanitizer in the verification recipe: any read past n bytes is caught. */
    static const unsigned char seqs[][4] = {
        {0xe2, 0x82, 0xac, 0}, {0xf0, 0x9f, 0x98, 0x80}, {0xc3, 0xa9, 0, 0}, {0xe2, 0x82, 0, 0},
        {0xf0, 0x9f, 0x98, 0}, {0xed, 0xa0, 0x80, 0},   {0xf4, 0x8f, 0xbf, 0xbf}};
    size_t i;
    size_t n;

    for (i = 0; i < sizeof seqs / sizeof seqs[0]; i++) {
        for (n = 0; n <= 4; n++) {
            char *copy = (char *)malloc(n == 0 ? 1 : n);
            const char *r;
            KT_CHECK(copy != NULL);
            if (copy == NULL) {
                return;
            }
            memcpy(copy, seqs[i], n);
            r = rec_bytes("m", copy, n);
            KT_CHECK_INT(kt_record_violation(r, strlen(r), KIROKU_STACK_BUF_SIZE), 0);
            free(copy);
        }
    }
}

int main(void)
{
    static const KtCase cases[] = {
        KT_CASE(newline_and_carriage_return_in_a_value),
        KT_CASE(forged_record_in_a_value_stays_one_line),
        KT_CASE(forged_record_in_the_message_stays_one_line),
        KT_CASE(quote_injection_cannot_add_fields),
        KT_CASE(escape_character_and_ansi_sequences),
        KT_CASE(escape_character_in_the_message),
        KT_CASE(other_control_bytes_and_delete),
        KT_CASE(nul_bytes_in_counted_values),
        KT_CASE(invalid_utf8_is_escaped_byte_by_byte),
        KT_CASE(truncated_utf8_sequences_at_the_end),
        KT_CASE(terminated_strings_stop_at_the_nul_even_inside_a_sequence),
        KT_CASE(c1_controls_and_unicode_line_and_bidi_controls_are_escaped),
        KT_CASE(control_bytes_in_keys_become_underscores),
        KT_CASE(every_single_byte_value_gives_a_clean_record),
        KT_CASE(every_two_byte_combination_gives_a_clean_record),
        KT_CASE(exact_sized_heap_copies_are_never_overrun),
    };
    return kt_run("escaping", cases, sizeof cases / sizeof cases[0]);
}
