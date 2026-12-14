/* unit: plain text formatter layout (golden lines with a fixed clock). */
#include "test_util.h"

/* Logs one INFO record with the given fields and returns the captured line. */
static const char *line(KtFx *f, const char *msg, const KirokuField *fields, size_t n)
{
    f->cap.last[0] = '\0';
    kiroku_log(&f->lg, KIROKU_LEVEL_INFO, __FILE__, __LINE__, msg, fields, n);
    return f->cap.last;
}

static void minimal_record_layout(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_STR(line(&f, "hello", NULL, 0), KT_TS0 " INFO  \"hello\"\n");
}

static void empty_message(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_STR(line(&f, "", NULL, 0), KT_TS0 " INFO  \"\"\n");
}

static void message_quotes_and_backslashes_are_escaped(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_STR(line(&f, "say \"hi\" \\ bye", NULL, 0), KT_TS0 " INFO  \"say \\\"hi\\\" \\\\ bye\"\n");
}

static void message_text_cannot_look_like_a_field(void)
{
    KtFx f;
    KirokuField fl = kiroku_str("real", "1");

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_STR(line(&f, "ok user=admin level=FATAL", &fl, 1),
                 KT_TS0 " INFO  \"ok user=admin level=FATAL\" real=1\n");
}

static void fields_keep_the_call_order(void)
{
    KtFx f;
    KirokuField fl[3];

    fl[0] = kiroku_str("zeta", "z");
    fl[1] = kiroku_str("alpha", "a");
    fl[2] = kiroku_str("mid", "m");
    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_STR(line(&f, "o", fl, 3), KT_TS0 " INFO  \"o\" zeta=z alpha=a mid=m\n");
}

static void values_are_bare_only_when_safe(void)
{
    KtFx f;
    KirokuField fl[7];

    fl[0] = kiroku_str("a", "bob");
    fl[1] = kiroku_str("b", "two words");
    fl[2] = kiroku_str("c", "/etc/app.conf");
    fl[3] = kiroku_str("d", "");
    fl[4] = kiroku_str("e", "x=y");
    fl[5] = kiroku_str("f", "10.0.0.1:80");
    fl[6] = kiroku_str("g", "50%");
    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_STR(line(&f, "v", fl, 7),
                 KT_TS0 " INFO  \"v\" a=bob b=\"two words\" c=/etc/app.conf d=\"\" e=\"x=y\" "
                        "f=10.0.0.1:80 g=50%\n");
}

static void keys_are_sanitized(void)
{
    KtFx f;
    KirokuField fl[4];

    fl[0] = kiroku_str("my key", "1");
    fl[1] = kiroku_str("a=b", "2");
    fl[2] = kiroku_str("quote\"", "3");
    fl[3] = kiroku_str("na\xc3\xafve", "4"); /* two bytes outside the safe set -> two '_' */
    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_STR(line(&f, "k", fl, 4), KT_TS0 " INFO  \"k\" my_key=1 a_b=2 quote_=3 na__ve=4\n");
}

static void safe_key_characters_are_kept(void)
{
    KtFx f;
    KirokuField fl = kiroku_i64("Http.status-code_2", 200);

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_STR(line(&f, "k", &fl, 1), KT_TS0 " INFO  \"k\" Http.status-code_2=200\n");
}

static void overlong_keys_are_cut(void)
{
    KtFx f;
    KirokuField fl = kiroku_i64("0123456789012345678901234567890123456789", 1);

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_STR(line(&f, "k", &fl, 1), KT_TS0 " INFO  \"k\" 01234567890123456789012345678901=1\n");
}

static void reserved_keys_get_a_prefix(void)
{
    KtFx f;
    KirokuField fl[7];

    fl[0] = kiroku_str("ts", "1");
    fl[1] = kiroku_str("level", "2");
    fl[2] = kiroku_str("msg", "3");
    fl[3] = kiroku_str("file", "4");
    fl[4] = kiroku_str("line", "5");
    fl[5] = kiroku_str("truncated", "6");
    fl[6] = kiroku_str("Level", "7"); /* case-sensitive: not reserved */
    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_STR(line(&f, "r", fl, 7),
                 KT_TS0 " INFO  \"r\" f_ts=1 f_level=2 f_msg=3 f_file=4 f_line=5 f_truncated=6 "
                        "Level=7\n");
}

static void only_exact_reserved_keys_are_prefixed(void)
{
    KtFx f;
    KirokuField fl[3];

    fl[0] = kiroku_str("ts ", "1");   /* sanitizes to "ts_": not reserved */
    fl[1] = kiroku_str("ts_", "2");
    fl[2] = kiroku_str("msgs", "3");  /* prefix of nothing: only exact matches are reserved */
    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_STR(line(&f, "r", fl, 3), KT_TS0 " INFO  \"r\" ts_=1 ts_=2 msgs=3\n");
}

static void duplicate_keys_are_all_kept(void)
{
    KtFx f;
    KirokuField fl[3];

    fl[0] = kiroku_i64("n", 1);
    fl[1] = kiroku_i64("n", 2);
    fl[2] = kiroku_str("n", "3");
    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_STR(line(&f, "d", fl, 3), KT_TS0 " INFO  \"d\" n=1 n=2 n=3\n");
}

static void zero_one_and_many_fields_through_the_macros(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KIROKU_INFO(&f.lg, "zero", KIROKU_NOFIELDS);
    KT_CHECK_STR(f.cap.last, KT_TS0 " INFO  \"zero\"\n");
    KIROKU_INFO(&f.lg, "one", KIROKU_FIELDS(kiroku_i64("a", 1)));
    KT_CHECK_STR(f.cap.last, KT_TS0 " INFO  \"one\" a=1\n");
    KIROKU_INFO(&f.lg, "three",
                KIROKU_FIELDS(kiroku_i64("a", 1), kiroku_bool("b", 1), kiroku_str("c", "x")));
    KT_CHECK_STR(f.cap.last, KT_TS0 " INFO  \"three\" a=1 b=true c=x\n");
}

static void valid_utf8_passes_through(void)
{
    KtFx f;
    KirokuField fl[2];

    fl[0] = kiroku_str("city", "Zur\xc3\xbcrich");     /* u-umlaut */
    fl[1] = kiroku_str("mark", "\xe2\x9c\x93 done");   /* check mark */
    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_STR(line(&f, "caf\xc3\xa9 \xf0\x9f\x98\x80", fl, 2),
                 KT_TS0 " INFO  \"caf\xc3\xa9 \xf0\x9f\x98\x80\" city=\"Zur\xc3\xbcrich\" "
                        "mark=\"\xe2\x9c\x93 done\"\n");
}

static void one_write_per_record_with_newline_and_nul(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    line(&f, "a", NULL, 0);
    line(&f, "b", NULL, 0);
    KT_CHECK_INT(f.cap.calls, 2);
    KT_CHECK_INT(f.cap.last_len, strlen(f.cap.last));
    KT_CHECK(f.cap.last[f.cap.last_len - 1] == '\n');
    KT_CHECK_INT(f.cap.nul_ok, 1);
}

static void caller_file_and_line_are_not_rendered_yet(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    kiroku_log(&f.lg, KIROKU_LEVEL_INFO, "secret/path.c", 99, "x", NULL, 0);
    KT_CHECK(strstr(f.cap.last, "path.c") == NULL);
    KT_CHECK(strstr(f.cap.last, "99") == NULL);
}

static void null_message_is_rejected_and_nothing_is_written(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_INT(kiroku_log(&f.lg, KIROKU_LEVEL_INFO, NULL, 0, NULL, NULL, 0), KIROKU_ERR_ARG);
    KT_CHECK_INT(f.cap.calls, 0);
}

static void text_formatter_is_the_default_and_is_named(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK(f.lg.format == &kiroku_format_text);
    KT_CHECK_STR(kiroku_format_text.name, "text");
}

int main(void)
{
    static const KtCase cases[] = {
        KT_CASE(minimal_record_layout),
        KT_CASE(empty_message),
        KT_CASE(message_quotes_and_backslashes_are_escaped),
        KT_CASE(message_text_cannot_look_like_a_field),
        KT_CASE(fields_keep_the_call_order),
        KT_CASE(values_are_bare_only_when_safe),
        KT_CASE(keys_are_sanitized),
        KT_CASE(safe_key_characters_are_kept),
        KT_CASE(overlong_keys_are_cut),
        KT_CASE(reserved_keys_get_a_prefix),
        KT_CASE(only_exact_reserved_keys_are_prefixed),
        KT_CASE(duplicate_keys_are_all_kept),
        KT_CASE(zero_one_and_many_fields_through_the_macros),
        KT_CASE(valid_utf8_passes_through),
        KT_CASE(one_write_per_record_with_newline_and_nul),
        KT_CASE(caller_file_and_line_are_not_rendered_yet),
        KT_CASE(null_message_is_rejected_and_nothing_is_written),
        KT_CASE(text_formatter_is_the_default_and_is_named),
    };
    return kt_run("format_text", cases, sizeof cases / sizeof cases[0]);
}
