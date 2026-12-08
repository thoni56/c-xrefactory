#include "yylex.h"

/* Unittests */

#include <cgreen/cgreen.h>
#include <cgreen/constraint_syntax_helpers.h>

#include "constants.h"
#include "lexem.h"
#include "lexembuffer.h"
#include "memory.h"
#include "position.h"

/* Declare protected functions for testing */
void processDefineDirective(bool hasArguments);
void processLineDirective(void);
void processIncludeDirective(Position includePosition, bool include_next);

#include "filedescriptor.h"
#include "filetable.h"
#include "lexemstream.h"
#include "log.h"
#include "macroargumenttable.h"
#include "stackmemory.h"
#include "symboltable.h"

#include "c_parser.mock"
#include "characterreader.mock"
#include "commons.mock"
#include "cppexp_parser.mock"
#include "cxfile.mock"
#include "cxref.mock"
#include "editor.mock"
#include "editorbuffer.mock"
#include "extract.mock"
#include "fileio.mock"
#include "globals.mock"
#include "lexem.mock"
#include "lexer.mock"
#include "misc.mock"
#include "options.mock"
#include "parsers.mock"
#include "parsing.mock"
#include "reference.mock"
#include "referenceableitemtable.mock"
#include "semact.mock"
#include "yacc_parser.mock"


Describe(Yylex);
static ContentToken anyContentToken = {.hash = 7};

BeforeEach(Yylex) {
    log_set_level(LOG_ERROR);
    initOuterCodeBlock();

    allocateMacroArgumentTable(MAX_MACRO_ARGS);
    initFileTable(100);

    initSymbolTable(100);

    memoryInit(&ppmMemory, "", PreprocessorMemorySize);

    always_expect(initCharacterBuffer);
    always_expect(editorFileExists, will_return(false));
    always_expect(editorContentTokenOf, will_return(&anyContentToken));
}
AfterEach(Yylex) {}


static void setup_lexBuffer_for_reading_identifier(void *data) {
    char *lexemStreamP = currentFile.lexemBuffer.lexemStream;

    /* TODO: yylex does a lot of fishy stuff with the lexems instead
     * of using a LexemBuffer, so here we do as yylex does, although
     * mis-using the LexemBuffer interface */
    putLexemCodeAndAdvance(&lexemStreamP, IDENTIFIER);

    strcpy(lexemStreamP, currentFile.characterBuffer.chars);
    /* TODO: WTF This is mostly guesswork, no idea if this is how they are connected... */
    *strchr(&currentFile.lexemBuffer.lexemStream[2], ' ') = '\0';
    currentFile.lexemBuffer.read                          = currentFile.lexemBuffer.lexemStream;
    currentFile.lexemBuffer.write                         = strchr(currentFile.lexemBuffer.lexemStream, '\0');
}

Ensure(Yylex, add_a_cpp_definition_to_the_symbol_table) {
#define DEFINE "__x86_64__"
    FILE *some_file = (FILE *)0x46246546;
    char *definition = (char *)malloc(strlen(DEFINE) + 1);
    strcpy(definition, DEFINE);

    expect(buildLexemFromCharacters, when(buffer, is_equal_to(&currentFile.lexemBuffer)), will_return(true),
           with_side_effect(setup_lexBuffer_for_reading_identifier, NULL));
    expect(setGlobalFileDepNames, when(iname, is_equal_to_string(definition)),
           will_set_contents_of_parameter(pp_name, &definition, sizeof(char *)));
    expect(buildLexemFromCharacters, when(buffer, is_equal_to(&currentFile.lexemBuffer)), will_return(false));

    /* This is the confirmation that there is a symbol p with a
     * field with name equal to DEFINE
     */
    expect(handleFoundSymbolReference, when(symbol_name, is_equal_to_string(DEFINE)));

    /* If the define does not have a body, add the value of "1" */
    initInput(some_file, NULL, "__x86_64__ 1", NULL);

    currentFile.lineNumber = 1;
    processDefineDirective(false);
}

Ensure(Yylex, can_handle_a_line_directive_without_number) {
    expect(buildLexemFromCharacters, when(buffer, is_equal_to(&currentFile.lexemBuffer)), will_return(false));

    initInput(NULL, NULL, "", NULL);
    currentFile.lineNumber = 1;
    processLineDirective();
    /* No asserts, only for execution of END_OF_FILE_EXCEPTION in #line directive */
}

#if CGREEN_VERSION_MINOR < 5
#include "cgreen_capture_parameter.c"
#endif

Ensure(Yylex, can_process_include_directive) {
    Position position     = (Position){1, 2, 3};
    FILE     file;
    char     lexem_stream[100];

    lexem_stream[0] = (unsigned)STRING_LITERAL%256;
    lexem_stream[1] = STRING_LITERAL/256;
    strcpy(&lexem_stream[2], "\"include.h");

    strcpy(currentFile.lexemBuffer.lexemStream, lexem_stream);
    currentFile.lexemBuffer.read = currentFile.lexemBuffer.lexemStream;
    currentFile.lexemBuffer.write  = currentFile.lexemBuffer.lexemStream + strlen(lexem_stream);

    initInput(NULL, NULL, "", NULL);
    currentInput.write = currentInput.begin + strlen(lexem_stream);

    expect(extractPathInto, will_set_contents_of_parameter(dest, "some/path", 10));
    always_expect(normalizeFileName_static, will_return("some/path/include.h"));

    /* Editor does not have the file open... */
    expect(findOrCreateAndLoadEditorBufferForFile, when(fileName, is_equal_to_string("some/path/include.h")),
           will_return(NULL));
    /* ... so open it directly */
    expect(openFile, when(fileName, is_equal_to_string("some/path/include.h")), will_return(&file));

    /* Finally ensure that the include file is added as a reference */
    expect(handleFoundSymbolReference, when(symbol_name, is_equal_to_string(LINK_NAME_INCLUDE_REFS)),
           times(2)); /* Don't know why two times... */

    processIncludeDirective(position, false);
}

Ensure(Yylex, can_process_include_directive_with_include_paths_match_in_second) {
    Position position     = (Position){1, 2, 3};
    FILE     file;
    char    lexem_stream[100];

    lexem_stream[0] = (unsigned)STRING_LITERAL%256;
    lexem_stream[1] = STRING_LITERAL/256;
    strcpy(&lexem_stream[2], "\"include.h");

    strcpy(cwd, "cwd");

    strcpy(currentFile.lexemBuffer.lexemStream, lexem_stream);
    currentFile.lexemBuffer.read = currentFile.lexemBuffer.lexemStream;
    currentFile.lexemBuffer.write  = currentFile.lexemBuffer.lexemStream + strlen(lexem_stream);

    initInput(NULL, NULL, "", NULL);
    currentInput.write = currentInput.begin + strlen(lexem_stream);

    /* Setup include paths */
    parsingConfig.includeDirs = newStringList("path1", newStringList("path2", NULL));

    /* Setup so that we are reading file "path1/include.h" */
    currentFile.fileName = "path1/include.h";
    expect(extractPathInto, when(source, is_equal_to_string("path1/include.h")),
           will_set_contents_of_parameter(dest, "path1", sizeof(char *)));

    /* First look in directory of file with the #include since it's not an angle bracketed include */
    expect(normalizeFileName_static, when(name, is_equal_to_string("include.h")),
           when(relative_to, is_equal_to_string("path1")), will_return("path1/include.h"));
    /* Editor should not have any file open... */
    always_expect(findOrCreateAndLoadEditorBufferForFile, will_return(NULL));
    /* ... and it should not exist in cwd either... */
    expect(openFile, when(fileName, is_equal_to_string("path1/include.h")), will_return(NULL));

    /* So now we search through include paths (parsingConfig.includeDirs), each one directory */
    expect(normalizeFileName_static, when(name, is_equal_to_string("path1")), will_return("path1"));
    /* Not found in this directory... */
    expect(openFile, when(fileName, is_equal_to_string("path1/include.h")), will_return(NULL));

    expect(normalizeFileName_static, when(name, is_equal_to_string("path2")), will_return("path2"));
    /* But in this... */
    expect(openFile, when(fileName, is_equal_to_string("path2/include.h")), will_return(&file));

    /* found: */
    expect(normalizeFileName_static, when(name, is_equal_to_string("path2/include.h")), will_return("path2/include.h"));

    /* Yet another normalization in addFileTableItem()... */
    expect(normalizeFileName_static, when(name, is_equal_to_string("path2/include.h")), will_return("path2/include.h"));

    /* Finally ensure that the include file is added as a reference */
    expect(handleFoundSymbolReference, when(symbol_name, is_equal_to_string(LINK_NAME_INCLUDE_REFS)),
           times(2)); /* Don't know why two times... */

    processIncludeDirective(position, false);
}

Ensure(Yylex, can_process_include_next_directive_and_find_next_with_same_name) {
    Position position     = (Position){1, 2, 3};
    FILE     file;
    char     lexem_stream[100];

    lexem_stream[0] = (unsigned)STRING_LITERAL%256;
    lexem_stream[1] = STRING_LITERAL/256;
    strcpy(&lexem_stream[2], "\"include.h");
    strcpy(cwd, "cwd");

    strcpy(currentFile.lexemBuffer.lexemStream, lexem_stream);
    currentFile.lexemBuffer.read = currentFile.lexemBuffer.lexemStream;
    currentFile.lexemBuffer.write  = currentFile.lexemBuffer.lexemStream + strlen(lexem_stream);

    initInput(NULL, NULL, "", NULL);
    currentInput.write = currentInput.begin + strlen(lexem_stream);

    /* Setup include paths */
    parsingConfig.includeDirs = newStringList("path1", newStringList("path2", newStringList("path3", NULL)));

    /* Setup so that we are reading file "path2/include.h" */
    currentFile.fileName = "path2/include.h";
    expect(extractPathInto, when(source, is_equal_to_string("path2/include.h")),
           will_set_contents_of_parameter(dest, "path2/", sizeof(char *)));

    /* First find which include path the current file was found at... */
    expect(normalizeFileName_static, when(name, is_equal_to_string("path1")),
           when(relative_to, is_equal_to_string("cwd")), will_return("path1"));
    expect(normalizeFileName_static, when(name, is_equal_to_string("path2")),
           when(relative_to, is_equal_to_string("cwd")), will_return("path2"));

    /* So now we search through include paths (parsingConfig.includeDirs) starting at the one after path2... */
    expect(normalizeFileName_static, when(name, is_equal_to_string("path3")),
           when(relative_to, is_equal_to_string("cwd")), will_return("path3"));
    /* Editor should not have any file open... */
    always_expect(findOrCreateAndLoadEditorBufferForFile, will_return(NULL));
    /* ... but opening it works */
    expect(openFile, when(fileName, is_equal_to_string("path3/include.h")), will_return(&file));

    /* found: */
    expect(normalizeFileName_static, when(name, is_equal_to_string("path3/include.h")),
           when(relative_to, is_equal_to_string("cwd")), will_return("path3/include.h"));

    /* Yet another normalization in addFileTableItem()... */
    expect(normalizeFileName_static, when(name, is_equal_to_string("path3/include.h")), will_return("path3/include.h"));

    /* Finally ensure that the include file is added as a reference */
    expect(handleFoundSymbolReference, when(symbol_name, is_equal_to_string(LINK_NAME_INCLUDE_REFS)),
           times(2)); /* Don't know why two times... */

    processIncludeDirective(position, true);
}


static void given_an_include_file() {
    /* Set up lexem stream for #include "already_included.h" */
    char lexem_stream[100];
    lexem_stream[0] = (unsigned)STRING_LITERAL % 256;
    lexem_stream[1] = STRING_LITERAL / 256;
    strcpy(&lexem_stream[2], "\"already_included.h");

    strcpy(currentFile.lexemBuffer.lexemStream, lexem_stream);
    currentFile.lexemBuffer.read = currentFile.lexemBuffer.lexemStream;
    currentFile.lexemBuffer.write = currentFile.lexemBuffer.lexemStream + strlen(lexem_stream);

    initInput(NULL, NULL, "", NULL);
    currentInput.write = currentInput.begin + strlen(lexem_stream);
}

static int and_is_already_in_the_filetable(void) {
    /* The file is already in the file table (was included earlier) */
    always_expect(normalizeFileName_static, will_return("some/path/already_included.h"));
    return addFileNameToFileTable("already_included.h");
}

static void which_has_pragma_once(int fileNumber) {
    /* Simulate that the file was already read and had #pragma once: the mark is per
     * file number, since two files can have the same name */
    char name[100];
    sprintf(name, "PragmaOnce-%d", fileNumber);
    char *mname = ppmAllocc(strlen(name) + 1, sizeof(char));
    strcpy(mname, name);
    Symbol *pragmaSymbol = ppmAlloc(sizeof(Symbol));
    *pragmaSymbol = makeMacroSymbol(mname, NO_POSITION);
    addToSymbolTable(pragmaSymbol);
}

static FILE already_included_file;

static void when_encountered_again_still_creates_reference(void) {
    /* Set up current file for path resolution */
    currentFile.fileName = "some/path/main.c";
    always_expect(extractPathInto, will_set_contents_of_parameter(dest, "some/path/", 11));

    /* The file is opened, since only the open follows the search for it... */
    expect(findOrCreateAndLoadEditorBufferForFile, will_return(NULL));
    expect(openFile, when(fileName, is_equal_to_string("some/path/already_included.h")),
           will_return(&already_included_file));

    /* ... the include references must still be created
     * even though #pragma once causes the file content to be skipped... */
    expect(handleFoundSymbolReference, when(symbol_name, is_equal_to_string(LINK_NAME_INCLUDE_REFS)),
           times(2));

    /* ... and the file is closed again without being read */
    expect(closeCharacterBuffer);
}

Ensure(Yylex, creates_include_reference_even_when_pragma_once_skips_file) {
    Position position = (Position){1, 2, 3};

    given_an_include_file();
    int fileNumber = and_is_already_in_the_filetable();
    which_has_pragma_once(fileNumber);

    when_encountered_again_still_creates_reference();

    processIncludeDirective(position, false);

    assert_that(includeStack.pointer, is_equal_to(0));
}

extern void recordIncludeGuard(int fileNumber, char *macroName, Position position);

static void with_include_guard(int fileNumber, char *macroName) {
    recordIncludeGuard(fileNumber, macroName, NO_POSITION);
}

static MacroBody guard_macro_body;

static void which_is_defined(char *macroName) {
    Symbol *symbol = ppmAlloc(sizeof(Symbol));
    *symbol = makeMacroSymbol(macroName, NO_POSITION);
    symbol->mbody = &guard_macro_body;
    addToSymbolTable(symbol);
}

Ensure(Yylex, closes_a_guarded_file_unread_when_its_guard_macro_is_defined) {
    Position position = (Position){1, 2, 3};

    given_an_include_file();
    int fileNumber = and_is_already_in_the_filetable();
    with_include_guard(fileNumber, "ALREADY_INCLUDED_H");
    which_is_defined("ALREADY_INCLUDED_H");

    when_encountered_again_still_creates_reference();

    processIncludeDirective(position, false);

    assert_that(includeStack.pointer, is_equal_to(0));
}

extern void swapPositions(Position *inOutPosition1, Position *inOutPosition2);

Ensure(Yylex, can_swap_two_positions) {
    Position position1 = makePosition(17, 18, 19);
    Position position2 = makePosition(42, 43, 44);

    swapPositions(&position1, &position2);

    assert_that(position1.file, is_equal_to(42));
    assert_that(position1.line, is_equal_to(43));
    assert_that(position1.col, is_equal_to(44));

    assert_that(position2.file, is_equal_to(17));
    assert_that(position2.line, is_equal_to(18));
    assert_that(position2.col, is_equal_to(19));
}
