#include "lsp_progress.h"

#include <stdio.h>

#include "json_utils.h"
#include "lsp_sender.h"


/* Each progress has a token of its own, which is also the id of its create request */
static int progressCount = 0;
static char token[32];

static JSON *createMessage(const char *method) {
    JSON *message = cJSON_CreateObject();
    addJsonString(message, "jsonrpc", "2.0");
    addJsonString(message, "method", method);
    return message;
}

/* The client answers, but only after the build, so the progress does not wait for it */
static void sendCreateRequest(void) {
    JSON *request = createMessage("window/workDoneProgress/create");
    addJsonString(request, "id", token);
    JSON *params = addJsonItem(request, "params");
    addJsonString(params, "token", token);
    sendMessageAndDelete(request);
}

static void sendProgress(const char *kind, const char *textName, const char *text) {
    JSON *notification = createMessage("$/progress");
    JSON *params = addJsonItem(notification, "params");
    addJsonString(params, "token", token);
    JSON *value = addJsonItem(params, "value");
    addJsonString(value, "kind", kind);
    addJsonString(value, textName, text);
    sendMessageAndDelete(notification);
}

static void started(const char *text) {
    snprintf(token, sizeof(token), "c-xref-progress-%d", ++progressCount);
    sendCreateRequest();
    sendProgress("begin", "title", text);
}

static void reported(const char *text) {
    sendProgress("report", "message", text);
}

static void finished(const char *text) {
    sendProgress("end", "message", text);
}

ProgressSink lspProgressSink = {
    .started = started,
    .reported = reported,
    .finished = finished,
};
