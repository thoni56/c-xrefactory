#include "lsp_adapter.h"

/* Unittests */

#include <cgreen/cgreen.h>
#include <cgreen/constraint_syntax_helpers.h>
#include <cgreen/mocks.h>

#include "cJSON/cJSON.h"

#include "log.h"
#include "referenceableitem.h"
#include "usage.h"

#include "commons.mock"
#include "filetable.mock"
#include "reference.mock"


/* We need a custom mock for referenceableitemtable that actually invokes
 * the callback with our test data */
#include "referenceableitemtable.h"

ReferenceableItemTable referenceableItemTable;

/* Test fixture: the item that mapOver will yield to the callback */
static ReferenceableItem *testItem = NULL;

void mapOverReferenceableItemTableWithPointer(void (*fun)(ReferenceableItem *, void *), void *pointer) {
    if (testItem != NULL)
        fun(testItem, pointer);
}

/* Stubs for other referenceableitemtable functions (not used but needed by linker) */
void initReferenceableItemTable(int size) { (void)size; }


Describe(LspAdapter);
BeforeEach(LspAdapter) {
    log_set_level(LOG_ERROR);
    testItem = NULL;
}
AfterEach(LspAdapter) {}


Ensure(LspAdapter, findDefinition_returns_null_when_no_referenceable_at_position) {
    const char *uri = "file:///path/to/file.c";

    cJSON *position = cJSON_CreateObject();
    cJSON_AddNumberToObject(position, "line", 5);
    cJSON_AddNumberToObject(position, "character", 20);

    expect(getFileNumberFromFileName, will_return(1));

    /* No testItem set - mapOver yields nothing */

    cJSON *result = findDefinition(uri, position);

    assert_that(result, is_null);

    cJSON_Delete(position);
}

/* The definition is chosen by getDefinitionReference(), see reference_tests.c */
Ensure(LspAdapter, findDefinition_returns_the_location_of_the_definition) {
    const char *uri = "file:///project/source.c";

    cJSON *position = cJSON_CreateObject();
    cJSON_AddNumberToObject(position, "line", 5);
    cJSON_AddNumberToObject(position, "character", 20);

    /* The fake table finds the item by its reference at the cursor, line 6 = LSP line 5 + 1 */
    Reference use = {.position = {.file = 1, .line = 6, .col = 20}, .usage = UsageUsed};
    ReferenceableItem item = {.linkName = "symbol", .references = &use};
    testItem = &item;

    Reference definition = {.position = {.file = 42, .line = 2, .col = 6}, .usage = UsageDefined};
    FileItem definingFile = {.name = "/project/symbol.c"};

    expect(getFileNumberFromFileName, will_return(1));
    expect(getDefinitionReference, when(references, is_equal_to(&use)), will_return(&definition));
    expect(getFileItemWithFileNumber, when(fileNumber, is_equal_to(42)),
           will_return_by_value(definingFile, sizeof(definingFile)));

    cJSON *result = findDefinition(uri, position);

    assert_that(result, is_not_null);
    assert_that(cJSON_GetObjectItem(result, "uri")->valuestring, is_equal_to_string("file:///project/symbol.c"));
    cJSON *range = cJSON_GetObjectItem(result, "range");
    cJSON *start = cJSON_GetObjectItem(range, "start");
    cJSON *end = cJSON_GetObjectItem(range, "end");
    /* Line 2, column 6 is LSP line 1, character 6, and the end is 6 + strlen("symbol") */
    assert_that(cJSON_GetObjectItem(start, "line")->valueint, is_equal_to(1));
    assert_that(cJSON_GetObjectItem(start, "character")->valueint, is_equal_to(6));
    assert_that(cJSON_GetObjectItem(end, "line")->valueint, is_equal_to(1));
    assert_that(cJSON_GetObjectItem(end, "character")->valueint, is_equal_to(12));

    cJSON_Delete(position);
    cJSON_Delete(result);
}

Ensure(LspAdapter, findDefinition_returns_null_when_there_is_neither_definition_nor_declaration) {
    const char *uri = "file:///project/source.c";

    cJSON *position = cJSON_CreateObject();
    cJSON_AddNumberToObject(position, "line", 2);
    cJSON_AddNumberToObject(position, "character", 24);

    Reference use = {.position = {.file = 1, .line = 3, .col = 24}, .usage = UsageUsed};
    ReferenceableItem item = {.linkName = "undeclared", .references = &use};
    testItem = &item;

    expect(getFileNumberFromFileName, will_return(1));
    expect(getDefinitionReference, will_return(NULL));

    cJSON *result = findDefinition(uri, position);

    assert_that(result, is_null);

    cJSON_Delete(position);
}
