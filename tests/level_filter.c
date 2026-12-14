/* unit: levels, thresholds, level-check macros (arguments not evaluated when disabled). */
#include "test_util.h"

static int g_msg_evals;
static int g_field_evals;
static int g_lg_evals;

static const char *side_msg(void)
{
    g_msg_evals++;
    return "side";
}

static int64_t side_int(void)
{
    g_field_evals++;
    return 7;
}

static KtFx g_fx;

static KirokuLogger *side_logger(void)
{
    g_lg_evals++;
    return &g_fx.lg;
}

static void each_level_emits_its_name(void)
{
    static const char *const names[] = {"TRACE", "DEBUG", "INFO ", "WARN ", "ERROR", "FATAL"};
    KtFx f;
    int lv;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    for (lv = 0; lv < 6; lv++) {
        char want[64];
        KT_CHECK_INT(kiroku_log(&f.lg, (KirokuLevel)lv, NULL, 0, "m", NULL, 0), 0);
        snprintf(want, sizeof want, "%s %s \"m\"\n", KT_TS0, names[lv]);
        KT_CHECK_STR(f.cap.last, want);
    }
    KT_CHECK_INT(f.cap.calls, 6);
}

static void threshold_filters_lower_levels(void)
{
    KtFx f;
    int lv;

    kt_fx_init(&f, KIROKU_LEVEL_WARN, NULL, 0);
    for (lv = 0; lv < 6; lv++) {
        KT_CHECK_INT(kiroku_log(&f.lg, (KirokuLevel)lv, NULL, 0, "m", NULL, 0), 0);
    }
    KT_CHECK_INT(f.cap.calls, 3); /* warn, error, fatal */
    KT_CHECK(strstr(f.cap.data, "TRACE") == NULL);
    KT_CHECK(strstr(f.cap.data, "INFO") == NULL);
    KT_CHECK(strstr(f.cap.data, "WARN") != NULL);
    KT_CHECK(strstr(f.cap.data, "FATAL") != NULL);
}

static void threshold_equal_level_is_emitted(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_INFO, NULL, 0);
    KT_CHECK_INT(kiroku_log(&f.lg, KIROKU_LEVEL_INFO, NULL, 0, "m", NULL, 0), 0);
    KT_CHECK_INT(f.cap.calls, 1);
    KT_CHECK_INT(kiroku_log(&f.lg, KIROKU_LEVEL_DEBUG, NULL, 0, "m", NULL, 0), 0);
    KT_CHECK_INT(f.cap.calls, 1);
}

static void off_disables_everything(void)
{
    KtFx f;
    int lv;

    kt_fx_init(&f, KIROKU_LEVEL_OFF, NULL, 0);
    for (lv = 0; lv < 6; lv++) {
        KT_CHECK_INT(kiroku_log(&f.lg, (KirokuLevel)lv, NULL, 0, "m", NULL, 0), 0);
        KT_CHECK(!kiroku_enabled(&f.lg, (KirokuLevel)lv));
    }
    KT_CHECK_INT(f.cap.calls, 0);
}

static void set_level_changes_threshold_at_runtime(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_ERROR, NULL, 0);
    KT_CHECK_INT(kiroku_log(&f.lg, KIROKU_LEVEL_INFO, NULL, 0, "a", NULL, 0), 0);
    KT_CHECK_INT(f.cap.calls, 0);
    kiroku_set_level(&f.lg, KIROKU_LEVEL_INFO);
    KT_CHECK_INT(kiroku_log(&f.lg, KIROKU_LEVEL_INFO, NULL, 0, "b", NULL, 0), 0);
    KT_CHECK_INT(f.cap.calls, 1);
    kiroku_set_level(&f.lg, KIROKU_LEVEL_OFF);
    KT_CHECK_INT(kiroku_log(&f.lg, KIROKU_LEVEL_FATAL, NULL, 0, "c", NULL, 0), 0);
    KT_CHECK_INT(f.cap.calls, 1);
}

static void set_level_ignores_null_and_invalid(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_WARN, NULL, 0);
    kiroku_set_level(NULL, KIROKU_LEVEL_TRACE); /* must not crash */
    kiroku_set_level(&f.lg, (KirokuLevel)-1);
    kiroku_set_level(&f.lg, (KirokuLevel)99);
    KT_CHECK_INT(f.lg.level, KIROKU_LEVEL_WARN);
}

static void enabled_matrix(void)
{
    KtFx f;
    int th;
    int lv;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    for (th = 0; th <= 6; th++) {
        kiroku_set_level(&f.lg, (KirokuLevel)th);
        for (lv = 0; lv < 6; lv++) {
            KT_CHECK_INT(kiroku_enabled(&f.lg, (KirokuLevel)lv), lv >= th ? 1 : 0);
        }
    }
}

static void enabled_rejects_null_and_out_of_range(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK(!kiroku_enabled(NULL, KIROKU_LEVEL_FATAL));
    KT_CHECK(!kiroku_enabled(&f.lg, KIROKU_LEVEL_OFF));
    KT_CHECK(!kiroku_enabled(&f.lg, (KirokuLevel)-1));
    KT_CHECK(!kiroku_enabled(&f.lg, (KirokuLevel)42));
}

static void macro_skips_argument_evaluation_when_disabled(void)
{
    g_msg_evals = 0;
    g_field_evals = 0;
    kt_fx_init(&g_fx, KIROKU_LEVEL_INFO, NULL, 0);
    KIROKU_DEBUG(&g_fx.lg, side_msg(), KIROKU_FIELDS(kiroku_i64("n", side_int())));
    KIROKU_TRACE(&g_fx.lg, side_msg(), KIROKU_FIELDS(kiroku_i64("n", side_int())));
    KT_CHECK_INT(g_msg_evals, 0);
    KT_CHECK_INT(g_field_evals, 0);
    KT_CHECK_INT(g_fx.cap.calls, 0);
}

static void macro_evaluates_arguments_once_when_enabled(void)
{
    g_msg_evals = 0;
    g_field_evals = 0;
    kt_fx_init(&g_fx, KIROKU_LEVEL_INFO, NULL, 0);
    KIROKU_INFO(&g_fx.lg, side_msg(), KIROKU_FIELDS(kiroku_i64("n", side_int())));
    KT_CHECK_INT(g_msg_evals, 1);
    KT_CHECK_INT(g_field_evals, 1);
    KT_CHECK_STR(g_fx.cap.last, KT_TS0 " INFO  \"side\" n=7\n");
}

static void macro_evaluates_logger_expression_once(void)
{
    g_lg_evals = 0;
    kt_fx_init(&g_fx, KIROKU_LEVEL_INFO, NULL, 0);
    KIROKU_INFO(side_logger(), "x", KIROKU_NOFIELDS);
    KT_CHECK_INT(g_lg_evals, 1);
    KIROKU_DEBUG(side_logger(), "x", KIROKU_NOFIELDS);
    KT_CHECK_INT(g_lg_evals, 2);
    KT_CHECK_INT(g_fx.cap.calls, 1);
}

static void every_level_macro_emits_its_level(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KIROKU_TRACE(&f.lg, "t", KIROKU_NOFIELDS);
    KIROKU_DEBUG(&f.lg, "d", KIROKU_NOFIELDS);
    KIROKU_INFO(&f.lg, "i", KIROKU_NOFIELDS);
    KIROKU_WARN(&f.lg, "w", KIROKU_NOFIELDS);
    KIROKU_ERROR(&f.lg, "e", KIROKU_NOFIELDS);
    KIROKU_FATAL(&f.lg, "f", KIROKU_NOFIELDS);
    KT_CHECK_STR(f.cap.data,
                 KT_TS0 " TRACE \"t\"\n" KT_TS0 " DEBUG \"d\"\n" KT_TS0 " INFO  \"i\"\n" KT_TS0
                        " WARN  \"w\"\n" KT_TS0 " ERROR \"e\"\n" KT_TS0 " FATAL \"f\"\n");
}

static void macro_works_as_a_single_statement(void)
{
    KtFx f;
    int taken = 0;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    if (taken)
        KIROKU_INFO(&f.lg, "no", KIROKU_NOFIELDS);
    else
        KIROKU_INFO(&f.lg, "yes", KIROKU_NOFIELDS);
    KT_CHECK_INT(f.cap.calls, 1);
    KT_CHECK(strstr(f.cap.last, "\"yes\"") != NULL);
}

static void disabled_call_does_not_validate_or_touch_anything(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_ERROR, NULL, 0);
    KT_CHECK_INT(kiroku_log(&f.lg, KIROKU_LEVEL_INFO, NULL, 0, NULL, NULL, 5), 0);
    KT_CHECK_INT(f.cap.calls, 0);
}

static void invalid_levels_and_null_logger_are_rejected(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_INT(kiroku_log(NULL, KIROKU_LEVEL_INFO, NULL, 0, "m", NULL, 0), KIROKU_ERR_ARG);
    KT_CHECK_INT(kiroku_log(&f.lg, KIROKU_LEVEL_OFF, NULL, 0, "m", NULL, 0), KIROKU_ERR_ARG);
    KT_CHECK_INT(kiroku_log(&f.lg, (KirokuLevel)-1, NULL, 0, "m", NULL, 0), KIROKU_ERR_ARG);
    KT_CHECK_INT(kiroku_log(&f.lg, (KirokuLevel)7, NULL, 0, "m", NULL, 0), KIROKU_ERR_ARG);
    KT_CHECK_INT(f.cap.calls, 0);
}

static void fatal_does_not_terminate_the_process(void)
{
    KtFx f;

    kt_fx_init(&f, KIROKU_LEVEL_TRACE, NULL, 0);
    KT_CHECK_INT(kiroku_log(&f.lg, KIROKU_LEVEL_FATAL, NULL, 0, "fatal", NULL, 0), 0);
    KIROKU_FATAL(&f.lg, "fatal again", KIROKU_NOFIELDS);
    KT_CHECK_INT(f.cap.calls, 2); /* still running */
}

static void level_names(void)
{
    KT_CHECK_STR(kiroku_level_name(KIROKU_LEVEL_TRACE), "trace");
    KT_CHECK_STR(kiroku_level_name(KIROKU_LEVEL_DEBUG), "debug");
    KT_CHECK_STR(kiroku_level_name(KIROKU_LEVEL_INFO), "info");
    KT_CHECK_STR(kiroku_level_name(KIROKU_LEVEL_WARN), "warn");
    KT_CHECK_STR(kiroku_level_name(KIROKU_LEVEL_ERROR), "error");
    KT_CHECK_STR(kiroku_level_name(KIROKU_LEVEL_FATAL), "fatal");
    KT_CHECK_STR(kiroku_level_name(KIROKU_LEVEL_OFF), "off");
    KT_CHECK_STR(kiroku_level_name((KirokuLevel)123), "unknown");
}

int main(void)
{
    static const KtCase cases[] = {
        KT_CASE(each_level_emits_its_name),
        KT_CASE(threshold_filters_lower_levels),
        KT_CASE(threshold_equal_level_is_emitted),
        KT_CASE(off_disables_everything),
        KT_CASE(set_level_changes_threshold_at_runtime),
        KT_CASE(set_level_ignores_null_and_invalid),
        KT_CASE(enabled_matrix),
        KT_CASE(enabled_rejects_null_and_out_of_range),
        KT_CASE(macro_skips_argument_evaluation_when_disabled),
        KT_CASE(macro_evaluates_arguments_once_when_enabled),
        KT_CASE(macro_evaluates_logger_expression_once),
        KT_CASE(every_level_macro_emits_its_level),
        KT_CASE(macro_works_as_a_single_statement),
        KT_CASE(disabled_call_does_not_validate_or_touch_anything),
        KT_CASE(invalid_levels_and_null_logger_are_rejected),
        KT_CASE(fatal_does_not_terminate_the_process),
        KT_CASE(level_names),
    };
    return kt_run("level_filter", cases, sizeof cases / sizeof cases[0]);
}
