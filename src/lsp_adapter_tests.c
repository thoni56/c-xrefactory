#include "lsp_adapter.h"

/* Unittests */

#include <cgreen/cgreen.h>
#include <cgreen/constraint_syntax_helpers.h>
#include <cgreen/mocks.h>

#include "cJSON/cJSON.h"

#include "log.h"
#include "referenceableitem.h"
#include "server.h"
#include "usage.h"

#include "commons.mock"
#include "filetable.mock"
#include "reference.mock"


#include "editorbuffer.mock"
#include "editormarker.mock"
#include "freshness.mock"
#include "server.mock"

/* A fake referenceableItemsAt() that gives our test data, the table itself is not linked */
#include "referenceableitemtable.h"

ReferenceableItemTable referenceableItemTable;

/* Test fixture: the items found at the position of the identifier */
static ReferenceableItem *testItem = NULL;
static ReferenceableItem *secondTestItem = NULL;
static Position positionAskedFor;

int referenceableItemsAt(Position position, ReferenceableItem *items[], int max) {
    positionAskedFor = position;
    int count = 0;
    if (testItem != NULL && count < max)
        items[count++] = testItem;
    if (secondTestItem != NULL && count < max)
        items[count++] = secondTestItem;
    return count;
}

/* Stubs for other referenceableitemtable functions (not used but needed by linker) */
void initReferenceableItemTable(int size) { (void)size; }

static EditorBuffer buffer;
static Position identifierStart;
static EditorMarker cursor;
static char thePrerequisites; /* Only its address is used */

/* The adapter finds the identifier at the LSP position in the opened buffer, and the
 * knowledge is prepared as for a push at the cursor before the items there are looked up */
static void expect_the_identifier_at_the_cursor_to_start_at(Position start) {
    identifierStart = start;
    buffer.fileNumber = start.file;
    cursor = (EditorMarker){.buffer = &buffer, .offset = 42};
    expect(getOpenedAndLoadedEditorBuffer, will_return(&buffer));
    expect(moveEditorMarkerToLineAndColumn, will_set_contents_of_parameter(marker, &cursor, sizeof(cursor)));
    expect(prepareTheKnowledgeFor, when(operation, is_equal_to(OP_BROWSE_PUSH)),
           when(fileNumber, is_equal_to(start.file)), when(cursorOffset, is_equal_to(42)),
           will_return(&thePrerequisites));
    expect(freePrerequisites, when(prerequisites, is_equal_to(&thePrerequisites)));
    expect(positionOfIdentifierAtMarker, will_return(&identifierStart));
}


Describe(LspAdapter);
BeforeEach(LspAdapter) {
    log_set_level(LOG_ERROR);
    testItem = NULL;
    secondTestItem = NULL;
}
AfterEach(LspAdapter) {}


Ensure(LspAdapter, findDefinition_returns_null_when_no_referenceable_at_position) {
    const char *uri = "file:///path/to/file.c";

    cJSON *position = cJSON_CreateObject();
    cJSON_AddNumberToObject(position, "line", 5);
    cJSON_AddNumberToObject(position, "character", 20);

    expect_the_identifier_at_the_cursor_to_start_at((Position){.file = 1, .line = 6, .col = 18});

    /* No testItem set, so nothing is found at the position */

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

    Reference use = {.position = {.file = 1, .line = 6, .col = 18}, .usage = UsageUsed};
    ReferenceableItem item = {.linkName = "symbol", .references = &use};
    testItem = &item;

    Reference definition = {.position = {.file = 42, .line = 2, .col = 6}, .usage = UsageDefined};
    FileItem definingFile = {.name = "/project/symbol.c"};

    expect_the_identifier_at_the_cursor_to_start_at(use.position);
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

    expect_the_identifier_at_the_cursor_to_start_at(use.position);
    expect(getDefinitionReference, will_return(NULL));

    cJSON *result = findDefinition(uri, position);

    assert_that(result, is_null);

    cJSON_Delete(position);
}

/* The table is asked at the start of the identifier, not at the cursor in it */
Ensure(LspAdapter, findDefinition_looks_up_the_start_of_the_identifier_at_the_cursor) {
    cJSON *position = cJSON_CreateObject();
    cJSON_AddNumberToObject(position, "line", 5);
    cJSON_AddNumberToObject(position, "character", 21);

    Position start = {.file = 1, .line = 6, .col = 17};
    expect_the_identifier_at_the_cursor_to_start_at(start);

    findDefinition("file:///project/source.c", position);

    assert_that(positionsAreEqual(positionAskedFor, start));

    cJSON_Delete(position);
}

/* The definition can be in a CU that nothing has parsed, e.g. other.c including the header
 * that declares the symbol, so the knowledge is prepared as the native push does */
Ensure(LspAdapter, findDefinition_prepares_the_knowledge_as_for_a_push_at_the_cursor) {
    cJSON *position = cJSON_CreateObject();
    cJSON_AddNumberToObject(position, "line", 2);
    cJSON_AddNumberToObject(position, "character", 24);

    Reference use = {.position = {.file = 1, .line = 3, .col = 24}, .usage = UsageUsed};
    ReferenceableItem item = {.linkName = "counter", .references = &use};
    testItem = &item;

    expect_the_identifier_at_the_cursor_to_start_at(use.position);
    expect(getDefinitionReference, will_return(NULL));

    findDefinition("file:///project/source.c", position);

    cJSON_Delete(position);
}

/* A Yacc token is a grammar symbol in the .y file, and an enum constant in the header
 * Bison generates, so two items are at the position, and the answer is a Location for each */
Ensure(LspAdapter, findDefinition_returns_a_location_for_each_item_at_the_position) {
    cJSON *position = cJSON_CreateObject();
    cJSON_AddNumberToObject(position, "line", 4);
    cJSON_AddNumberToObject(position, "character", 6);

    Reference grammarUse = {.position = {.file = 1, .line = 5, .col = 6}, .usage = UsageUsed};
    ReferenceableItem grammarSymbol = {.linkName = "NUMBER", .references = &grammarUse};
    testItem = &grammarSymbol;
    Reference enumUse = {.position = {.file = 1, .line = 5, .col = 6}, .usage = UsageUsed};
    ReferenceableItem enumConstant = {.linkName = "NUMBER", .references = &enumUse};
    secondTestItem = &enumConstant;

    Reference tokenDeclaration = {.position = {.file = 1, .line = 1, .col = 7}, .usage = UsageDefined};
    FileItem grammarFile = {.name = "/project/grammar.y"};
    Reference enumDefinition = {.position = {.file = 2, .line = 3, .col = 17}, .usage = UsageDefined};
    FileItem generatedHeader = {.name = "/project/grammar.tab.h"};

    expect_the_identifier_at_the_cursor_to_start_at(grammarUse.position);
    expect(getDefinitionReference, when(references, is_equal_to(&grammarUse)), will_return(&tokenDeclaration));
    expect(getFileItemWithFileNumber, when(fileNumber, is_equal_to(1)),
           will_return_by_value(grammarFile, sizeof(grammarFile)));
    expect(getDefinitionReference, when(references, is_equal_to(&enumUse)), will_return(&enumDefinition));
    expect(getFileItemWithFileNumber, when(fileNumber, is_equal_to(2)),
           will_return_by_value(generatedHeader, sizeof(generatedHeader)));

    cJSON *result = findDefinition("file:///project/grammar.y", position);

    assert_that(cJSON_IsArray(result));
    assert_that(cJSON_GetArraySize(result), is_equal_to(2));
    assert_that(cJSON_GetObjectItem(cJSON_GetArrayItem(result, 0), "uri")->valuestring,
                is_equal_to_string("file:///project/grammar.y"));
    assert_that(cJSON_GetObjectItem(cJSON_GetArrayItem(result, 1), "uri")->valuestring,
                is_equal_to_string("file:///project/grammar.tab.h"));

    cJSON_Delete(position);
    cJSON_Delete(result);
}

Ensure(LspAdapter, findDefinition_returns_null_when_no_item_at_the_position_has_a_definition) {
    cJSON *position = cJSON_CreateObject();
    cJSON_AddNumberToObject(position, "line", 4);
    cJSON_AddNumberToObject(position, "character", 6);

    Reference grammarUse = {.position = {.file = 1, .line = 5, .col = 6}, .usage = UsageUsed};
    ReferenceableItem grammarSymbol = {.linkName = "NUMBER", .references = &grammarUse};
    testItem = &grammarSymbol;
    Reference enumUse = {.position = {.file = 1, .line = 5, .col = 6}, .usage = UsageUsed};
    ReferenceableItem enumConstant = {.linkName = "NUMBER", .references = &enumUse};
    secondTestItem = &enumConstant;

    expect_the_identifier_at_the_cursor_to_start_at(grammarUse.position);
    expect(getDefinitionReference, will_return(NULL));
    expect(getDefinitionReference, will_return(NULL));

    cJSON *result = findDefinition("file:///project/grammar.y", position);

    assert_that(result, is_null);

    cJSON_Delete(position);
    cJSON_Delete(result);
}

/* The definition can be in a CU that nothing has parsed, and so can the uses, so the
 * knowledge is prepared as for a push, and each reference of the item is a Location */
Ensure(LspAdapter, findReferences_returns_a_location_for_each_reference) {
    cJSON *position = cJSON_CreateObject();
    cJSON_AddNumberToObject(position, "line", 2);
    cJSON_AddNumberToObject(position, "character", 24);

    Reference use = {.position = {.file = 1, .line = 3, .col = 24}, .usage = UsageUsed};
    Reference definition = {.position = {.file = 3, .line = 2, .col = 4}, .usage = UsageDefined, .next = &use};
    Reference declaration = {.position = {.file = 2, .line = 1, .col = 11}, .usage = UsageDeclared,
                             .next = &definition};
    ReferenceableItem item = {.linkName = "counter", .references = &declaration};
    testItem = &item;

    FileItem header = {.name = "/project/counter.h"};
    FileItem definingFile = {.name = "/project/other.c"};
    FileItem usingFile = {.name = "/project/source.c"};

    expect_the_identifier_at_the_cursor_to_start_at(use.position);
    expect(getFileItemWithFileNumber, when(fileNumber, is_equal_to(2)),
           will_return_by_value(header, sizeof(header)));
    expect(getFileItemWithFileNumber, when(fileNumber, is_equal_to(3)),
           will_return_by_value(definingFile, sizeof(definingFile)));
    expect(getFileItemWithFileNumber, when(fileNumber, is_equal_to(1)),
           will_return_by_value(usingFile, sizeof(usingFile)));

    cJSON *result = findReferences("file:///project/source.c", position, true);

    assert_that(cJSON_IsArray(result));
    assert_that(cJSON_GetArraySize(result), is_equal_to(3));
    assert_that(cJSON_GetObjectItem(cJSON_GetArrayItem(result, 0), "uri")->valuestring,
                is_equal_to_string("file:///project/counter.h"));
    assert_that(cJSON_GetObjectItem(cJSON_GetArrayItem(result, 1), "uri")->valuestring,
                is_equal_to_string("file:///project/other.c"));
    assert_that(cJSON_GetObjectItem(cJSON_GetArrayItem(result, 2), "uri")->valuestring,
                is_equal_to_string("file:///project/source.c"));

    cJSON_Delete(position);
    cJSON_Delete(result);
}

/* As in the native browser, an invisible usage is no reference */
Ensure(LspAdapter, findReferences_leaves_out_an_invisible_usage) {
    cJSON *position = cJSON_CreateObject();
    cJSON_AddNumberToObject(position, "line", 2);
    cJSON_AddNumberToObject(position, "character", 24);

    Reference use = {.position = {.file = 1, .line = 3, .col = 24}, .usage = UsageUsed};
    Reference invisible = {.position = {.file = 2, .line = 1, .col = 0}, .usage = UsageNone, .next = &use};
    ReferenceableItem item = {.linkName = "counter", .references = &invisible};
    testItem = &item;

    FileItem usingFile = {.name = "/project/source.c"};

    expect_the_identifier_at_the_cursor_to_start_at(use.position);
    expect(getFileItemWithFileNumber, when(fileNumber, is_equal_to(1)),
           will_return_by_value(usingFile, sizeof(usingFile)));

    cJSON *result = findReferences("file:///project/source.c", position, true);

    assert_that(cJSON_GetArraySize(result), is_equal_to(1));

    cJSON_Delete(position);
    cJSON_Delete(result);
}

Ensure(LspAdapter, findReferences_without_the_declaration_leaves_out_the_declaration_and_the_definition) {
    cJSON *position = cJSON_CreateObject();
    cJSON_AddNumberToObject(position, "line", 2);
    cJSON_AddNumberToObject(position, "character", 24);

    Reference use = {.position = {.file = 1, .line = 3, .col = 24}, .usage = UsageUsed};
    Reference definition = {.position = {.file = 3, .line = 2, .col = 4}, .usage = UsageDefined, .next = &use};
    Reference declaration = {.position = {.file = 2, .line = 1, .col = 11}, .usage = UsageDeclared,
                             .next = &definition};
    ReferenceableItem item = {.linkName = "counter", .references = &declaration};
    testItem = &item;

    FileItem usingFile = {.name = "/project/source.c"};

    expect_the_identifier_at_the_cursor_to_start_at(use.position);
    expect(getFileItemWithFileNumber, when(fileNumber, is_equal_to(1)),
           will_return_by_value(usingFile, sizeof(usingFile)));

    cJSON *result = findReferences("file:///project/source.c", position, false);

    assert_that(cJSON_GetArraySize(result), is_equal_to(1));

    cJSON_Delete(position);
    cJSON_Delete(result);
}

/* The file numbers follow the order of the scan, which differs between file systems, so
 * the answer is sorted by file, as in the native browser */
Ensure(LspAdapter, findReferences_answers_in_file_order) {
    cJSON *position = cJSON_CreateObject();
    cJSON_AddNumberToObject(position, "line", 2);
    cJSON_AddNumberToObject(position, "character", 24);

    Reference declaration = {.position = {.file = 2, .line = 1, .col = 11}, .usage = UsageDeclared};
    Reference use = {.position = {.file = 1, .line = 3, .col = 24}, .usage = UsageUsed, .next = &declaration};
    ReferenceableItem item = {.linkName = "counter", .references = &use};
    testItem = &item;

    FileItem usingFile = {.name = "/project/source.c"};
    FileItem header = {.name = "/project/counter.h"};

    expect_the_identifier_at_the_cursor_to_start_at(use.position);
    expect(getFileItemWithFileNumber, when(fileNumber, is_equal_to(1)),
           will_return_by_value(usingFile, sizeof(usingFile)));
    expect(getFileItemWithFileNumber, when(fileNumber, is_equal_to(2)),
           will_return_by_value(header, sizeof(header)));

    cJSON *result = findReferences("file:///project/source.c", position, true);

    assert_that(cJSON_GetArraySize(result), is_equal_to(2));
    assert_that(cJSON_GetObjectItem(cJSON_GetArrayItem(result, 0), "uri")->valuestring,
                is_equal_to_string("file:///project/counter.h"));
    assert_that(cJSON_GetObjectItem(cJSON_GetArrayItem(result, 1), "uri")->valuestring,
                is_equal_to_string("file:///project/source.c"));

    cJSON_Delete(position);
    cJSON_Delete(result);
}
