#include "cpp_conditionals.h"

#include <string.h>

static bool isBlank(char c) {
    return c == ' ' || c == '\t';
}

/* "if" also covers "ifdef" and "ifndef" */
static char *conditionalDirectives[] = {"if", "elif", "else", "endif"};

static bool isConditionalDirective(char *directive) {
    while (isBlank(*directive))
        directive++;
    for (int i = 0; i < sizeof(conditionalDirectives) / sizeof(conditionalDirectives[0]); i++) {
        char *word = conditionalDirectives[i];
        if (strncmp(directive, word, strlen(word)) == 0)
            return true;
    }
    return false;
}

static bool isIndentation(bool atLineStart, char c) {
    return atLineStart && isBlank(c);
}

static bool startsConditionalLine(bool atLineStart, char *text) {
    return atLineStart && text[0] == '#' && isConditionalDirective(&text[1]);
}

bool containsCppConditional(char *text, int begin, int end) {
    bool atLineStart = true;
    for (int i = begin; i < end; i++) {
        if (startsConditionalLine(atLineStart, &text[i]))
            return true;
        if (!isIndentation(atLineStart, text[i]))
            atLineStart = text[i] == '\n';
    }
    return false;
}
