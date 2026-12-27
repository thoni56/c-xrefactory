#include "lsp_handler.h"

#include <stdlib.h>
#include <string.h>

#include "cxfile.h"
#include "editor.h"
#include "editorbuffer.h"
#include "editorbuffertable.h"
#include "filetable.h"
#include "json_utils.h"
#include "log.h"
#include "lsp_adapter.h"
#include "lsp_sender.h"
#include "options.h"
#include "startup.h"
#include "parsing.h"
#include "timestamp.h"

static char *filename_from_uri(const char *uri) {
    char *uri_prefix = "file://";
    if (strncmp(uri, uri_prefix, strlen(uri_prefix)) == 0)
        return (char *)&uri[strlen(uri_prefix)];
    else
        return NULL;
}

void handle_initialize(JSON *request) {
    log_trace("LSP: Handling 'initialize'");

    JSON *response = create_lsp_message_with_id(id_of_request(request));

    JSON *result = add_json_item(response, "result");
    JSON *capabilities = add_json_item(result, "capabilities");
    //add_json_bool(capabilities, "codeActionProvider", true);
    add_json_bool(capabilities, "definitionProvider", true);
    add_json_string(capabilities, "positionEncoding", "utf-8");

    /* The same task entry initialisations as the native server */
    totalTaskEntryInitialisations();

    /* Initialize parsing subsystem */
    initializeParsingSubsystem();

    send_message_and_delete(response);
}

void handle_initialized(JSON *notification) {
    /* Just ignore it for now... */
}

/* What code actions are available at this location? */
void handle_code_action(JSON *request) {
    log_trace("LSP: Handling 'textDocument/codeAction'");

    JSON *response = create_lsp_message_with_id(id_of_request(request));

    JSON *actions = add_json_array_as(response, "result");

    add_lsp_action(actions, "Noop Action", "quickfix");

    JSON *insert_dummy_text_action = add_lsp_action(actions, "Insert Dummy Text", "quickfix");

    JSON *edit = add_json_item(insert_dummy_text_action, "edit");
    JSON *changes = add_json_item(edit, "changes");

    JSON *uri = add_json_array_as(changes, get_lsp_uri_string_from_request(request));
    JSON *change = add_json_object_to_array(uri);

    JSON *params = get_json_item(request, "params");

    int start_line, start_character, end_line, end_character;
    get_lsp_range_positions(params, &start_line, &start_character, &end_line, &end_character);

    add_lsp_range(change, start_line, start_character, end_line, end_character);

    add_lsp_new_text(change, "Dummy Text");

    send_message_and_delete(response);
}

void handle_execute_command(JSON *request) {
    log_trace("LSP: Handling 'workspace/executeCommand'");

    JSON *params = get_json_item(request, "params");
    const JSON *command = get_json_item(params, "command");
    const char *cmd = command->valuestring;

    if (command && strcmp(cmd, "dummyCommand") == 0) {
        log_info("LSP: Executing dummy command");
        // Perform some action or return a result
    }

    JSON *response = cJSON_CreateNull();
    send_message_and_delete(response);
}

/* An error from a notification has no response to go in, so the client shows it */
static void showErrorMessage(const char *text) {
    JSON *message = cJSON_CreateObject();
    add_json_string(message, "jsonrpc", "2.0");
    add_json_string(message, "method", "window/showMessage");
    JSON *params = add_json_item(message, "params");
    cJSON_AddNumberToObject(params, "type", 1); /* MessageType.Error */
    add_json_string(params, "message", text);
    send_message_and_delete(message);
}

static bool projectIsSetUp = false;

/* The project is the one whose .c-xrefrc is found upwards from the file, as in the
 * native server, not the client's rootUri */
static bool setUpProjectFor(char *fileName) {
    char *noArguments[] = {"c-xref"};
    ArgumentsVector arguments = {.argc = 1, .argv = noArguments};
    if (!initializeProjectContext(fileName, arguments, arguments)) {
        showErrorMessage("No project configuration (.c-xrefrc) found for this file");
        return false;
    }
    loadSnapshotFromStore();
    /* The config's options start from the presets, and the parser needs the mode */
    options.mode = ServerMode;
    projectIsSetUp = true;
    return true;
}

void handle_did_open(JSON *notification) {
    log_trace("LSP: Handling 'textDocument/didOpen'");

    JSON *params = get_json_item(notification, "params");

    JSON *textDocument = get_json_item(params, "textDocument");
    const char *uri = get_json_string_item(textDocument, "uri");
    const char *text = get_json_string_item(textDocument, "text");

    log_trace("LSP: Opened file '%s', text = '%s'", uri, text);

    char *fileName = filename_from_uri(uri);
    if (!projectIsSetUp && !setUpProjectFor(fileName))
        return;
    EditorBuffer *buffer = createNewEditorBuffer(fileName, NULL, fileTimestampNow(), strlen(text));
    loadTextIntoEditorBuffer(buffer, fileTimestampNow(), text);
    buffer->textLoaded = true;  /* Mark text as loaded for getOpenedAndLoadedEditorBuffer() */

    /* Parse the file to populate the reference database.
     * Language is derived from filename extension by parseToCreateReferences(). */
    log_trace("LSP: Parsing file '%s'", buffer->fileName);
    startCompilationUnit();
    parseToCreateReferences(buffer->fileName);
    log_trace("LSP: Finished parsing file '%s'", buffer->fileName);
}


void handle_definition_request(JSON *request) {
    log_trace("LSP: Handling 'textDocument/definition'");

    JSON *params = get_json_item(request, "params");
    JSON *textDocument = get_json_item(params, "textDocument");
    char *uri = get_json_string_item(textDocument, "uri");
    JSON *position = get_json_item(params, "position");

    JSON *definition = findDefinition(uri, position);

    JSON *response = create_lsp_response(id_of_request(request), definition);

    send_message_and_delete(response);
}

void handle_cancel(JSON *notification) {
    // For now there is nothing that can be cancelled
}

void handle_shutdown(JSON *request) {
    log_trace("LSP: Handling 'shutdown'");

    JSON *response = create_lsp_message_with_id(id_of_request(request));
    cJSON_AddNullToObject(response, "result");

    send_message_and_delete(response);
}

void handle_exit(JSON *request) {
    log_trace("LSP: Handling 'exit'");
}

static JSON *create_error_response(JSON *request, int code, char *message) {
    JSON *response = create_lsp_message_with_id(id_of_request(request));
    JSON *error = cJSON_CreateObject();
    cJSON_AddNumberToObject(error, "code", code);
    cJSON_AddStringToObject(error, "message", message);
    cJSON_AddItemToObject(response, "error", error);

    return response;
}

void handle_method_not_found(JSON *request) {
    log_trace("LSP: Handling 'method not found'");

    JSON *response = create_error_response(request, -32601, "Method not found");

    send_message_and_delete(response);
}

void handle_invalid_request(JSON *request) {
    log_trace("LSP: Handling 'invalid request'");

    JSON *response = create_error_response(request, -32600, "Server has been shut down");

    send_message_and_delete(response);
}
