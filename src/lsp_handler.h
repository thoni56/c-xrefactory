#ifndef LSP_HANDLER_H_INCLUDED
#define LSP_HANDLER_H_INCLUDED

#include "json_utils.h"

#include "position.h"

typedef struct lspPosition {
    int line;
    int character;
} LspPosition;

typedef struct lspLocation {
    char *uri;
    struct {
        Position start;
        Position end;
    } range;
} LspLocation;

/* Requests will *not* be deleted since they are allocated by caller */
extern void handleInitialize(JSON *request);
extern void handleInitialized(JSON *notification);
extern void handleDidOpen(JSON *notification);
extern void handleDidChange(JSON *notification);
extern void handleDidClose(JSON *notification);
extern void handleDefinitionRequest(JSON *request);
extern void handleReferencesRequest(JSON *request);
extern void handleCodeAction(JSON *request);
extern void handleExecuteCommand(JSON *request);
extern void handleCancel(JSON *notification);
extern void handleShutdown(JSON *request);
extern void handleExit(JSON *request);
extern void handleMethodNotFound(JSON *request);
extern void handleInvalidRequest(JSON *request);

#endif
