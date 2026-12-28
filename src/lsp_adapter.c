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
#include "server.h"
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

/* The cursor at the LSP position in the opened buffer, without a buffer if there is none */
static EditorMarker cursorAt(char *filePath, JSON *lspPosition) {
    EditorMarker cursor = {.buffer = NULL, .offset = 0};
    JSON *lineJson = cJSON_GetObjectItem(lspPosition, "line");
    JSON *characterJson = cJSON_GetObjectItem(lspPosition, "character");
    if (lineJson == NULL || characterJson == NULL)
        return cursor;

    EditorBuffer *buffer = getOpenedAndLoadedEditorBuffer(filePath);
    if (buffer == NULL)
        return cursor;
    cursor.buffer = buffer;
    /* LSP lines are 0-based, c-xrefactory's 1-based, and both columns 0-based */
    moveEditorMarkerToLineAndColumn(&cursor, lineJson->valueint + 1, characterJson->valueint);
    return cursor;
}

static cJSON *locationAt(char *linkName, Position position, FileItem *fileItem) {
    char *definitionFilePath = fileItem->name;

    /* Create URI from file path */
    char uri_buffer[1024];
    snprintf(uri_buffer, sizeof(uri_buffer), "file://%s", definitionFilePath);

    /* Create location JSON object */
    cJSON *location = cJSON_CreateObject();
    cJSON_AddStringToObject(location, "uri", uri_buffer);

    /* Add range spanning the entire identifier */
    /* Convert c-xrefactory line (1-based) to LSP line (0-based) */
    int line = position.line - 1;
    int startCol = position.col;
    int identifierLength = strlen(bareNameOf(linkName));
    int endCol = startCol + identifierLength;

    addLspRange(location, line, startCol, line, endCol);

    log_trace("%s: Returning location at %s:%d:%d-%d", __func__, definitionFilePath, line, startCol,
              endCol);

    return location;
}

/* The definition of the item, else its declaration, NULL if it has neither */
static cJSON *locationOfTheDefinitionOf(ReferenceableItem *item) {
    Reference *reference = getDefinitionReference(item->references);
    if (reference == NULL) {
        log_trace("%s: No definition or declaration", __func__);
        return NULL;
    }
    Position position = reference->position;

    FileItem *fileItem = getFileItemWithFileNumber(position.file);
    if (fileItem == NULL) {
        log_trace("%s: Could not get file item for file number %d", __func__, position.file);
        return NULL;
    }

    return locationAt(item->linkName, position, fileItem);
}

/* The answer is a set, its size decides: one item is a Location, several an array */
static JSON *locationsOfTheDefinitionsOf(ReferenceableItem *items[], int count) {
    if (count == 1)
        return locationOfTheDefinitionOf(items[0]);

    cJSON *locations = cJSON_CreateArray();
    for (int i = 0; i < count; i++) {
        cJSON *location = locationOfTheDefinitionOf(items[i]);
        if (location != NULL)
            cJSON_AddItemToArray(locations, location);
    }
    /* No definition is no answer, as for one item */
    if (cJSON_GetArraySize(locations) == 0) {
        cJSON_Delete(locations);
        return NULL;
    }
    return locations;
}

/* The items at the identifier at the LSP position, none if the document is not open */
static int itemsAtTheCursor(char *filePath, JSON *positionJson, ReferenceableItem *items[]) {
    EditorMarker cursor = cursorAt(filePath, positionJson);
    if (cursor.buffer == NULL)
        return 0;

    /* As the native push: the definition can be in a CU that nothing has parsed yet.
     * The LSP has no startup or request options, the project's come from its .c-xrefrc */
    ArgumentsVector noOptions = {0};
    Prerequisites *prerequisites = prepareTheKnowledgeFor(OP_BROWSE_PUSH, cursor.buffer->fileNumber,
                                                          cursor.offset, noOptions, noOptions, true, true);
    freePrerequisites(prerequisites);

    Position position = positionOfIdentifierAtMarker(&cursor);
    if (position.file == NO_FILE_NUMBER)
        return 0;
    return referenceableItemsAt(position, items, MAX_ITEMS_AT_A_POSITION);
}

JSON *findDefinition(const char *uri, JSON *positionJson) {
    ENTER();

    char *filePath = uriToFilePath(uri);
    ReferenceableItem *items[MAX_ITEMS_AT_A_POSITION];
    int count = itemsAtTheCursor(filePath, positionJson, items);
    if (count == 0) {
        log_trace("%s: No referenceable found in %s", __func__, filePath);
        LEAVE();
        return NULL;
    }

    JSON *answer = locationsOfTheDefinitionsOf(items, count);
    LEAVE();
    return answer;
}

/* The reference as a Location, NULL if its file is not known */
static cJSON *locationOfTheReference(char *linkName, Reference *reference) {
    FileItem *fileItem = getFileItemWithFileNumber(reference->position.file);
    if (fileItem == NULL) {
        log_trace("%s: Could not get file item for file number %d", __func__, reference->position.file);
        return NULL;
    }
    return locationAt(linkName, reference->position, fileItem);
}

static JSON *locationsOfTheReferencesOf(ReferenceableItem *items[], int count, bool includeDeclaration) {
    cJSON *locations = cJSON_CreateArray();
    for (int i = 0; i < count; i++) {
        for (Reference *r = items[i]->references; r != NULL; r = r->next) {
            if (!isVisibleUsage(r->usage))
                continue;
            if (!includeDeclaration && isDefinitionOrDeclarationUsage(r->usage))
                continue;
            cJSON *location = locationOfTheReference(items[i]->linkName, r);
            if (location != NULL)
                cJSON_AddItemToArray(locations, location);
        }
    }
    return locations;
}

JSON *findReferences(const char *uri, JSON *positionJson, bool includeDeclaration) {
    ENTER();

    char *filePath = uriToFilePath(uri);
    ReferenceableItem *items[MAX_ITEMS_AT_A_POSITION];
    int count = itemsAtTheCursor(filePath, positionJson, items);
    if (count == 0) {
        log_trace("%s: No referenceable found in %s", __func__, filePath);
        LEAVE();
        return NULL;
    }

    JSON *answer = locationsOfTheReferencesOf(items, count, includeDeclaration);
    LEAVE();
    return answer;
}
