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

/* The symbol at the cursor is looked up in the table, so its reach can be the goal */
Ensure(ReferenceableItemTable, finds_the_item_with_a_reference_at_a_position) {
    Reference reference = {.position = {.file = 42, .line = 10, .col = 5}, .usage = UsageUsed};
    ReferenceableItem item = {.linkName = "alpha", .type = TypeDefault, .references = &reference};
    addToReferenceableItemTable(&item);
    ReferenceableItem *found[2];

    int count = referenceableItemsAt(reference.position, found, 2);

    assert_that(count, is_equal_to(1));
    assert_that(found[0], is_equal_to(&item));
}

/* E.g. a field that two passes see in two structs, which a push shows both of */
Ensure(ReferenceableItemTable, finds_every_item_with_a_reference_at_a_position) {
    Reference firstReference = {.position = {.file = 42, .line = 10, .col = 5}, .usage = UsageUsed};
    ReferenceableItem first = {.linkName = "a.x", .type = TypeDefault, .references = &firstReference};
    addToReferenceableItemTable(&first);
    Reference secondReference = {.position = {.file = 42, .line = 10, .col = 5}, .usage = UsageUsed};
    ReferenceableItem second = {.linkName = "b.x", .type = TypeDefault, .references = &secondReference};
    addToReferenceableItemTable(&second);
    ReferenceableItem *found[3];

    int count = referenceableItemsAt(firstReference.position, found, 3);

    assert_that(count, is_equal_to(2));
    assert_that(found[0] == &first || found[1] == &first);
    assert_that(found[0] == &second || found[1] == &second);
}

/* The cursor is on what the user sees, as in the parse, which selects visible usages only */
Ensure(ReferenceableItemTable, does_not_find_an_item_whose_reference_at_a_position_is_not_visible) {
    Reference reference = {.position = {.file = 42, .line = 10, .col = 5}, .usage = UsageNone};
    ReferenceableItem item = {.linkName = "alpha", .type = TypeDefault, .references = &reference};
    addToReferenceableItemTable(&item);
    ReferenceableItem *found[2];

    int count = referenceableItemsAt(reference.position, found, 2);

    assert_that(count, is_equal_to(0));
}

/* In MACRO(a, c) with #define MACRO(x, y) x##y, the c is both the pasted name ac and the
 * collation item a##c, and a push on the c goes to ac */
Ensure(ReferenceableItemTable, does_not_find_a_collation_item) {
    Reference pastedReference = {.position = {.file = 42, .line = 10, .col = 12}, .usage = UsageUsed};
    ReferenceableItem pasted = {.linkName = "ac", .type = TypeDefault, .references = &pastedReference};
    addToReferenceableItemTable(&pasted);
    Reference collationReference = {.position = {.file = 42, .line = 10, .col = 12}, .usage = UsageDefined};
    ReferenceableItem collation = {.linkName = "a##c", .type = TypeCppCollate,
                                   .references = &collationReference};
    addToReferenceableItemTable(&collation);
    ReferenceableItem *found[3];

    int count = referenceableItemsAt(pastedReference.position, found, 3);

    assert_that(count, is_equal_to(1));
    assert_that(found[0], is_equal_to(&pasted));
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
