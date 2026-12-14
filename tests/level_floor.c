/* unit: compile-time level floor. This file is built with KIROKU_COMPILE_LEVEL=3 (WARN). */
#include "test_util.h"

#if KIROKU_COMPILE_LEVEL != 3
#error "level_floor must be compiled with KIROKU_COMPILE_LEVEL=3"
#endif

static int g_evals;

static int64_t counted(void)
{
    g_evals++;
    return 1;
}

static void macros_below_the_floor_emit_nothing(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0); /* the runtime threshold would allow them */
    KIROKU_TRACE(&f.lg, "t", KIROKU_NOFIELDS);
    KIROKU_DEBUG(&f.lg, "d", KIROKU_NOFIELDS);
    KIROKU_INFO(&f.lg, "i", KIROKU_NOFIELDS);
    KT_CHECK_INT(f.cap.calls, 0);
}

static void macros_at_and_above_the_floor_emit(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KIROKU_WARN(&f.lg, "w", KIROKU_NOFIELDS);
    KIROKU_ERROR(&f.lg, "e", KIROKU_NOFIELDS);
    KIROKU_FATAL(&f.lg, "f", KIROKU_NOFIELDS);
    KT_CHECK_INT(f.cap.calls, 3);
}

static void arguments_below_the_floor_are_never_evaluated(void)
{
    KtFx f;

    g_evals = 0;
    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KIROKU_INFO(&f.lg, "i", KIROKU_FIELDS(kiroku_i64("n", counted())));
    KT_CHECK_INT(g_evals, 0);
    KIROKU_WARN(&f.lg, "w", KIROKU_FIELDS(kiroku_i64("n", counted())));
    KT_CHECK_INT(g_evals, 1);
}

static void the_function_is_not_affected_by_the_floor(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_INT(kiroku_log(&f.lg, KIROKU_LEVEL_INFO, NULL, 0, "direct", NULL, 0), 0);
    KT_CHECK_INT(f.cap.calls, 1);
}

static void runtime_threshold_still_applies_above_the_floor(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_FATAL, NULL, 0);
    KIROKU_WARN(&f.lg, "w", KIROKU_NOFIELDS);
    KIROKU_ERROR(&f.lg, "e", KIROKU_NOFIELDS);
    KT_CHECK_INT(f.cap.calls, 0);
    KIROKU_FATAL(&f.lg, "f", KIROKU_NOFIELDS);
    KT_CHECK_INT(f.cap.calls, 1);
}

static void floor_is_a_compile_time_constant(void)
{
    enum { floor_value = KIROKU_COMPILE_LEVEL };
    KT_CHECK_INT(floor_value, KIROKU_LEVEL_WARN);
}

int main(void)
{
    static const KtCase cases[] = {
        KT_CASE(macros_below_the_floor_emit_nothing),
        KT_CASE(macros_at_and_above_the_floor_emit),
        KT_CASE(arguments_below_the_floor_are_never_evaluated),
        KT_CASE(the_function_is_not_affected_by_the_floor),
        KT_CASE(runtime_threshold_still_applies_above_the_floor),
        KT_CASE(floor_is_a_compile_time_constant),
    };
    return kt_run("level_floor", cases, sizeof cases / sizeof cases[0]);
}
