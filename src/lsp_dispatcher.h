#ifndef LSP_DISPATCHER_H_INCLUDED
#define LSP_DISPATCHER_H_INCLUDED

#include "lsp_errors.h"
#include "json_utils.h"


/**
 * @brief Dispatches the incoming request to the correct handler
 *
 * @param[in] request - The incoming request in JSON format, will *not* be deleted
 */
extern LspReturnCode dispatchLspMessage(JSON *request);

/**
 * @brief What it means that the input ended, which is the client exiting
 */
extern LspReturnCode dispatchLspInputEnded(void);

#endif
