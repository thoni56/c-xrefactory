#ifndef CJSON_UTILS_H_INCLUDED
#define CJSON_UTILS_H_INCLUDED

#include <stdbool.h>

#include "cJSON/cJSON.h"


typedef cJSON JSON;

extern double idOfRequest(JSON *request);
extern const char *getLspUriStringFromRequest(JSON *request);

/* Get start and end line/character from the "range" item in the JSON object */
extern void getLspRangePositions(JSON *json, int *start_line, int *start_character, int *end_line,
                                 int *end_character);

extern JSON *createLspMessageWithId(double id);
extern JSON *createLspResponse(double id, JSON *response);
extern JSON *addLspAction(JSON *target, const char *name, const char *kind);
extern JSON *addLspRange(JSON *target, int start_line, int start_character, int end_line, int end_character);
extern JSON *addLspNewText(JSON *target, const char *new_text);

extern JSON *addJsonArrayAs(JSON *target, const char *name);
extern JSON *addJsonItem(JSON *target, const char *name);
extern JSON *addJsonObjectToArray(JSON *target);
extern JSON *addJsonBool(JSON *target, const char *name, bool value);
extern JSON *addJsonString(JSON *target, const char *name, const char *value);

extern JSON *getJsonItem(JSON *tree, const char *name);
extern char *getJsonStringItem(JSON *textDocument, const char *name);

extern bool jsonEquals(const JSON *a, const JSON *b);
extern JSON *parseJson(const char *string);
extern char *printJson(JSON *tree);
extern void deleteJson(JSON *tree);

#endif
