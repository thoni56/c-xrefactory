#include "lsp_sender.h"

#include <stdlib.h>
#include <string.h>

#include "json_utils.h"
#include "log.h"
#include "lsp_errors.h"


int sendMessageAndDelete(JSON *message) {
    char *messageString = printJson(message);
    log_trace("LSP: Sent message: '%s'", messageString);

    printf("Content-Length: %zu\r\n\r\n%s", strlen(messageString), messageString);
    fflush(stdout);

    free(messageString);
    deleteJson(message);

    return LSP_RETURN_OK;
}
