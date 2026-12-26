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
