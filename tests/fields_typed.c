/* unit: every field type in the text formatter, constructors, invalid fields. */
#include "test_util.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>

static KtFx g_f;

/* Logs one field and returns the part of the record after the message: " key=value". */
static const char *one(KirokuField fld)
{
    static char out[512];
    const char *p;

    kt_fx_init(&g_f, KIROKU_LEVEL_TRACE, NULL, 0);
    kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "m", &fld, 1);
    p = strstr(g_f.cap.last, "\"m\"");
    snprintf(out, sizeof out, "%s", p ? p + 3 : "(no record)");
    out[strcspn(out, "\n")] = '\0';
    return out;
}

static void string_fields(void)
{
    KT_CHECK_STR(one(kiroku_str("k", "plain")), " k=plain");
    KT_CHECK_STR(one(kiroku_str("k", "with space")), " k=\"with space\"");
    KT_CHECK_STR(one(kiroku_str("k", "")), " k=\"\"");
    KT_CHECK_STR(one(kiroku_str("k", NULL)), " k=(null)");
}

static void counted_string_fields(void)
{
    KT_CHECK_STR(one(kiroku_strn("k", "abcdef", 3)), " k=abc");
    KT_CHECK_STR(one(kiroku_strn("k", "a\0b", 3)), " k=\"a\\x00b\"");
    KT_CHECK_STR(one(kiroku_strn("k", NULL, 0)), " k=\"\"");
    KT_CHECK_STR(one(kiroku_strn("k", "xyz", 0)), " k=\"\"");
    KT_CHECK_STR(one(kiroku_strn("k", "line\nbreak", 10)), " k=\"line\\nbreak\"");
}

static void signed_integer_fields(void)
{
    KT_CHECK_STR(one(kiroku_i64("n", 0)), " n=0");
    KT_CHECK_STR(one(kiroku_i64("n", -1)), " n=-1");
    KT_CHECK_STR(one(kiroku_i64("n", 42)), " n=42");
    KT_CHECK_STR(one(kiroku_i64("n", INT64_MAX)), " n=9223372036854775807");
    KT_CHECK_STR(one(kiroku_i64("n", INT64_MIN)), " n=-9223372036854775808");
}

static void unsigned_integer_fields(void)
{
    KT_CHECK_STR(one(kiroku_u64("n", 0u)), " n=0");
    KT_CHECK_STR(one(kiroku_u64("n", 10u)), " n=10");
    KT_CHECK_STR(one(kiroku_u64("n", UINT64_MAX)), " n=18446744073709551615");
    KT_CHECK_STR(one(kiroku_u64("n", (uint64_t)INT64_MAX + 1u)), " n=9223372036854775808");
}

static void bool_fields(void)
{
    KT_CHECK_STR(one(kiroku_bool("b", 1)), " b=true");
    KT_CHECK_STR(one(kiroku_bool("b", 0)), " b=false");
    KT_CHECK_STR(one(kiroku_bool("b", 5)), " b=true");
    KT_CHECK_STR(one(kiroku_bool("b", -1)), " b=true");
}

static void hex_fields(void)
{
    static const unsigned char bytes[] = {0x00, 0xff, 0x10, 0xab};

    KT_CHECK_STR(one(kiroku_hex("h", bytes, 4)), " h=00ff10ab");
    KT_CHECK_STR(one(kiroku_hex("h", bytes, 1)), " h=00");
    KT_CHECK_STR(one(kiroku_hex("h", bytes, 0)), " h=\"\"");
    KT_CHECK_STR(one(kiroku_hex("h", NULL, 0)), " h=\"\"");
}

static void error_code_fields(void)
{
    KT_CHECK_STR(one(kiroku_err("errno", 2)), " errno=2");
    KT_CHECK_STR(one(kiroku_err("errno", 0)), " errno=0");
    KT_CHECK_STR(one(kiroku_err("rc", -5)), " rc=-5");
    KT_CHECK_STR(one(kiroku_err("rc", INT_MIN)), " rc=-2147483648");
}

static void double_fields_golden(void)
{
    KT_CHECK_STR(one(kiroku_f64("x", 0.1)), " x=0.1");
    KT_CHECK_STR(one(kiroku_f64("x", 1.0)), " x=1");
    KT_CHECK_STR(one(kiroku_f64("x", -2.5)), " x=-2.5");
    KT_CHECK_STR(one(kiroku_f64("x", 100.0)), " x=100");
    KT_CHECK_STR(one(kiroku_f64("x", 3.14159)), " x=3.14159");
    KT_CHECK_STR(one(kiroku_f64("x", 123456.789)), " x=123456.789");
    KT_CHECK_STR(one(kiroku_f64("x", 1.0 / 3.0)), " x=0.3333333333333333");
    KT_CHECK_STR(one(kiroku_f64("x", 1e15)), " x=1000000000000000");
    KT_CHECK_STR(one(kiroku_f64("x", 1e16)), " x=10000000000000000");
    KT_CHECK_STR(one(kiroku_f64("x", 1.5e-5)), " x=0.000015");
}

static void double_fields_scientific(void)
{
    KT_CHECK_STR(one(kiroku_f64("x", 1e17)), " x=1e+17");
    KT_CHECK_STR(one(kiroku_f64("x", 1e21)), " x=1e+21");
    KT_CHECK_STR(one(kiroku_f64("x", 1e-6)), " x=1e-6");
    KT_CHECK_STR(one(kiroku_f64("x", -1.5e-7)), " x=-1.5e-7");
    KT_CHECK_STR(one(kiroku_f64("x", DBL_MAX)), " x=1.7976931348623157e+308");
    KT_CHECK_STR(one(kiroku_f64("x", DBL_MIN)), " x=2.2250738585072014e-308");
    KT_CHECK_STR(one(kiroku_f64("x", 5e-324)), " x=5e-324");
    KT_CHECK_STR(one(kiroku_f64("x", 12345678901234567890.0)), " x=1.2345678901234567e+19");
}

static void double_zero_and_negative_zero(void)
{
    KT_CHECK_STR(one(kiroku_f64("x", 0.0)), " x=0");
    KT_CHECK_STR(one(kiroku_f64("x", -0.0)), " x=-0");
}

static void double_nan_and_infinity(void)
{
    KT_CHECK_STR(one(kiroku_f64("x", (double)NAN)), " x=nan");
    KT_CHECK_STR(one(kiroku_f64("x", -(double)NAN)), " x=nan");
    KT_CHECK_STR(one(kiroku_f64("x", (double)INFINITY)), " x=inf");
    KT_CHECK_STR(one(kiroku_f64("x", -(double)INFINITY)), " x=-inf");
}

static void double_text_always_parses_back_exactly(void)
{
    static const double vals[] = {0.1,       0.2,        0.3,           2.0 / 3.0,   1e22,
                                  1e23,      4.35,       -123.456e10,   DBL_EPSILON, 5e-324,
                                  9007199254740993.0, 0.30000000000000004, 1.7976931348623155e308,
                                  7.0e-5,    65536.0,    1e100,         -1e-100,     123456789.987654321};
    size_t i;

    for (i = 0; i < sizeof vals / sizeof vals[0]; i++) {
        const char *s = one(kiroku_f64("x", vals[i]));
        double back = strtod(s + 3, NULL); /* skip " x=" */
        if (back != vals[i]) {
            fprintf(stderr, "  value %zu: [%s] does not round-trip\n", i, s);
            KT_CHECK(back == vals[i]);
        }
    }
}

static void invalid_fields_are_rejected_without_output(void)
{
    KirokuField bad;
    static const unsigned char b[1] = {0};

    kt_fx_init(&g_f, KIROKU_LEVEL_TRACE, NULL, 0);
    bad = kiroku_i64(NULL, 1);
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "m", &bad, 1), KIROKU_ERR_ARG);
    bad = kiroku_i64("", 1);
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "m", &bad, 1), KIROKU_ERR_ARG);
    bad = kiroku_hex("h", NULL, 4);
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "m", &bad, 1), KIROKU_ERR_ARG);
    bad = kiroku_strn("s", NULL, 4);
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "m", &bad, 1), KIROKU_ERR_ARG);
    bad = kiroku_i64("n", 1);
    bad.type = (KirokuFieldType)99;
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "m", &bad, 1), KIROKU_ERR_ARG);
    bad = kiroku_hex("h", b, 1);
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "m", &bad, 1), 0);
    KT_CHECK_INT(g_f.cap.calls, 1); /* only the valid one reached the sink */
}

static void one_bad_field_rejects_the_whole_record(void)
{
    KirokuField fl[3];

    kt_fx_init(&g_f, KIROKU_LEVEL_TRACE, NULL, 0);
    fl[0] = kiroku_i64("a", 1);
    fl[1] = kiroku_i64(NULL, 2);
    fl[2] = kiroku_i64("c", 3);
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "m", fl, 3), KIROKU_ERR_ARG);
    KT_CHECK_INT(g_f.cap.calls, 0);
}

static void constructors_fill_the_struct(void)
{
    KirokuField f;

    f = kiroku_i64("a", -3);
    KT_CHECK_STR(f.key, "a");
    KT_CHECK_INT(f.type, KIROKU_FIELD_I64);
    KT_CHECK_INT(f.v.i, -3);
    f = kiroku_u64("b", 9u);
    KT_CHECK_INT(f.type, KIROKU_FIELD_U64);
    f = kiroku_f64("c", 1.5);
    KT_CHECK_INT(f.type, KIROKU_FIELD_F64);
    KT_CHECK(f.v.f == 1.5);
    f = kiroku_bool("d", 7);
    KT_CHECK_INT(f.v.b, 1);
    f = kiroku_err("e", 9);
    KT_CHECK_INT(f.type, KIROKU_FIELD_ERR);
    f = kiroku_str("s", "v");
    KT_CHECK_INT(f.type, KIROKU_FIELD_STR);
    KT_CHECK_INT(f.v.str.terminated, 1);
    f = kiroku_strn("s", "vvv", 2);
    KT_CHECK_INT(f.v.str.terminated, 0);
    KT_CHECK_INT(f.v.str.n, 2);
}

static void all_types_in_one_record(void)
{
    static const unsigned char raw[] = {0xde, 0xad};
    KirokuField fl[8];

    fl[0] = kiroku_str("s", "v v");
    fl[1] = kiroku_strn("sn", "abc", 2);
    fl[2] = kiroku_i64("i", -7);
    fl[3] = kiroku_u64("u", 7u);
    fl[4] = kiroku_f64("f", 2.5);
    fl[5] = kiroku_bool("b", 1);
    fl[6] = kiroku_hex("h", raw, sizeof raw);
    fl[7] = kiroku_err("e", 13);
    kt_fx_init(&g_f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_INT(kiroku_log(&g_f.lg, KIROKU_LEVEL_INFO, NULL, 0, "all", fl, 8), 0);
    KT_CHECK_STR(g_f.cap.last,
                 KT_TS0 " INFO  \"all\" s=\"v v\" sn=ab i=-7 u=7 f=2.5 b=true h=dead e=13\n");
}

int main(void)
{
    static const KtCase cases[] = {
        KT_CASE(string_fields),
        KT_CASE(counted_string_fields),
        KT_CASE(signed_integer_fields),
        KT_CASE(unsigned_integer_fields),
        KT_CASE(bool_fields),
        KT_CASE(hex_fields),
        KT_CASE(error_code_fields),
        KT_CASE(double_fields_golden),
        KT_CASE(double_fields_scientific),
        KT_CASE(double_zero_and_negative_zero),
        KT_CASE(double_nan_and_infinity),
        KT_CASE(double_text_always_parses_back_exactly),
        KT_CASE(invalid_fields_are_rejected_without_output),
        KT_CASE(one_bad_field_rejects_the_whole_record),
        KT_CASE(constructors_fill_the_struct),
        KT_CASE(all_types_in_one_record),
    };
    return kt_run("fields_typed", cases, sizeof cases / sizeof cases[0]);
}
