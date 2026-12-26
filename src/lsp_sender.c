#include "lsp_sender.h"

#include <stdlib.h>
#include <string.h>

#include "json_utils.h"
#include "log.h"
#include "lsp_errors.h"


int send_message_and_delete(JSON *message) {
    char *message_string = print_json(message);
    log_trace("LSP: Sent message: '%s'", message_string);

    printf("Content-Length: %zu\r\n\r\n%s", strlen(message_string), message_string);
    fflush(stdout);

    free(message_string);
    delete_json(message);

    return LSP_RETURN_OK;
}
