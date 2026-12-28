#include <cgreen/cgreen.h>
#include <cgreen/mocks.h>

#include "lsp_progress.h"

#include "json_utils.h"
#include "log.h"

#include "lsp_sender.mock"


Describe(LspProgress);
BeforeEach(LspProgress) {
    log_set_level(LOG_ERROR);
}
AfterEach(LspProgress) {}


Ensure(LspProgress, creates_a_token_and_begins_with_the_text_as_title) {
    JSON *create = NULL;
    JSON *begin = NULL;
    expect(sendMessageAndDelete, will_capture_parameter(message, create));
    expect(sendMessageAndDelete, will_capture_parameter(message, begin));

    lspProgressSink.started("Analysing 3 files... 2 remaining");

    assert_that(getJsonStringItem(create, "method"), is_equal_to_string("window/workDoneProgress/create"));
    assert_that(getJsonItem(create, "id"), is_non_null);
    JSON *token = getJsonItem(getJsonItem(create, "params"), "token");

    assert_that(getJsonStringItem(begin, "method"), is_equal_to_string("$/progress"));
    JSON *params = getJsonItem(begin, "params");
    assert_that(jsonEquals(getJsonItem(params, "token"), token));
    JSON *value = getJsonItem(params, "value");
    assert_that(getJsonStringItem(value, "kind"), is_equal_to_string("begin"));
    assert_that(getJsonStringItem(value, "title"), is_equal_to_string("Analysing 3 files... 2 remaining"));

    deleteJson(create);
    deleteJson(begin);
}

Ensure(LspProgress, reports_the_text_as_message_under_the_same_token) {
    JSON *create = NULL;
    JSON *report = NULL;
    expect(sendMessageAndDelete, will_capture_parameter(message, create));
    expect(sendMessageAndDelete);
    expect(sendMessageAndDelete, will_capture_parameter(message, report));

    lspProgressSink.started("Analysing 3 files... 2 remaining");
    lspProgressSink.reported("Analysing 3 files... 1 remaining");

    JSON *token = getJsonItem(getJsonItem(create, "params"), "token");
    assert_that(getJsonStringItem(report, "method"), is_equal_to_string("$/progress"));
    JSON *params = getJsonItem(report, "params");
    assert_that(jsonEquals(getJsonItem(params, "token"), token));
    JSON *value = getJsonItem(params, "value");
    assert_that(getJsonStringItem(value, "kind"), is_equal_to_string("report"));
    assert_that(getJsonStringItem(value, "message"), is_equal_to_string("Analysing 3 files... 1 remaining"));

    deleteJson(create);
    deleteJson(report);
}
