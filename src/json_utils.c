#include "json_utils.h"

#include <string.h>


/* ====================== LSP =================================== */

double idOfRequest(JSON *request) {
    return cJSON_GetObjectItem(request, "id")->valuedouble;
}

const char *getLspUriStringFromRequest(JSON *request) {
    cJSON *response_uri_item = cJSON_GetObjectItem(
        cJSON_GetObjectItem(cJSON_GetObjectItem(request, "params"), "textDocument"), "uri");
    return response_uri_item->valuestring;
}

JSON *createLspMessageWithId(double id) {
    cJSON *response = cJSON_CreateObject();
    cJSON_AddStringToObject(response, "jsonrpc", "2.0");
    cJSON_AddNumberToObject(response, "id", id);
    return response;
}

JSON *createLspResponse(double id, JSON *result) {
    cJSON *response = createLspMessageWithId(id);
    cJSON_AddItemToObject(response, "result", result != NULL ? result : cJSON_CreateNull());
    return response;
}

JSON *addLspAction(JSON *target, const char *title, const char *kind) {
    cJSON *action = cJSON_CreateObject();
    cJSON_AddItemToArray(target, action);
    cJSON_AddStringToObject(action, "title", title);
    cJSON_AddStringToObject(action, "kind", kind);
    return action;
}

JSON *addLspRange(JSON *target, int start_line, int start_character, int end_line, int end_character) {
    cJSON *range = cJSON_CreateObject();
    cJSON *start = cJSON_CreateObject();
    cJSON_AddNumberToObject(start, "line", start_line);
    cJSON_AddNumberToObject(start, "character", start_character);
    cJSON_AddItemToObject(range, "start", start);
    cJSON *end = cJSON_CreateObject();
    cJSON_AddNumberToObject(end, "line", end_line);
    cJSON_AddNumberToObject(end, "character", end_character);
    cJSON_AddItemToObject(range, "end", end);
    cJSON_AddItemToObject(target, "range", range);
    return range;
}

JSON *addLspNewText(JSON *target, const char *new_text) {
    return cJSON_AddStringToObject(target, "newText", new_text);
}

void getLspRangePositions(JSON *json, int *start_line, int *start_character, int *end_line, int *end_character) {
    JSON *range = cJSON_GetObjectItem(json, "range");
    JSON *start = cJSON_GetObjectItem(range, "start");
    JSON *end   = cJSON_GetObjectItem(range, "end");

    *start_line = cJSON_GetObjectItem(start, "line")->valueint;
    *start_character = cJSON_GetObjectItem(start, "character")->valueint;
    *end_line   = cJSON_GetObjectItem(end, "line")->valueint;
    *end_character   = cJSON_GetObjectItem(end, "character")->valueint;
}


/* ======================= JSON ================================== */

JSON *addJsonArrayAs(JSON *target, const char *name) {
    cJSON *array = cJSON_CreateArray();
    cJSON_AddItemToObject(target, name, array);
    return array;
}

JSON *addJsonObjectToArray(JSON *target) {
    cJSON *object = cJSON_CreateObject();
    cJSON_AddItemToArray(target, object);
    return object;
}

JSON *addJsonItem(JSON *target, const char *name) {
    cJSON *item = cJSON_CreateObject();
    cJSON_AddItemToObject(target, name, item);
    return item;
}

JSON *addJsonString(JSON *target, const char *name, const char *value) {
    return cJSON_AddStringToObject(target, name, value);
}

JSON *addJsonBool(JSON *target, const char *name, bool value) {
    return cJSON_AddBoolToObject(target, name, value);
}

JSON *getJsonItem(JSON *tree, const char *name) {
    return cJSON_GetObjectItem(tree, name);
}

char *getJsonStringItem(JSON *textDocument, const char *name) {
    return cJSON_GetStringValue(getJsonItem(textDocument, name));
}


/* =======================  UTILS  ============================== */

bool jsonEquals(const JSON *a, const JSON *b) {
    // Check for nulls or type mismatch
    if (a == NULL || b == NULL || a->type != b->type) {
        return false;
    }

    switch (a->type) {
        case cJSON_False:
        case cJSON_True:
            return true;  // Booleans are equal if they have the same type

        case cJSON_NULL:
            return true;  // NULLs are always equal

        case cJSON_Number:
            return a->valuedouble == b->valuedouble;

        case cJSON_String:
            return strcmp(a->valuestring, b->valuestring) == 0;

        case cJSON_Array: {
            const cJSON *a_item = a->child;
            const cJSON *b_item = b->child;
            while (a_item && b_item) {
                if (!jsonEquals(a_item, b_item)) {
                    return false;
                }
                a_item = a_item->next;
                b_item = b_item->next;
            }
            return a_item == NULL && b_item == NULL;  // Ensure arrays have the same length
        }

        case cJSON_Object: {
            const cJSON *a_item = NULL;
            cJSON_ArrayForEach(a_item, a) {
                const cJSON *b_item = cJSON_GetObjectItemCaseSensitive(b, a_item->string);
                if (!b_item || !jsonEquals(a_item, b_item)) {
                    return false;
                }
            }
            return true;
        }

        default:
            return false;  // Unsupported type
    }
}

JSON *parseJson(const char *string) {
    return cJSON_Parse(string);
}

char *printJson(JSON *tree) {
    return cJSON_PrintUnformatted(tree);
}

void deleteJson(JSON *tree) {
    cJSON_Delete(tree);
}
