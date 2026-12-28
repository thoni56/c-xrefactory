#include "lsp_handler.h"

/* Unittests */

#include <cgreen/cgreen.h>
#include <cgreen/constraint_syntax_helpers.h>
#include <cgreen/internal/assertions_internal.h>
#include <cgreen/mocks.h>
#include <cgreen/unit.h>

#include "json_utils.h"
#include "log.h"

#include "cgreen_equal_to_json.c"
#include "editor.mock"
#include "editorbuffer.mock"
#include "editorbuffertable.mock"
#include "filetable.mock"
#include "lsp_adapter.mock"
#include "lsp_progress.mock"
#include "lsp_sender.mock"
#include "options.mock"
#include "parsing.mock"
#include "progress.mock"
#include "server.mock"
#include "startup.mock"


Describe(LspHandler);
BeforeEach(LspHandler) {
    log_set_level(LOG_ERROR);
}
AfterEach(LspHandler) {}

static cJSON *create_request(double id, const char *method) {
    cJSON *request = createLspMessageWithId(id);
    cJSON_AddStringToObject(request, "method", method);
    return request;
}

static cJSON *create_initialize_request(void) {
    return create_request(1, "initialize");
}

static cJSON *create_code_action_request(double id, const char *uri, int start_line, int start_character,
                                         int end_line, int end_character) {
    // Create the root request object
    cJSON *request = create_request(id, "textDocument/codeAction");

    cJSON *params = addJsonItem(request, "params");
    cJSON *textDocument = addJsonItem(params, "textDocument");
    addJsonString(textDocument, "uri", uri);

    addLspRange(params, start_line, start_character, end_line, end_character);

    // Add context (empty for simplicity)
    addJsonItem(params, "context");

    return request;
}


Ensure(LspHandler, sends_correct_initialize_response) {
    const char *expected_response_text =
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"capabilities\":{}}}";
    JSON *expected_response = parseJson(expected_response_text);
    JSON *captured_response; // A copy created by the mock function for send_message_and_delete()

    /* The same task entry initialisations as the native server */
    expect(totalTaskEntryInitialisations);
    expect(initializeParsingSubsystem);

    expect(sendMessageAndDelete, will_capture_parameter(message, captured_response));

    JSON *mock_request = create_initialize_request();

    handleInitialize(mock_request);

    // Remove capabilities from the actual response since they will change over time
    cJSON_ReplaceItemInObject(captured_response, "capabilities", cJSON_CreateObject());

    assert_that(expected_response, is_equal_to_json(captured_response));

    deleteJson(mock_request);
}

/* The client sends the whole text on each change */
Ensure(LspHandler, asks_for_full_text_document_sync_in_the_initialize_response) {
    JSON *captured_response = NULL;

    expect(totalTaskEntryInitialisations);
    expect(initializeParsingSubsystem);
    expect(sendMessageAndDelete, will_capture_parameter(message, captured_response));

    JSON *request = create_initialize_request();

    handleInitialize(request);

    JSON *capabilities = getJsonItem(getJsonItem(captured_response, "result"), "capabilities");
    JSON *textDocumentSync = getJsonItem(capabilities, "textDocumentSync");
    assert_that(textDocumentSync, is_not_null);
    if (textDocumentSync != NULL)
        assert_that(textDocumentSync->valueint, is_equal_to(1)); /* TextDocumentSyncKind.Full */

    deleteJson(captured_response);
    deleteJson(request);
}

Ensure(LspHandler, sends_progress_when_the_client_can_show_it) {
    expect(totalTaskEntryInitialisations);
    expect(initializeParsingSubsystem);
    expect(sendMessageAndDelete);
    expect(setProgressSink, when(sink, is_equal_to(&lspProgressSink)));

    JSON *request = create_initialize_request();
    JSON *capabilities = addJsonItem(addJsonItem(request, "params"), "capabilities");
    addJsonBool(addJsonItem(capabilities, "window"), "workDoneProgress", true);

    handleInitialize(request);

    deleteJson(request);
}

Ensure(LspHandler, announces_references_in_the_initialize_response) {
    JSON *captured_response = NULL;

    expect(totalTaskEntryInitialisations);
    expect(initializeParsingSubsystem);
    expect(sendMessageAndDelete, will_capture_parameter(message, captured_response));

    JSON *request = create_initialize_request();

    handleInitialize(request);

    JSON *capabilities = getJsonItem(getJsonItem(captured_response, "result"), "capabilities");
    assert_that(cJSON_IsTrue(getJsonItem(capabilities, "referencesProvider")));

    deleteJson(captured_response);
    deleteJson(request);
}

Ensure(LspHandler, creates_code_action) {
    const char *editable_expected_code_action_response =
        "{"
        "\"jsonrpc\":\"2.0\","
        "\"id\":2,"
        "\"result\":["
        "    {"
        "        \"title\":\"Noop Action\","
        "        \"kind\":\"quickfix\""
        "    },"
        "    {"
        "        \"title\":\"Insert Dummy Text\","
        "        \"kind\":\"quickfix\","
        "        \"edit\":{"
        "            \"changes\":{"
        "                \"file:///path/to/file.c\":["
        "                    {"
        "                        \"range\":{"
        "                            \"start\":{\"line\":0,\"character\":1},"
        "                            \"end\":{\"line\":2,\"character\":3}"
        "                        },"
        "                        \"newText\":\"Dummy Text\""
        "                    }"
        "                ]"
        "            }"
        "        }"
        "    }"
        "]"
        "}";
    JSON *expected_code_action_response = parseJson(editable_expected_code_action_response);

    cJSON *captured_response; // A copy created by the mock function for send_message_and_delete()
    expect(sendMessageAndDelete, will_capture_parameter(message, captured_response));

    cJSON *mock_request = create_code_action_request(2, "file:///path/to/file.c", 0, 1, 2, 3);

    handleCodeAction(mock_request);

    assert_that(captured_response, is_equal_to_json(expected_code_action_response));

    deleteJson(expected_code_action_response);
    deleteJson(captured_response);
    deleteJson(mock_request);
}

Ensure(LspHandler, handles_did_open) {
    // Define the expected request
    const char *text = "int main() { return 0; }";
    const char *did_open_request_json =
        "{"
        "    \"jsonrpc\": \"2.0\","
        "    \"method\": \"textDocument/didOpen\","
        "    \"params\": {"
        "        \"textDocument\": {"
        "            \"uri\": \"file:///path/to/file.c\","
        "            \"languageId\": \"c\","
        "            \"text\": \"int main() { return 0; }\""
        "        }"
        "    }"
        "}";
    JSON *did_open_request = parseJson(did_open_request_json);

    EditorBuffer buffer;
    expect(setUpProject, will_return(true));
    expect(createNewEditorBuffer, when(fileName, is_equal_to_string("/path/to/file.c")),
        will_return(&buffer));
    expect(loadTextIntoEditorBuffer, when(buffer, is_equal_to(&buffer)), when(text, is_equal_to_string(text)));

    // Action
    handleDidOpen(did_open_request);

    deleteJson(did_open_request);
}

static JSON *create_did_open_notification(const char *uri) {
    char json[1000];
    sprintf(json,
            "{\"jsonrpc\": \"2.0\", \"method\": \"textDocument/didOpen\","
            " \"params\": {\"textDocument\": {\"uri\": \"%s\", \"languageId\": \"c\","
            " \"text\": \"int x;\"}}}",
            uri);
    return parseJson(json);
}

/* The project is the one whose .c-xrefrc is found upwards from the file, as in the native server */
Ensure(LspHandler, sets_up_the_project_of_the_first_opened_file) {
    JSON *did_open = create_did_open_notification("file:///project/src/file.c");
    EditorBuffer buffer;

    expect(setUpProject, when(fileName, is_equal_to_string("/project/src/file.c")),
           will_return(true));
    expect(createNewEditorBuffer, will_return(&buffer));
    expect(loadTextIntoEditorBuffer);

    handleDidOpen(did_open);

    deleteJson(did_open);
}

Ensure(LspHandler, sets_up_the_project_only_for_the_first_opened_file) {
    JSON *first = create_did_open_notification("file:///project/src/first.c");
    JSON *second = create_did_open_notification("file:///project/src/second.c");
    EditorBuffer buffer;

    expect(setUpProject, when(fileName, is_equal_to_string("/project/src/first.c")),
           will_return(true), times(1));
    expect(createNewEditorBuffer, will_return(&buffer), times(2));
    expect(loadTextIntoEditorBuffer, times(2));

    handleDidOpen(first);
    handleDidOpen(second);

    deleteJson(first);
    deleteJson(second);
}

/* As the native server, a file without a .c-xrefrc is refused */
Ensure(LspHandler, does_not_parse_a_file_without_a_project) {
    JSON *did_open = create_did_open_notification("file:///nowhere/file.c");

    expect(setUpProject, will_return(false));
    expect(sendMessageAndDelete);
    never_expect(createNewEditorBuffer);
    never_expect(parseToCreateReferences);

    handleDidOpen(did_open);

    deleteJson(did_open);
}

Ensure(LspHandler, shows_an_error_for_a_file_without_a_project) {
    JSON *did_open = create_did_open_notification("file:///nowhere/file.c");
    JSON *expected_message = parseJson("{\"jsonrpc\":\"2.0\",\"method\":\"window/showMessage\","
                                       "\"params\":{\"type\":1,\"message\":\"No project configuration "
                                       "(.c-xrefrc) found for this file\"}}");
    JSON *captured_message = NULL;

    expect(setUpProject, will_return(false));
    expect(sendMessageAndDelete, will_capture_parameter(message, captured_message));

    handleDidOpen(did_open);

    assert_that(captured_message, is_equal_to_json(expected_message));

    deleteJson(expected_message);
    deleteJson(captured_message);
    deleteJson(did_open);
}

/* As the native server, the next file tries again, since it may have a .c-xrefrc */
Ensure(LspHandler, sets_up_the_project_of_the_next_file_after_a_file_without_one) {
    JSON *without = create_did_open_notification("file:///nowhere/file.c");
    JSON *with = create_did_open_notification("file:///project/src/file.c");
    EditorBuffer buffer;

    expect(setUpProject, when(fileName, is_equal_to_string("/nowhere/file.c")),
           will_return(false));
    expect(sendMessageAndDelete);
    expect(setUpProject, when(fileName, is_equal_to_string("/project/src/file.c")),
           will_return(true));
    expect(createNewEditorBuffer, will_return(&buffer));
    expect(loadTextIntoEditorBuffer);

    handleDidOpen(without);
    handleDidOpen(with);

    deleteJson(without);
    deleteJson(with);
}

/* The client holds the text from didOpen, and keeps it for each request until didClose */
Ensure(LspHandler, marks_the_opened_buffer_held_and_kept) {
    JSON *did_open = create_did_open_notification("file:///project/src/file.c");
    EditorBuffer buffer = {.opened = false, .keptThisRequest = false};

    expect(setUpProject, will_return(true));
    expect(createNewEditorBuffer, will_return(&buffer));
    expect(loadTextIntoEditorBuffer);

    handleDidOpen(did_open);

    assert_that(buffer.opened);
    assert_that(buffer.keptThisRequest);

    deleteJson(did_open);
}

/* A closed document is no longer kept, so the next request releases it */
Ensure(LspHandler, drops_the_closed_document) {
    JSON *did_close = parseJson("{\"jsonrpc\": \"2.0\", \"method\": \"textDocument/didClose\","
                                " \"params\": {\"textDocument\": {\"uri\": \"file:///project/src/file.c\"}}}");
    EditorBuffer buffer = {.opened = true, .keptThisRequest = true};

    expect(getOpenedAndLoadedEditorBuffer, when(name, is_equal_to_string("/project/src/file.c")),
           will_return(&buffer));

    handleDidClose(did_close);

    assert_that(buffer.keptThisRequest, is_false);

    deleteJson(did_close);
}

/* A document whose didOpen was refused has no buffer */
Ensure(LspHandler, closes_a_document_without_a_buffer) {
    JSON *did_close = parseJson("{\"jsonrpc\": \"2.0\", \"method\": \"textDocument/didClose\","
                                " \"params\": {\"textDocument\": {\"uri\": \"file:///nowhere/file.c\"}}}");

    expect(getOpenedAndLoadedEditorBuffer, will_return(NULL));

    handleDidClose(did_close);

    deleteJson(did_close);
}

/* A document whose didOpen was refused has no buffer */
Ensure(LspHandler, changes_a_document_without_a_buffer) {
    JSON *did_change = parseJson("{\"jsonrpc\": \"2.0\", \"method\": \"textDocument/didChange\","
                                 " \"params\": {\"textDocument\": {\"uri\": \"file:///nowhere/file.c\","
                                 " \"version\": 2},"
                                 " \"contentChanges\": [{\"text\": \"int y;\"}]}}");

    expect(getOpenedAndLoadedEditorBuffer, will_return(NULL));
    never_expect(loadTextIntoEditorBuffer);

    handleDidChange(did_change);

    deleteJson(did_change);
}

/* The client sends the whole text on each change, as the initialize answer asks */
Ensure(LspHandler, loads_the_changed_text_into_the_open_buffer) {
    JSON *did_change = parseJson("{\"jsonrpc\": \"2.0\", \"method\": \"textDocument/didChange\","
                                 " \"params\": {\"textDocument\": {\"uri\": \"file:///project/src/file.c\","
                                 " \"version\": 2},"
                                 " \"contentChanges\": [{\"text\": \"int y;\"}]}}");
    EditorBuffer buffer;

    expect(getOpenedAndLoadedEditorBuffer, when(name, is_equal_to_string("/project/src/file.c")),
           will_return(&buffer));
    expect(loadTextIntoEditorBuffer, when(buffer, is_equal_to(&buffer)),
           when(text, is_equal_to_string("int y;")));

    handleDidChange(did_change);

    deleteJson(did_change);
}

Ensure(LspHandler, handles_definition) {
    // Define the expected request
    const char *definition_request_text =
        "{"
        "    \"jsonrpc\": \"2.0\","
        "    \"id\": 1,"
        "    \"method\": \"textDocument/definition\","
        "    \"params\": {"
        "        \"textDocument\": {"
        "            \"uri\": \"file:///path/to/file.c\""
        "        },"
        "        \"position\": {"
        "            \"line\": 10,"
        "            \"character\": 5"
        "        }"
        "    }"
        "}";
    JSON *definition_request = parseJson(definition_request_text);

    // Define the expected response
    const char *expected_response_text =
        "{"
        "    \"jsonrpc\": \"2.0\","
        "    \"id\": 1,"
        "    \"result\":"
        "        {"
        "            \"uri\": \"file:///path/to/definition.c\","
        "            \"range\": {"
        "                \"start\": { \"line\": 4, \"character\": 2 },"
        "                \"end\": { \"line\": 4, \"character\": 10 }"
        "            }"
        "        }"
        "}";
    JSON *expected_response_json = parseJson(expected_response_text);

    // Mock expected behavior in the editor
    const char *definition_location_text =
        "{"
        "    \"uri\": \"file:///path/to/definition.c\","
        "    \"range\": {"
        "        \"start\": { \"line\": 4, \"character\": 2 },"
        "        \"end\": { \"line\": 4, \"character\": 10 }"
        "    }"
        "}";
    JSON *definition_location = parseJson(definition_location_text);
    expect(findDefinition,
        when(uri, is_equal_to_string("file:///path/to/file.c")),
        will_return(definition_location));

    // Mock response handling
    JSON *captured_response;
    expect(sendMessageAndDelete, will_capture_parameter(message, captured_response));

    // Action
    handleDefinitionRequest(definition_request);

    assert_that(captured_response, is_equal_to_json(expected_response_json));

    deleteJson(expected_response_json);
    deleteJson(captured_response);
}

Ensure(LspHandler, answers_references_with_the_locations_the_adapter_finds) {
    JSON *request = parseJson("{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"textDocument/references\","
                              "\"params\":{\"textDocument\":{\"uri\":\"file:///path/to/file.c\"},"
                              "\"position\":{\"line\":10,\"character\":5},"
                              "\"context\":{\"includeDeclaration\":true}}}");
    JSON *locations = parseJson("[{\"uri\":\"file:///path/to/file.c\",\"range\":{"
                                "\"start\":{\"line\":10,\"character\":4},\"end\":{\"line\":10,\"character\":9}}}]");
    JSON *expected_response = parseJson("{\"jsonrpc\":\"2.0\",\"id\":7,\"result\":"
                                        "[{\"uri\":\"file:///path/to/file.c\",\"range\":{"
                                        "\"start\":{\"line\":10,\"character\":4},"
                                        "\"end\":{\"line\":10,\"character\":9}}}]}");

    expect(findReferences, when(uri, is_equal_to_string("file:///path/to/file.c")), will_return(locations));
    JSON *captured_response = NULL;
    expect(sendMessageAndDelete, will_capture_parameter(message, captured_response));

    handleReferencesRequest(request);

    assert_that(captured_response, is_equal_to_json(expected_response));

    deleteJson(expected_response);
    deleteJson(captured_response);
    deleteJson(request);
}

Ensure(LspHandler, asks_for_the_references_without_the_declaration_when_the_client_does) {
    JSON *request = parseJson("{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"textDocument/references\","
                              "\"params\":{\"textDocument\":{\"uri\":\"file:///path/to/file.c\"},"
                              "\"position\":{\"line\":10,\"character\":5},"
                              "\"context\":{\"includeDeclaration\":false}}}");

    expect(findReferences, when(includeDeclaration, is_false), will_return(cJSON_CreateArray()));
    JSON *captured_response = NULL;
    expect(sendMessageAndDelete, will_capture_parameter(message, captured_response));

    handleReferencesRequest(request);

    deleteJson(captured_response);
    deleteJson(request);
}
