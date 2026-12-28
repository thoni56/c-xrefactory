#include <cgreen/cgreen.h>
#include <cgreen/mocks.h>

#include "log.h"
#include "lsp_dispatcher.h"

#include "lsp_errors.h"
#include "lsp_handler.mock"


Describe(LspDispatcher);
BeforeEach(LspDispatcher) {
    log_set_level(LOG_ERROR);
}
AfterEach(LspDispatcher) {}

Ensure(LspDispatcher, dispatches_trivial_initialize_request) {
    const char *message = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{}}";
    JSON *request = parseJson(message);

    expect(handleInitialize);

    LspReturnCode result = dispatchLspMessage(request);

    assert_that(result, is_equal_to(LSP_RETURN_OK));
}

Ensure(LspDispatcher, dispatches_exit_without_shutdown_as_exit_without_shutdown) {
    JSON *exit = parseJson("{\"jsonrpc\":\"2.0\",\"method\":\"exit\"}");

    expect(handleExit);

    LspReturnCode result = dispatchLspMessage(exit);

    assert_that(result, is_equal_to(LSP_RETURN_EXIT_WITHOUT_SHUTDOWN));
}

Ensure(LspDispatcher, dispatches_exit_after_shutdown_as_exit) {
    JSON *shutdown = parseJson("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"shutdown\"}");
    JSON *exit = parseJson("{\"jsonrpc\":\"2.0\",\"method\":\"exit\"}");

    expect(handleShutdown);
    expect(handleExit);

    dispatchLspMessage(shutdown);
    LspReturnCode result = dispatchLspMessage(exit);

    assert_that(result, is_equal_to(LSP_RETURN_EXIT));
}

Ensure(LspDispatcher, takes_an_ending_input_without_shutdown_as_exit_without_shutdown) {
    LspReturnCode result = dispatchLspInputEnded();

    assert_that(result, is_equal_to(LSP_RETURN_EXIT_WITHOUT_SHUTDOWN));
}

Ensure(LspDispatcher, takes_an_ending_input_after_shutdown_as_exit) {
    JSON *shutdown = parseJson("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"shutdown\"}");

    expect(handleShutdown);

    dispatchLspMessage(shutdown);
    LspReturnCode result = dispatchLspInputEnded();

    assert_that(result, is_equal_to(LSP_RETURN_EXIT));
}

Ensure(LspDispatcher, dispatches_responds_with_not_found_for_unsupported_request) {
    const char *message = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"not-known\"}";
    JSON *request = parseJson(message);

    expect(handleMethodNotFound);

    LspReturnCode result = dispatchLspMessage(request);

    assert_that(result, is_equal_to(LSP_RETURN_ERROR_METHOD_NOT_FOUND));
}

Ensure(LspDispatcher, dispatches_does_not_respond_to_unsupported_notification) {
    const char *message = "{\"jsonrpc\":\"2.0\",\"method\":\"not-known\"}";
    JSON *request = parseJson(message);

    never_expect(handleMethodNotFound);

    LspReturnCode result = dispatchLspMessage(request);

    assert_that(result, is_equal_to(LSP_RETURN_ERROR_METHOD_NOT_FOUND));
}

Ensure(LspDispatcher, ignores_a_response_from_the_client) {
    JSON *response = parseJson("{\"jsonrpc\":\"2.0\",\"id\":\"create-1\",\"result\":null}");

    never_expect(handleMethodNotFound);

    LspReturnCode result = dispatchLspMessage(response);

    assert_that(result, is_equal_to(LSP_RETURN_OK));
}

Ensure(LspDispatcher, dispatches_did_change) {
    JSON *notification = parseJson("{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didChange\"}");

    expect(handleDidChange);

    LspReturnCode result = dispatchLspMessage(notification);

    assert_that(result, is_equal_to(LSP_RETURN_OK));
}

Ensure(LspDispatcher, dispatches_did_close) {
    JSON *notification = parseJson("{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didClose\"}");

    expect(handleDidClose);

    LspReturnCode result = dispatchLspMessage(notification);

    assert_that(result, is_equal_to(LSP_RETURN_OK));
}

Ensure(LspDispatcher, dispatches_references) {
    JSON *request = parseJson("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"textDocument/references\"}");

    expect(handleReferencesRequest);

    LspReturnCode result = dispatchLspMessage(request);

    assert_that(result, is_equal_to(LSP_RETURN_OK));
}

Ensure(LspDispatcher, dispatches_shutdown) {
    const char *message = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"shutdown\"}";
    JSON *request = parseJson(message);

    expect(handleShutdown);

    LspReturnCode result = dispatchLspMessage(request);

    assert_that(result, is_equal_to(LSP_RETURN_OK));
}

Ensure(LspDispatcher, dispatches_request_after_shutdown_as_invalid_request) {
    JSON *shutdown = parseJson("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"shutdown\"}");
    JSON *request = parseJson("{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"textDocument/definition\"}");

    expect(handleShutdown);
    never_expect(handleDefinitionRequest);
    expect(handleInvalidRequest);

    dispatchLspMessage(shutdown);
    dispatchLspMessage(request);
}

Ensure(LspDispatcher, drops_notification_after_shutdown) {
    JSON *shutdown = parseJson("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"shutdown\"}");
    JSON *notification = parseJson("{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didOpen\"}");

    expect(handleShutdown);
    never_expect(handleDidOpen);
    never_expect(handleInvalidRequest);

    dispatchLspMessage(shutdown);
    dispatchLspMessage(notification);
}
