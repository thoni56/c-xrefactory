#include "lsp_adapter.h"

#include <stdio.h>
#include <string.h>

#include "editorbuffer.h"
#include "editormarker.h"
#include "head.h"
#include "filetable.h"
#include "json_utils.h"
#include "log.h"
#include "lsp_utils.h"
#include "position.h"
#include "referenceableitem.h"
#include "referenceableitemtable.h"
#include "usage.h"


/* Get the bare (source-level) name from a possibly qualified linkName */
static const char *bareNameOf(const char *linkName) {
    const char *bare = linkName;
    for (const char *p = linkName; *p != '\0'; p++) {
        if (*p == LINK_NAME_SEPARATOR || *p == LINK_NAME_COLLATE_SYMBOL)
            bare = p + 1;
    }
    return bare;
}

#define MAX_ITEMS_AT_THE_POSITION 100

/* The start of the identifier at the LSP position, as the native server finds it */
static Position positionOfTheIdentifierAt(char *filePath, int lspLine, int lspCharacter) {
    EditorBuffer *buffer = getOpenedAndLoadedEditorBuffer(filePath);
    if (buffer == NULL)
        return NO_POSITION;
    EditorMarker marker = {.buffer = buffer, .offset = 0};
    /* LSP lines are 0-based, c-xrefactory's 1-based, and both columns 0-based */
    moveEditorMarkerToLineAndColumn(&marker, lspLine + 1, lspCharacter);
    return positionOfIdentifierAtMarker(&marker);
}

JSON *findDefinition(const char *uri, JSON *positionJson) {
    ENTER();

    /* Extract LSP position parameters */
    JSON *lineJson = cJSON_GetObjectItem(positionJson, "line");
    JSON *characterJson = cJSON_GetObjectItem(positionJson, "character");

    if (!lineJson || !characterJson) {
        LEAVE();
        return NULL;
    }

    int lspLine = lineJson->valueint;
    int lspCharacter = characterJson->valueint;

    /* Convert URI to file path */
    char *filePath = uriToFilePath(uri);

    Position position = positionOfTheIdentifierAt(filePath, lspLine, lspCharacter);
    ReferenceableItem *items[MAX_ITEMS_AT_THE_POSITION];
    int count = 0;
    if (position.file != NO_FILE_NUMBER)
        count = referenceableItemsAt(position, items, MAX_ITEMS_AT_THE_POSITION);
    if (count == 0) {
        log_trace("findDefinition: No referenceable found at %s %d:%d", filePath, lspLine, lspCharacter);
        LEAVE();
        return NULL;
    }
    /* The first of the set, until the answer is a set of Locations */
    ReferenceableItem *item = items[0];

    /* Find the definition */
    Reference *reference = getDefinitionReference(item->references);
    if (reference == NULL) {
        log_trace("findDefinition: No definition or declaration");
        LEAVE();
        return NULL;
    }
    Position definition = reference->position;

    FileItem *fileItem = getFileItemWithFileNumber(definition.file);
    if (fileItem == NULL) {
        log_trace("findDefinition: Could not get file item for file number %d", definition.file);
        LEAVE();
        return NULL;
    }

    char *definitionFilePath = fileItem->name;

    /* Create URI from file path */
    char uri_buffer[1024];
    snprintf(uri_buffer, sizeof(uri_buffer), "file://%s", definitionFilePath);

    /* Create location JSON object */
    cJSON *location = cJSON_CreateObject();
    cJSON_AddStringToObject(location, "uri", uri_buffer);

    /* Add range spanning the entire identifier */
    /* Convert c-xrefactory line (1-based) to LSP line (0-based) */
    int lspDefLine = definition.line - 1;
    int lspDefStartCol = definition.col;
    int identifierLength = strlen(bareNameOf(item->linkName));
    int lspDefEndCol = lspDefStartCol + identifierLength;

    add_lsp_range(location, lspDefLine, lspDefStartCol, lspDefLine, lspDefEndCol);

    log_trace("findDefinition: Returning location at %s:%d:%d-%d", definitionFilePath, lspDefLine, lspDefStartCol, lspDefEndCol);

    LEAVE();
    return location;
}
