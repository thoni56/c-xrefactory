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


static JSON *tokenOf(JSON *create) {
    return getJsonItem(getJsonItem(create, "params"), "token");
}

static void assertProgress(JSON *notification, JSON *token, const char *kind, const char *textName,
                           const char *text) {
    assert_that(getJsonStringItem(notification, "method"), is_equal_to_string("$/progress"));
    JSON *params = getJsonItem(notification, "params");
    assert_that(jsonEquals(getJsonItem(params, "token"), token));
    JSON *value = getJsonItem(params, "value");
    assert_that(getJsonStringItem(value, "kind"), is_equal_to_string(kind));
    assert_that(getJsonStringItem(value, textName), is_equal_to_string(text));
}


Ensure(LspProgress, creates_a_token_and_begins_with_the_text_as_title) {
    JSON *create = NULL;
    JSON *begin = NULL;
    expect(sendMessageAndDelete, will_capture_parameter(message, create));
    expect(sendMessageAndDelete, will_capture_parameter(message, begin));

    lspProgressSink.started("Analysing 3 files... 2 remaining");

    assert_that(getJsonStringItem(create, "method"), is_equal_to_string("window/workDoneProgress/create"));
    assert_that(getJsonItem(create, "id"), is_non_null);
    assertProgress(begin, tokenOf(create), "begin", "title", "Analysing 3 files... 2 remaining");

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

    assertProgress(report, tokenOf(create), "report", "message", "Analysing 3 files... 1 remaining");

    deleteJson(create);
    deleteJson(report);
}

Ensure(LspProgress, ends_with_the_text_as_message_under_the_same_token) {
    JSON *create = NULL;
    JSON *end = NULL;
    expect(sendMessageAndDelete, will_capture_parameter(message, create));
    expect(sendMessageAndDelete);
    expect(sendMessageAndDelete, will_capture_parameter(message, end));

    lspProgressSink.started("Analysing 3 files... 2 remaining");
    lspProgressSink.finished("Analysing 3 files... Done.");

    assertProgress(end, tokenOf(create), "end", "message", "Analysing 3 files... Done.");

    deleteJson(create);
    deleteJson(end);
}

Ensure(LspProgress, creates_a_new_id_and_token_for_each_progress) {
    JSON *firstCreate = NULL;
    JSON *secondCreate = NULL;
    expect(sendMessageAndDelete, will_capture_parameter(message, firstCreate));
    expect(sendMessageAndDelete);
    expect(sendMessageAndDelete);
    expect(sendMessageAndDelete, will_capture_parameter(message, secondCreate));
    expect(sendMessageAndDelete);

    lspProgressSink.started("Analysing 1 file... 0 remaining");
    lspProgressSink.finished("Analysing 1 file... Done.");
    lspProgressSink.started("Analysing 1 file... 0 remaining");

    assert_false(jsonEquals(getJsonItem(firstCreate, "id"), getJsonItem(secondCreate, "id")));
    assert_false(jsonEquals(tokenOf(firstCreate), tokenOf(secondCreate)));

    deleteJson(firstCreate);
    deleteJson(secondCreate);
}
