#include <cgreen/cgreen.h>
#include <cgreen/constraint_syntax_helpers.h>

#include "log.h"
#include "memory.h"

#include "referenceableitemtable.h"

#include "cxref.mock"
#include "commons.mock"
#include "stackmemory.mock"
#include "reference.mock"


Describe(ReferenceableItemTable);
BeforeEach(ReferenceableItemTable) {
    log_set_level(LOG_ERROR);
    initCxMemory(10000);
    initReferenceableItemTable(100);
}
AfterEach(ReferenceableItemTable) {}

Ensure(ReferenceableItemTable, will_return_minus_one_for_no_more_entries) {
    assert_that(getNextExistingReferenceableItem(0), is_equal_to(-1));
}

Ensure(ReferenceableItemTable, will_return_index_to_next_entry) {
    ReferenceableItem r = (ReferenceableItem){.linkName = "name"};

    int index = addToReferenceableItemTable(&r);
    assert_that(getNextExistingReferenceableItem(0), is_equal_to(index));
    assert_that(getNextExistingReferenceableItem(index + 1), is_equal_to(-1));
}

Ensure(ReferenceableItemTable, can_retrieve_item_using_index) {
    ReferenceableItem r = (ReferenceableItem){.linkName = "name"};

    int             index = addToReferenceableItemTable(&r);
    ReferenceableItem *item  = getReferenceableItem(index);
    assert_that(item->linkName, is_equal_to_string(r.linkName));
}

Ensure(ReferenceableItemTable, adds_a_reference_to_the_list_of_an_item) {
    ReferenceableItem item = {.linkName = "alpha"};
    Position position = {.file = 42, .line = 10, .col = 1};

    expect(addToReferenceList, when(list, is_equal_to(&item.references)));

    addReferenceToItem(&item, position, UsageUsed);
}

/* An item with references at line 1 and at the given line in file 42, whose last add was
 * the one at the given line. Each test runs in its own process, so file scope is safe. */
static Reference itsFirst, itsSecond;
static ReferenceableItem anItem;

static void itemWithAnAddAtLine(int line) {
    itsSecond = (Reference){.position = {.file = 42, .line = line, .col = 1}, .usage = UsageUsed};
    itsFirst = (Reference){.position = {.file = 42, .line = 1, .col = 1}, .usage = UsageUsed,
                           .next = &itsSecond};
    anItem = (ReferenceableItem){.linkName = "alpha", .type = TypeDefault, .references = &itsFirst};
    addToReferenceableItemTable(&anItem);

    expect(addToReferenceList, when(list, is_equal_to(&anItem.references)), will_return(&itsFirst.next));
    addReferenceToItem(&anItem, itsSecond.position, UsageUsed);
}

/* An item's references are sorted by position, and a CU mostly adds them in order, so an
 * add starts where the previous add in the item ended, not at the head */
Ensure(ReferenceableItemTable, starts_an_add_at_the_place_of_the_previous_add) {
    itemWithAnAddAtLine(10);

    expect(addToReferenceList, when(list, is_equal_to(&itsFirst.next)));
    addReferenceToItem(&anItem, (Position){.file = 42, .line = 20, .col = 1}, UsageUsed);
}

/* The references before the place of the last add are all before its position, so an add
 * before that position has to start at the head */
Ensure(ReferenceableItemTable, starts_an_add_before_the_previous_one_at_the_head) {
    itemWithAnAddAtLine(10);

    expect(addToReferenceList, when(list, is_equal_to(&anItem.references)));
    addReferenceToItem(&anItem, (Position){.file = 42, .line = 7, .col = 1}, UsageUsed);
}

/* A removal can unlink the reference that holds the place of the last add */
Ensure(ReferenceableItemTable, starts_an_add_after_a_removal_at_the_head) {
    itemWithAnAddAtLine(10);

    removeReferencesForFile(42);

    expect(addToReferenceList, when(list, is_equal_to(&anItem.references)));
    addReferenceToItem(&anItem, (Position){.file = 42, .line = 20, .col = 1}, UsageUsed);
}

Ensure(ReferenceableItemTable, starts_an_add_after_removing_every_reference_at_the_head) {
    itemWithAnAddAtLine(10);

    removeAllReferencesExceptIncludes();

    expect(addToReferenceList, when(list, is_equal_to(&anItem.references)));
    addReferenceToItem(&anItem, (Position){.file = 42, .line = 20, .col = 1}, UsageUsed);
}

Ensure(ReferenceableItemTable, removes_references_from_chained_items) {
    int SOME_FILE = 42;

    /* Use table size 1 to force hash collision - both items land in bucket 0 */
    initReferenceableItemTable(1);

    Reference ref1 = {.position = {.file = SOME_FILE, .line = 10, .col = 1}, .usage = UsageDefined};
    Reference *pointerToRef1 = &ref1;
    ReferenceableItem sym1 = {.linkName = "alpha"};
    addToReferenceableItemTable(&sym1);
    expect(addToReferenceList, will_set_contents_of_parameter(list, &pointerToRef1, sizeof(Reference *)));
    addReferenceToItem(&sym1, ref1.position, ref1.usage);

    Reference ref2 = {.position = {.file = SOME_FILE, .line = 20, .col = 1}, .usage = UsageDefined};
    Reference *pointerToRef2 = &ref2;
    ReferenceableItem sym2 = {.linkName = "beta"};
    addToReferenceableItemTable(&sym2);
    expect(addToReferenceList, will_set_contents_of_parameter(list, &pointerToRef2, sizeof(Reference *)));
    addReferenceToItem(&sym2, ref2.position, ref2.usage);

    removeReferencesForFile(SOME_FILE);

    assert_that(sym1.references, is_null);
    assert_that(sym2.references, is_null);
}

/* The removal walks the whole table, so a file that was never given a
 * reference is not walked for. This reference is linked in directly. */
Ensure(ReferenceableItemTable, does_not_walk_the_table_for_a_file_never_given_a_reference) {
    Reference reference = {.position = {.file = 42, .line = 10, .col = 1}, .usage = UsageDefined};
    ReferenceableItem item = {.linkName = "alpha", .references = &reference};
    addToReferenceableItemTable(&item);

    removeReferencesForFile(42);

    assert_that(item.references, is_equal_to(&reference));
}

/* A file's include references are edges of the include graph, which only the
 * parse gives for <...> includes */
Ensure(ReferenceableItemTable, can_remove_the_references_of_a_file_except_its_includes) {
    int SOME_FILE = 42;

    Reference symbolReference = {.position = {.file = SOME_FILE, .line = 10, .col = 1}, .usage = UsageDefined};
    ReferenceableItem symbol = {.linkName = "alpha", .type = TypeDefault, .references = &symbolReference};
    addToReferenceableItemTable(&symbol);

    Reference includeReference = {.position = {.file = SOME_FILE, .line = 1, .col = 1}, .usage = UsageUsed};
    ReferenceableItem include = {.linkName = "header.h", .type = TypeCppInclude, .includeFileNumber = 7,
                                 .references = &includeReference};
    addToReferenceableItemTable(&include);

    removeReferencesForFileExceptIncludes(SOME_FILE);

    assert_that(symbol.references, is_null);
    assert_that(include.references, is_equal_to(&includeReference));
}

/* A config change is a change of every file, and the include references stay
 * for the same reason as a changed CU's */
Ensure(ReferenceableItemTable, can_remove_every_reference_except_the_includes) {
    Reference firstReference = {.position = {.file = 42, .line = 10, .col = 1}, .usage = UsageDefined};
    ReferenceableItem first = {.linkName = "alpha", .type = TypeDefault, .references = &firstReference};
    addToReferenceableItemTable(&first);

    Reference secondReference = {.position = {.file = 43, .line = 3, .col = 1}, .usage = UsageUsed};
    ReferenceableItem second = {.linkName = "beta", .type = TypeDefault, .references = &secondReference};
    addToReferenceableItemTable(&second);

    Reference includeReference = {.position = {.file = 42, .line = 1, .col = 1}, .usage = UsageUsed};
    ReferenceableItem include = {.linkName = "header.h", .type = TypeCppInclude, .includeFileNumber = 7,
                                 .references = &includeReference};
    addToReferenceableItemTable(&include);

    removeAllReferencesExceptIncludes();

    assert_that(first.references, is_null);
    assert_that(second.references, is_null);
    assert_that(include.references, is_equal_to(&includeReference));
}
