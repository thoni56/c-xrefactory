#include <cgreen/cgreen.h>
#include <cgreen/constraint_syntax_helpers.h>

#include "log.h"


Describe(Log);
BeforeEach(Log) {}
AfterEach(Log) {}

static void ignoreEvent(log_Event *event) {
    (void)event;
}

/* A disabled log call costs almost nothing only if it does not even evaluate its arguments */
Ensure(Log, does_not_evaluate_the_arguments_when_nothing_logs_the_level) {
    int evaluations = 0;

    log_set_level(LOG_ERROR);
    log_debug("%d", ++evaluations);

    assert_that(evaluations, is_equal_to(0));
}

Ensure(Log, evaluates_the_arguments_when_a_callback_logs_the_level) {
    int evaluations = 0;

    log_set_level(LOG_ERROR);
    log_add_callback(ignoreEvent, NULL, LOG_TRACE);
    log_trace("%d", ++evaluations);

    assert_that(evaluations, is_equal_to(1));
}

Ensure(Log, does_not_evaluate_the_arguments_when_the_console_is_quiet) {
    int evaluations = 0;

    log_set_level(LOG_DEBUG);
    log_set_quiet(true);
    log_debug("%d", ++evaluations);

    assert_that(evaluations, is_equal_to(0));
}
