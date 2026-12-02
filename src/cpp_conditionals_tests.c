#include <cgreen/cgreen.h>

#include <string.h>

#include "cpp_conditionals.h"


Describe(CppConditionals);
BeforeEach(CppConditionals) {}
AfterEach(CppConditionals) {}

Ensure(CppConditionals, finds_none_in_plain_code) {
    char *text = "int r = 0;\nr = a * 2;\n";
    assert_that(containsCppConditional(text, 0, strlen(text)), is_false);
}

Ensure(CppConditionals, finds_an_ifdef_line) {
    char *text = "int r = 0;\n#ifdef PASS2\nr = a * 2;\n#endif\n";
    assert_that(containsCppConditional(text, 0, strlen(text)), is_true);
}

Ensure(CppConditionals, does_not_count_an_include_line) {
    char *text = "#include \"x.h\"\nint r = 0;\n";
    assert_that(containsCppConditional(text, 0, strlen(text)), is_false);
}

Ensure(CppConditionals, finds_a_conditional_with_blanks_around_the_hash) {
    char *text = "int r = 0;\n  # \tifdef PASS2\n";
    assert_that(containsCppConditional(text, 0, strlen(text)), is_true);
}

Ensure(CppConditionals, finds_else_elif_and_endif_on_their_own) {
    assert_that(containsCppConditional("#else\n", 0, 6), is_true);
    assert_that(containsCppConditional("#elif X\n", 0, 8), is_true);
    assert_that(containsCppConditional("#endif\n", 0, 7), is_true);
}

Ensure(CppConditionals, does_not_see_conditionals_outside_the_range) {
    char *text = "#ifdef A\nint r = 0;\n#endif\n";
    int begin = strlen("#ifdef A\n");
    int end = begin + strlen("int r = 0;\n");
    assert_that(containsCppConditional(text, begin, end), is_false);
}
