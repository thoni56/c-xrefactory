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
#include "lsp_progress.h"
#include "lsp_sender.h"
#include "options.h"
#include "startup.h"
#include "parsing.h"
#include "progress.h"
#include "timestamp.h"

static char *filenameFromUri(const char *uri) {
    char *uri_prefix = "file://";
    if (strncmp(uri, uri_prefix, strlen(uri_prefix)) == 0)
        return (char *)&uri[strlen(uri_prefix)];
    else
        return NULL;
}

void handleInitialize(JSON *request) {
    log_trace("LSP: Handling 'initialize'");

    JSON *response = createLspMessageWithId(idOfRequest(request));

    JSON *result = addJsonItem(response, "result");
    JSON *capabilities = addJsonItem(result, "capabilities");
    //addJsonBool(capabilities, "codeActionProvider", true);
    addJsonBool(capabilities, "definitionProvider", true);
    addJsonBool(capabilities, "referencesProvider", true);
    cJSON_AddNumberToObject(capabilities, "textDocumentSync", 1); /* TextDocumentSyncKind.Full */
    addJsonString(capabilities, "positionEncoding", "utf-8");

    /* The same task entry initialisations as the native server */
    totalTaskEntryInitialisations();

    /* Initialize parsing subsystem */
    initializeParsingSubsystem();

    sendMessageAndDelete(response);

    JSON *clientCapabilities = getJsonItem(getJsonItem(request, "params"), "capabilities");
    if (cJSON_IsTrue(getJsonItem(getJsonItem(clientCapabilities, "window"), "workDoneProgress")))
        setProgressSink(&lspProgressSink);
}

void handleInitialized(JSON *notification) {
    /* Just ignore it for now... */
}

/* What code actions are available at this location? */
void handleCodeAction(JSON *request) {
    log_trace("LSP: Handling 'textDocument/codeAction'");

    JSON *response = createLspMessageWithId(idOfRequest(request));

    JSON *actions = addJsonArrayAs(response, "result");

    addLspAction(actions, "Noop Action", "quickfix");

    JSON *insert_dummy_text_action = addLspAction(actions, "Insert Dummy Text", "quickfix");

    JSON *edit = addJsonItem(insert_dummy_text_action, "edit");
    JSON *changes = addJsonItem(edit, "changes");

    JSON *uri = addJsonArrayAs(changes, getLspUriStringFromRequest(request));
    JSON *change = addJsonObjectToArray(uri);

    JSON *params = getJsonItem(request, "params");

    int startLine, startCharacter, endLine, endCharacter;
    getLspRangePositions(params, &startLine, &startCharacter, &endLine, &endCharacter);

    addLspRange(change, startLine, startCharacter, endLine, endCharacter);

    addLspNewText(change, "Dummy Text");

    sendMessageAndDelete(response);
}

void handleExecuteCommand(JSON *request) {
    log_trace("LSP: Handling 'workspace/executeCommand'");

    JSON *params = getJsonItem(request, "params");
    const JSON *command = getJsonItem(params, "command");
    const char *cmd = command->valuestring;

    if (command && strcmp(cmd, "dummyCommand") == 0) {
        log_info("LSP: Executing dummy command");
        // Perform some action or return a result
    }

    JSON *response = cJSON_CreateNull();
    sendMessageAndDelete(response);
}

/* An error from a notification has no response to go in, so the client shows it */
static void showErrorMessage(const char *text) {
    JSON *message = cJSON_CreateObject();
    addJsonString(message, "jsonrpc", "2.0");
    addJsonString(message, "method", "window/showMessage");
    JSON *params = addJsonItem(message, "params");
    cJSON_AddNumberToObject(params, "type", 1); /* MessageType.Error */
    addJsonString(params, "message", text);
    sendMessageAndDelete(message);
}

static bool projectIsSetUp = false;

void handleDidOpen(JSON *notification) {
    log_trace("LSP: Handling 'textDocument/didOpen'");

    JSON *params = getJsonItem(notification, "params");

    JSON *textDocument = getJsonItem(params, "textDocument");
    const char *uri = getJsonStringItem(textDocument, "uri");
    const char *text = getJsonStringItem(textDocument, "text");

    log_trace("LSP: Opened file '%s', text = '%s'", uri, text);

    char *fileName = filenameFromUri(uri);
    if (!projectIsSetUp) {
        ArgumentsVector noArguments = {0};
        /* The project is the one whose .c-xrefrc is found upwards from the file, as in
         * the native server, not the client's rootUri */
        if (!setUpProject(fileName, noArguments, noArguments)) {
            showErrorMessage(NO_PROJECT_CONFIGURATION_MESSAGE);
            return;
        }
        projectIsSetUp = true;
        /* The config's options start from the presets, and the parser needs the mode */
        options.mode = ServerMode;
    }
    EditorBuffer *buffer = createNewEditorBuffer(fileName, NULL, fileTimestampNow(), strlen(text));
    /* Held, as a -preload, and kept by each request until didClose */
    buffer->opened = true;
    buffer->keptThisRequest = true;

    loadTextIntoEditorBuffer(buffer, fileTimestampNow(), text);
}

void handleDidChange(JSON *notification) {
    log_trace("LSP: Handling 'textDocument/didChange'");

    JSON *params = getJsonItem(notification, "params");
    JSON *textDocument = getJsonItem(params, "textDocument");
    const char *uri = getJsonStringItem(textDocument, "uri");

    /* With full sync the last change has the whole text */
    JSON *contentChanges = getJsonItem(params, "contentChanges");
    JSON *lastChange = cJSON_GetArrayItem(contentChanges, cJSON_GetArraySize(contentChanges) - 1);
    const char *text = getJsonStringItem(lastChange, "text");

    char *fileName = filenameFromUri(uri);
    EditorBuffer *buffer = getOpenedAndLoadedEditorBuffer(fileName);
    if (buffer == NULL) /* Its didOpen was refused */
        return;

    loadTextIntoEditorBuffer(buffer, fileTimestampNow(), text);
}

void handleDidClose(JSON *notification) {
    log_trace("LSP: Handling 'textDocument/didClose'");

    JSON *params = getJsonItem(notification, "params");
    JSON *textDocument = getJsonItem(params, "textDocument");
    const char *uri = getJsonStringItem(textDocument, "uri");

    /* No longer kept, so the next request releases it, and reads the file from disk */
    EditorBuffer *buffer = getOpenedAndLoadedEditorBuffer(filenameFromUri(uri));
    if (buffer == NULL) /* Its didOpen was refused */
        return;
    buffer->keptThisRequest = false;
}

static void getUriAndPosition(JSON *params, char **uri, JSON **position) {
    JSON *textDocument = getJsonItem(params, "textDocument");
    *uri = getJsonStringItem(textDocument, "uri");
    *position = getJsonItem(params, "position");
}

void handleDefinitionRequest(JSON *request) {
    log_trace("LSP: Handling 'textDocument/definition'");

    JSON *params = getJsonItem(request, "params");

    char *uri;
    JSON *position;
    getUriAndPosition(params, &uri, &position);

    JSON *definition = findDefinition(uri, position);

    JSON *response = createLspResponse(idOfRequest(request), definition);

    sendMessageAndDelete(response);
}

void handleReferencesRequest(JSON *request) {
    log_trace("LSP: Handling 'textDocument/references'");

    JSON *params = getJsonItem(request, "params");

    char *uri;
    JSON *position;
    getUriAndPosition(params, &uri, &position);

    JSON *context = getJsonItem(params, "context");
    bool includeDeclaration = !cJSON_IsFalse(getJsonItem(context, "includeDeclaration"));

    JSON *references = findReferences(uri, position, includeDeclaration);

    JSON *response = createLspResponse(idOfRequest(request), references);

    sendMessageAndDelete(response);
}

void handleCancel(JSON *notification) {
    // For now there is nothing that can be cancelled
}

void handleShutdown(JSON *request) {
    log_trace("LSP: Handling 'shutdown'");

    JSON *response = createLspMessageWithId(idOfRequest(request));
    cJSON_AddNullToObject(response, "result");

    sendMessageAndDelete(response);
}

void handleExit(JSON *request) {
    log_trace("LSP: Handling 'exit'");
}

static JSON *createErrorResponse(JSON *request, int code, char *message) {
    JSON *response = createLspMessageWithId(idOfRequest(request));
    JSON *error = cJSON_CreateObject();
    cJSON_AddNumberToObject(error, "code", code);
    cJSON_AddStringToObject(error, "message", message);
    cJSON_AddItemToObject(response, "error", error);

    return response;
}

void handleMethodNotFound(JSON *request) {
    log_trace("LSP: Handling 'method not found'");

    JSON *response = createErrorResponse(request, -32601, "Method not found");

    sendMessageAndDelete(response);
}

void handleInvalidRequest(JSON *request) {
    log_trace("LSP: Handling 'invalid request'");

    JSON *response = createErrorResponse(request, -32600, "Server has been shut down");

    sendMessageAndDelete(response);
}
