#include <cgreen/cgreen.h>
#include <cgreen/unit.h>

#include "referenceableitem.h"

#include "options.mock"
#include "misc.mock"
#include "commons.mock"
#include "filetable.mock"


Describe(ReferenceableItem);
BeforeEach(ReferenceableItem) {}
AfterEach(ReferenceableItem) {}


Ensure(ReferenceableItem, can_run_an_empty_test) {
}

Ensure(ReferenceableItem, a_declaring_file_is_where_an_item_is_defined_not_where_it_is_used) {
    Reference use = {.position = makePosition(5, 1, 0), .usage = UsageUsed, .next = NULL};
    Reference definition = {.position = makePosition(3, 1, 0), .usage = UsageDefined, .next = &use};
    ReferenceableItem item = makeReferenceableItem("used", TypeDefault, StorageExtern, VisibilityGlobal,
                                                   NO_FILE_NUMBER);
    item.references = &definition;
    ReferenceableItem *items[] = {&item};
    int fileNumbers[10];

    int fileCount = collectDeclaringFilesOf(items, 1, fileNumbers, 10);

    assert_that(fileCount, is_equal_to(1));
    assert_that(fileNumbers[0], is_equal_to(3));
}

Ensure(ReferenceableItem, a_file_that_both_declares_and_defines_an_item_is_given_once) {
    Reference definition = {.position = makePosition(3, 2, 0), .usage = UsageDefined, .next = NULL};
    Reference declaration = {.position = makePosition(3, 1, 0), .usage = UsageDeclared, .next = &definition};
    ReferenceableItem item = makeReferenceableItem("used", TypeDefault, StorageExtern, VisibilityGlobal,
                                                   NO_FILE_NUMBER);
    item.references = &declaration;
    ReferenceableItem *items[] = {&item};
    int fileNumbers[10];

    int fileCount = collectDeclaringFilesOf(items, 1, fileNumbers, 10);

    assert_that(fileCount, is_equal_to(1));
    assert_that(fileNumbers[0], is_equal_to(3));
}
