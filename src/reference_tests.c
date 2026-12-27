#include "reference.h"

#include <cgreen/cgreen.h>
#include <cgreen/unit.h>

#include "commons.mock"
#include "filetable.mock"
#include "misc.mock"
#include "options.mock"
#include "parsing.mock"


Describe(ReferenceableItem);
BeforeEach(ReferenceableItem) {}
AfterEach(ReferenceableItem) {}


Ensure(ReferenceableItem, can_allocate_and_free_a_reference) {
    Reference *reference = newReference((Position){0,0,0}, UsageNone, NULL);
    free(reference);
}

Ensure(ReferenceableItem, reverses_a_list_and_gives_its_new_head) {
    Reference third  = {.next = NULL};
    Reference second = {.next = &third};
    Reference first  = {.next = &second};

    Reference *reversed = reverseReferenceList(&first);

    assert_that(reversed, is_equal_to(&third));
    assert_that(third.next, is_equal_to(&second));
    assert_that(second.next, is_equal_to(&first));
    assert_that(first.next, is_null);
}

Ensure(ReferenceableItem, gives_the_definition_before_a_declaration) {
    Reference definition  = {.usage = UsageDefined, .next = NULL};
    Reference declaration = {.usage = UsageDeclared, .next = &definition};
    Reference use         = {.usage = UsageUsed, .next = &declaration};

    assert_that(getDefinitionReference(&use), is_equal_to(&definition));
}

Ensure(ReferenceableItem, gives_the_declaration_when_there_is_no_definition) {
    Reference declaration = {.usage = UsageDeclared, .next = NULL};
    Reference use         = {.usage = UsageUsed, .next = &declaration};

    assert_that(getDefinitionReference(&use), is_equal_to(&declaration));
}

Ensure(ReferenceableItem, gives_no_definition_when_there_is_neither_definition_nor_declaration) {
    Reference use = {.usage = UsageUsed, .next = NULL};

    assert_that(getDefinitionReference(&use), is_null);
}
