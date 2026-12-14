/* unit: version macros, limits, result codes and the public constants. */
#include "test_util.h"

#ifndef KIROKU_EXPECTED_VERSION_MAJOR
#error "KIROKU_EXPECTED_VERSION_* come from CMake (project VERSION)"
#endif

static void version_macros_match_the_cmake_project(void)
{
    KT_CHECK_INT(KIROKU_VERSION_MAJOR, KIROKU_EXPECTED_VERSION_MAJOR);
    KT_CHECK_INT(KIROKU_VERSION_MINOR, KIROKU_EXPECTED_VERSION_MINOR);
    KT_CHECK_INT(KIROKU_VERSION_PATCH, KIROKU_EXPECTED_VERSION_PATCH);
}

static void version_string_matches_the_numbers(void)
{
    char want[32];

    snprintf(want, sizeof want, "%d.%d.%d", KIROKU_VERSION_MAJOR, KIROKU_VERSION_MINOR,
             KIROKU_VERSION_PATCH);
    KT_CHECK_STR(KIROKU_VERSION_STRING, want);
}

static void documented_limits(void)
{
    KT_CHECK_INT(KIROKU_MIN_BUF_SIZE, 64);
    KT_CHECK_INT(KIROKU_MAX_STACK_BUF_SIZE, 16384);
    KT_CHECK_INT(KIROKU_MAX_KEY_LEN, 32);
    KT_CHECK_INT(KIROKU_MAX_FIELDS, 64);
    KT_CHECK(KIROKU_STACK_BUF_SIZE >= KIROKU_MIN_BUF_SIZE);
    KT_CHECK(KIROKU_STACK_BUF_SIZE <= KIROKU_MAX_STACK_BUF_SIZE);
    KT_CHECK_INT(KIROKU_COMPILE_LEVEL, 0); /* the default floor lets everything through */
}

static void result_codes(void)
{
    KT_CHECK_INT(KIROKU_OK, 0);
    KT_CHECK(KIROKU_ERR_ARG < 0);
    KT_CHECK(KIROKU_ERR_SINK < 0);
    KT_CHECK(KIROKU_ERR_ARG != KIROKU_ERR_SINK);
}

static void level_values_are_stable(void)
{
    KT_CHECK_INT(KIROKU_LEVEL_TRACE, 0);
    KT_CHECK_INT(KIROKU_LEVEL_DEBUG, 1);
    KT_CHECK_INT(KIROKU_LEVEL_INFO, 2);
    KT_CHECK_INT(KIROKU_LEVEL_WARN, 3);
    KT_CHECK_INT(KIROKU_LEVEL_ERROR, 4);
    KT_CHECK_INT(KIROKU_LEVEL_FATAL, 5);
    KT_CHECK_INT(KIROKU_LEVEL_OFF, 6);
}

static void fields_macro_counts_its_arguments(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KIROKU_INFO(&f.lg, "n", KIROKU_FIELDS(kiroku_i64("a", 1), kiroku_i64("b", 2),
                                          kiroku_i64("c", 3), kiroku_i64("d", 4)));
    KT_CHECK_STR(f.cap.last, KT_TS0 " INFO  \"n\" a=1 b=2 c=3 d=4\n");
}

static void field_struct_stays_small(void)
{
    KT_CHECK(sizeof(KirokuField) <= 48);
    KT_CHECK(sizeof(KirokuTime) <= 16);
}

int main(void)
{
    static const KtCase cases[] = {
        KT_CASE(version_macros_match_the_cmake_project),
        KT_CASE(version_string_matches_the_numbers),
        KT_CASE(documented_limits),
        KT_CASE(result_codes),
        KT_CASE(level_values_are_stable),
        KT_CASE(fields_macro_counts_its_arguments),
        KT_CASE(field_struct_stays_small),
    };
    return kt_run("version_api", cases, sizeof cases / sizeof cases[0]);
}
