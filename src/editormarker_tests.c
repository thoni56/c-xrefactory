#include <cgreen/cgreen.h>
#include <cgreen/unit.h>

#include "editormarker.h"

#include "commons.mock"
#include "editorbuffer.mock"
#include "filetable.mock"
#include "misc.mock"
#include "ppc.mock"


Describe(EditorMarker);
BeforeEach(EditorMarker) {
    always_expect(getLanguageFor, will_return(LANG_C));
}
AfterEach(EditorMarker) {}

Ensure(EditorMarker, can_run_empty_test) {
}

/* The symbol at the cursor is looked up in the table by the position of its identifier, as
 * the parse gives it: the line from 1, and the column as bytes from the start of the line, from 0 */
Ensure(EditorMarker, gives_the_position_of_an_identifier_with_the_cursor_on_its_first_character) {
    EditorBuffer buffer = {.fileNumber = 42, .allocation = {.text = "foo(x);", .bufferSize = 7}};
    EditorMarker marker = {.buffer = &buffer, .offset = 0};

    Position position = positionOfIdentifierAtMarker(&marker);

    assert_that(position.file, is_equal_to(42));
    assert_that(position.line, is_equal_to(1));
    assert_that(position.col, is_equal_to(0));
}

/* A push on any character of an identifier finds it */
Ensure(EditorMarker, gives_the_position_of_an_identifier_with_the_cursor_on_a_later_character) {
    EditorBuffer buffer = {.fileNumber = 42, .allocation = {.text = "x = foo(x);", .bufferSize = 11}};
    EditorMarker marker = {.buffer = &buffer, .offset = 6};

    Position position = positionOfIdentifierAtMarker(&marker);

    assert_that(position.line, is_equal_to(1));
    assert_that(position.col, is_equal_to(4));
}

/* As in the parse, the character after an identifier does not find it */
Ensure(EditorMarker, gives_no_position_with_the_cursor_on_the_character_after_an_identifier) {
    EditorBuffer buffer = {.fileNumber = 42, .allocation = {.text = "x = foo(x);", .bufferSize = 11}};
    EditorMarker marker = {.buffer = &buffer, .offset = 7};

    Position position = positionOfIdentifierAtMarker(&marker);

    assert_that(position.file, is_equal_to(NO_FILE_NUMBER));
}

/* The lexer counts a tab as one byte in the column, so this has to */
Ensure(EditorMarker, gives_the_position_of_an_identifier_after_a_tab_on_a_later_line) {
    EditorBuffer buffer = {.fileNumber = 42, .allocation = {.text = "int x;\n\tfoo(x);", .bufferSize = 15}};
    EditorMarker marker = {.buffer = &buffer, .offset = 10};

    Position position = positionOfIdentifierAtMarker(&marker);

    assert_that(position.line, is_equal_to(2));
    assert_that(position.col, is_equal_to(1));
}

/* The lexer ends an identifier at a $ in C, so x$y is x, $ and y */
Ensure(EditorMarker, gives_the_position_of_the_identifier_after_a_dollar_in_c) {
    EditorBuffer buffer = {.fileName = "x.c", .fileNumber = 42, .allocation = {.text = "x$y = 1;", .bufferSize = 8}};
    EditorMarker marker = {.buffer = &buffer, .offset = 2};

    Position position = positionOfIdentifierAtMarker(&marker);

    assert_that(position.col, is_equal_to(2));
}

Ensure(EditorMarker, reverses_a_list_and_gives_its_new_head) {
    EditorMarkerList third  = {.next = NULL};
    EditorMarkerList second = {.next = &third};
    EditorMarkerList first  = {.next = &second};

    EditorMarkerList *reversed = reverseEditorMarkerList(&first);

    assert_that(reversed, is_equal_to(&third));
    assert_that(third.next, is_equal_to(&second));
    assert_that(second.next, is_equal_to(&first));
    assert_that(first.next, is_null);
}
