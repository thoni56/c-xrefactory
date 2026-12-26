#include <cgreen/cgreen.h>
#include <cgreen/mocks.h>

#include "globals.h"
#include "parsing.h"
#include "position.h"
#include "semact.h"

#include "commons.mock"
#include "counters.mock"
#include "cxfile.mock"
#include "cxref.mock"
#include "editor.mock"
#include "filedescriptor.mock"
#include "filetable.mock"
#include "globals.mock"
#include "misc.mock"
#include "options.mock"
#include "parsing.mock"
#include "symbol.mock"
#include "symboltable.mock"
#include "typemodifier.mock"
#include "yylex.mock"


Describe(Semact);
BeforeEach(Semact) {}
AfterEach(Semact) {}

Ensure(Semact, can_generate_message_for_no_such_field) {
    expect(parsingMessage, when(message, is_equal_to_string("Field/member 'field' not found")));
    noSuchMemberError("field");
}

Ensure(Semact, can_capture_positions_for_empty_parameter_list) {
    /*
      | declarator2 '(' ')'                               {
        handleDeclaratorParamPositions($1.data, &$2.data, NULL, &$3.data, 0);
    */

    /* void function() ... */
    Symbol symbol = {.position = {.file=42, .line = 5, .col = 12}};
    Position lpar = {.file = 42, .line = 5, .col = 20};
    Position rpar = {.file = 42, .line = 5, .col = 21};

    parsingConfig.purpose = PARSE_TO_TRACK_PARAMETERS;
    parsingConfig.positionOfSelectedReference = symbol.position;
    /* No position list (commas) for no parameters */
    handleDeclaratorParamPositions(&symbol, lpar, NULL, rpar, false, false);

    assert_that(positionsAreEqual(parsingResult.parameterList.begin, lpar));
    assert_that(positionsAreEqual(parsingResult.parameterList.end, lpar));
    assert_that(!parsingResult.parameterList.isVoid);
    assert_that(parsingResult.parameterList.count, is_equal_to(0));
}

Ensure(Semact, can_capture_positions_for_one_parameter) {
    /* void function(int arg) ... */
    Symbol symbol = {.position = {.file=42, .line = 5, .col = 12}};
    Position lpar = {.file = 42, .line = 5, .col = 20};
    Position rpar = {.file = 42, .line = 5, .col = 28};

    parsingConfig.purpose = PARSE_TO_TRACK_PARAMETERS;
    parsingConfig.targetParameterIndex = 1;
    parsingConfig.positionOfSelectedReference = symbol.position;
    handleDeclaratorParamPositions(&symbol, lpar, NULL, rpar, true, false);

    assert_that(positionsAreEqual(parsingResult.parameterList.begin, lpar));
    assert_that(positionsAreEqual(parsingResult.parameterList.end, rpar));
    assert_that(!parsingResult.parameterList.isVoid);
    assert_that(parsingResult.parameterList.count, is_equal_to(1));
}

Ensure(Semact, can_capture_positions_for_two_parameters) {
    /* void function(int arg, char *string) ... */
    Symbol symbol = {.position = {.file=42, .line = 5, .col = 12}};
    Position lpar = {.file = 42, .line = 5, .col = 20};
    Position rpar = {.file = 42, .line = 5, .col = 42};
    Position comma = {.file = 5, .line = 5, .col = 28};
    PositionList commas = { .position = comma, .next = NULL };

    parsingConfig.purpose = PARSE_TO_TRACK_PARAMETERS;
    parsingConfig.targetParameterIndex = 1;
    parsingConfig.positionOfSelectedReference = symbol.position;

    handleDeclaratorParamPositions(&symbol, lpar, &commas, rpar, true, false);
    assert_that(positionsAreEqual(parsingResult.parameterList.begin, lpar));
    assert_that(positionsAreEqual(parsingResult.parameterList.end, comma));
    assert_that(!parsingResult.parameterList.isVoid);
    assert_that(parsingResult.parameterList.count, is_equal_to(2));
}

Ensure(Semact, can_capture_positions_for_void_parameter_list) {
    /* void function(void) ... */
    Symbol symbol = {.position = {.file=42, .line = 5, .col = 12}};
    Position lpar = {.file = 42, .line = 5, .col = 20};
    Position rpar = {.file = 42, .line = 5, .col = 25};

    parsingConfig.purpose = PARSE_TO_TRACK_PARAMETERS;
    parsingConfig.targetParameterIndex = 1;
    parsingConfig.positionOfSelectedReference = symbol.position;

    handleDeclaratorParamPositions(&symbol, lpar, NULL, rpar, true, true);
    assert_that(positionsAreEqual(parsingResult.parameterList.begin, lpar));
    assert_that(positionsAreEqual(parsingResult.parameterList.end, rpar));
    assert_that(parsingResult.parameterList.isVoid);
    assert_that(parsingResult.parameterList.count, is_equal_to(0));
}
