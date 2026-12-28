#include "lsp_dispatcher.h"

#include <stdbool.h>
#include <string.h>
#include <stdio.h>

#include "json_utils.h"
#include "lsp_errors.h"
#include "lsp_handler.h"
#include "log.h"

typedef void (*Handler)(JSON *message);

typedef struct dispatchEntry {
    const char *method;
    Handler handler;
} DispatchEntry;

DispatchEntry dispatch[] = {
    {"initialize", handleInitialize},
    {"initialized", handleInitialized},
    {"shutdown", handleShutdown},
    {"exit", handleExit},

    {"textDocument/didOpen", handleDidOpen},
    {"textDocument/didChange", handleDidChange},
    {"textDocument/didClose", handleDidClose},
    {"textDocument/codeAction", handleCodeAction},
    {"textDocument/definition", handleDefinitionRequest},
    {"textDocument/references", handleReferencesRequest},
    {"workspace/executeCommand", handleExecuteCommand},

    {"$/cancelRequest", handleCancel}
};

#define ARRAY_SIZE(table) sizeof(table) / sizeof(table[0])

static bool shutdownRequested = false;

static LspReturnCode exit_return_code(void) {
    return shutdownRequested ? LSP_RETURN_EXIT : LSP_RETURN_EXIT_WITHOUT_SHUTDOWN;
}

LspReturnCode dispatchLspMessage(JSON *message) {

    const char *method = getJsonStringItem(message, "method");
    /* Without a method it is the client's response to a request from the server */
    if (method == NULL) {
        log_trace("LSP: Received a response");
        return LSP_RETURN_OK;
    }
    if (shutdownRequested && strcmp(method, "exit") != 0) {
        if (getJsonItem(message, "id") != NULL)
            handleInvalidRequest(message);
        return LSP_RETURN_OK;
    }
    for (int i=0; i < ARRAY_SIZE(dispatch); i++) {
        if (strcmp(method, dispatch[i].method) == 0) {
            log_trace("LSP: Dispatched '%s'", method);
            dispatch[i].handler(message);
            if (strcmp(method, "shutdown") == 0)
                shutdownRequested = true;
            if (strcmp(method, "exit") == 0)
                return exit_return_code();
            else
                return LSP_RETURN_OK;
        }
    }
    if (getJsonItem(message, "id") != NULL) {
        log_trace("LSP: Received unsupported request '%s'", method);
        handleMethodNotFound(message);
    } else
        log_trace("LSP: Received unsupported notification '%s'", method);
    return LSP_RETURN_ERROR_METHOD_NOT_FOUND;
}

LspReturnCode dispatchLspInputEnded(void) {
    log_trace("LSP: Input ended");
    return exit_return_code();
}
