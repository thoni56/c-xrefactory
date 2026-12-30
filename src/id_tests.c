#include <cgreen/cgreen.h>

#include "id.h"

/* Dependencies: */
#include "cxref.mock"
#include "globals.mock"
#include "commons.mock"
#include "stackmemory.h"


Describe(Id);
BeforeEach(Id) {
    initOuterCodeBlock();
}
AfterEach(Id) {}

Ensure(Id, can_run_empty_test) {
}

/* The lexer's rule, which the cursor follows too */
Ensure(Id, takes_letters_digits_and_underscore_as_identifier_characters) {
    assert_that(isIdentifierCharacter('a'));
    assert_that(isIdentifierCharacter('Z'));
    assert_that(isIdentifierCharacter('7'));
    assert_that(isIdentifierCharacter('_'));
    assert_that(!isIdentifierCharacter('('));
}

/* E.g. $$ and $1 in a yacc action, and x$y in C, as GCC and Clang allow */
Ensure(Id, takes_a_dollar_as_an_identifier_character) {
    assert_that(isIdentifierCharacter('$'));
}
