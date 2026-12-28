#include "rebuild.h"

/* Unittests */

#include <cgreen/cgreen.h>
#include <cgreen/mocks.h>

#include <time.h>

#include "filetable.h"
#include "log.h"
#include "options.h"
#include "progress.h"

#include "characterreader.mock"
#include "commons.mock"
#include "cxref.mock"
#include "editor.mock"
#include "editorbuffer.mock"
#include "editorbuffertable.mock"
#include "filedescriptor.mock"
#include "fileio.mock"
#include "filetable.mock"
#include "freshness.mock"
#include "globals.mock"
#include "misc.mock"
#include "navigation.mock"
#include "options.mock"
#include "parsing.mock"
#include "referenceableitemtable.mock"
#include "startup.mock"


Describe(Rebuild);
BeforeEach(Rebuild) {
    log_set_level(LOG_ERROR);
    always_expect(silenceMessages);
    always_expect(resumeMessages);
    options.cursorOffset = NO_CURSOR_OFFSET;
}
AfterEach(Rebuild) {}


static ArgumentsVector startupOptions = {.argc = 0, .argv = NULL};
static FileTimestamp contentTime = {.tv_sec = 1234, .tv_nsec = 5678};

static BuildList *buildListOf(int fileNumber) {
    BuildList *list = newBuildList(MAX_CUS_TO_REPARSE);
    addToBuildList(list, fileNumber);
    return list;
}

static void expectAFileOnDisk(FileItem *fileItem) {
    always_expect(getFileItemWithFileNumber, when(fileNumber, is_equal_to(42)), will_return(fileItem));
    expect(editorFileExists, when(path, is_equal_to_string(fileItem->name)), will_return(true));
    expect(removeReferencesForFile, when(fileNumber, is_equal_to(42)));
}

/* sideEffect, if not NULL, runs when the parse starts */
static void expectAParseWithOptionalSideEffect(char *fileName, void (*sideEffect)(void *)) {
    if (sideEffect != NULL)
        expect(initializeFileProcessing, with_side_effect(sideEffect, NULL), will_return(true));
    else
        expect(initializeFileProcessing, will_return(true));
    expect(parseToCreateReferences, when(fileName, is_equal_to_string(fileName)));
    expect(closeCharacterBuffer);
}


Ensure(Rebuild, builds_every_cu_on_the_list_in_its_order) {
    FileItem fileItem = {.name = "test.c"};
    always_expect(getFileItemWithFileNumber, will_return(&fileItem));
    always_expect(editorFileExists, will_return(true));
    expect(removeReferencesForFile, when(fileNumber, is_equal_to(1)));
    expect(removeReferencesForFile, when(fileNumber, is_equal_to(2)));
    always_expect(editorFileModificationTime, will_return(&contentTime));
    expectAParseWithOptionalSideEffect("test.c", NULL);
    expectAParseWithOptionalSideEffect("test.c", NULL);
    always_expect(numberOfPasses, will_return(1));

    BuildList *list = newBuildList(MAX_CUS_TO_REPARSE);
    addToBuildList(list, 1);
    addToBuildList(list, 2);
    buildKnowledgeOfAll(list, startupOptions);
    freeBuildList(list);
}

static bool referencesRemoved;
static bool referencesRemovedBeforeTheParse;

static void recordReferencesRemoved(void *unused) {
    referencesRemoved = true;
}

static void recordWhetherReferencesWereRemoved(void *unused) {
    referencesRemovedBeforeTheParse = referencesRemoved;
}

Ensure(Rebuild, removes_the_old_references_of_a_cu_before_it_is_parsed) {
    FileItem fileItem = {.name = "test.c"};
    referencesRemoved = false;
    always_expect(getFileItemWithFileNumber, will_return(&fileItem));
    expect(editorFileExists, will_return(true));
    expect(removeReferencesForFile, when(fileNumber, is_equal_to(42)),
           with_side_effect(recordReferencesRemoved, NULL));
    expectAParseWithOptionalSideEffect("test.c", recordWhetherReferencesWereRemoved);
    always_expect(numberOfPasses, will_return(1));

    BuildList *list = buildListOf(42);
    buildKnowledgeOfAll(list, startupOptions);
    freeBuildList(list);

    assert_that(referencesRemovedBeforeTheParse);
}

static FileTimestamp parseStart;

/* Sleeps after recording, so a time taken after the parse started is later. */
static void recordParseStart(void *unused) {
    parseStart = fileTimestampNow();
    nanosleep(&(struct timespec){.tv_nsec = 1000000}, NULL);
}

Ensure(Rebuild, a_built_cu_knows_it_was_built_from_what_it_had_when_the_parse_started) {
    FileItem fileItem = {.name = "test.c"};
    expectAFileOnDisk(&fileItem);
    expectAParseWithOptionalSideEffect("test.c", recordParseStart);
    always_expect(numberOfPasses, will_return(1));

    FileTimestamp before = fileTimestampNow();
    BuildList *list = buildListOf(42);
    buildKnowledgeOfAll(list, startupOptions);
    freeBuildList(list);

    assert_false(fileTimestampIsLessThan(fileItem.knowledgeTime, before));
    assert_false(fileTimestampIsLessThan(parseStart, fileItem.knowledgeTime));
}

static char startedText[100];
static void captureStarted(const char *text) {
    snprintf(startedText, sizeof(startedText), "%s", text);
}
static void ignoreText(const char *text) {}

Ensure(Rebuild, the_progress_of_a_build_of_one_cu_says_one_file) {
    FileItem fileItem = {.name = "test.c"};
    expectAFileOnDisk(&fileItem);
    expectAParseWithOptionalSideEffect("test.c", NULL);
    always_expect(numberOfPasses, will_return(1));
    ProgressSink sink = {.started = captureStarted, .reported = ignoreText, .finished = ignoreText};
    setProgressSink(&sink);
    options.progressUnthrottled = true;

    BuildList *list = buildListOf(42);
    buildKnowledgeOfAll(list, startupOptions);
    freeBuildList(list);

    options.progressUnthrottled = false;
    setProgressSink(NULL);
    assert_that(startedText, is_equal_to_string("Analysing 1 file... 0 remaining"));
}

Ensure(Rebuild, a_cu_that_did_not_parse_has_no_knowledge) {
    FileItem fileItem = {.name = "test.c"};
    expectAFileOnDisk(&fileItem);
    expect(initializeFileProcessing, will_return(false));
    never_expect(parseToCreateReferences);
    always_expect(numberOfPasses, will_return(1));

    BuildList *list = buildListOf(42);
    buildKnowledgeOfAll(list, startupOptions);
    freeBuildList(list);

    assert_that(fileTimestampIsZero(fileItem.knowledgeTime));
}

Ensure(Rebuild, a_cu_gone_from_disk_is_forgotten_not_parsed) {
    FileItem fileItem = {.name = "test.c"};
    always_expect(getFileItemWithFileNumber, will_return(&fileItem));
    expect(editorFileExists, will_return(false));
    expect(markFileAsDeleted, when(fileNumber, is_equal_to(42)));
    never_expect(initializeFileProcessing);
    never_expect(parseToCreateReferences);

    BuildList *list = buildListOf(42);
    buildKnowledgeOfAll(list, startupOptions);
    freeBuildList(list);
}

static int cursorOffsetDuringTheParse;

static void recordCursorOffset(void *unused) {
    cursorOffsetDuringTheParse = options.cursorOffset;
}

Ensure(Rebuild, does_not_see_the_cursor_of_the_request) {
    FileItem fileItem = {.name = "test.c"};
    expectAFileOnDisk(&fileItem);
    expect(initializeFileProcessing, will_return(true));
    expect(parseToCreateReferences, with_side_effect(recordCursorOffset, NULL));
    expect(closeCharacterBuffer);
    options.cursorOffset = 17;
    always_expect(numberOfPasses, will_return(1));

    BuildList *list = buildListOf(42);
    buildKnowledgeOfAll(list, startupOptions);
    freeBuildList(list);

    assert_that(cursorOffsetDuringTheParse, is_equal_to(NO_CURSOR_OFFSET));
    assert_that(options.cursorOffset, is_equal_to(17));
}

Ensure(Rebuild, a_built_cu_has_its_browsing_stack_refreshed) {
    FileItem fileItem = {.name = "test.c"};
    expectAFileOnDisk(&fileItem);
    expectAParseWithOptionalSideEffect("test.c", NULL);
    always_expect(numberOfPasses, will_return(1));

    BuildList *list = buildListOf(42);
    buildKnowledgeOfAll(list, startupOptions);
    freeBuildList(list);

    assert_that(fileItem.needsBrowsingStackRefresh);
}

static FileTimestamp noticedTime = {.tv_sec = 3000, .tv_nsec = 0};

static ContentToken tokenSeen(void) {
    return makeContentToken(makeFileTimestamp(1000, 0), 10);
}

static ContentToken tokenOfAnEdit(void) {
    return makeContentToken(makeFileTimestamp(2000, 0), 12);
}

static void expectOneHeaderInTheFileTable(FileItem *fileItem, ContentToken *contentToken) {
    expect(getNextExistingFileNumber, will_return(42));
    expect(getNextExistingFileNumber, will_return(-1));
    always_expect(getFileItemWithFileNumber, when(fileNumber, is_equal_to(42)), will_return(fileItem));
    always_expect(isCompilationUnit, will_return(false));
    expect(editorContentTokenOf, when(path, is_equal_to_string(fileItem->name)), will_return(contentToken));
}

/* A change is a difference, stamped when the server notices it (ADR-0036) */
Ensure(Rebuild, removes_the_references_of_a_header_whose_content_changed) {
    FileItem fileItem = {.name = "header.h", .seenToken = tokenSeen()};
    ContentToken now = tokenOfAnEdit();
    expectOneHeaderInTheFileTable(&fileItem, &now);
    expect(removeReferencesForFile, when(fileNumber, is_equal_to(42)));
    expect(changeTimeNow, will_return(&noticedTime));

    removeReferencesOfChangedFiles(NULL);

    assert_that(fileTimestampsEqual(fileItem.noticeTime, noticedTime));
    assert_that(contentTokensAreSame(fileItem.seenToken, now));
}

Ensure(Rebuild, keeps_the_references_of_a_header_whose_content_did_not_change) {
    FileItem fileItem = {.name = "header.h", .seenToken = tokenSeen()};
    ContentToken now = tokenSeen();
    expectOneHeaderInTheFileTable(&fileItem, &now);
    never_expect(removeReferenceableItemsForFile);

    removeReferencesOfChangedFiles(NULL);

    assert_that(fileTimestampIsZero(fileItem.noticeTime));
}

/* Older is a difference too, e.g. after `cp -p` or a checkout */
Ensure(Rebuild, removes_the_references_of_a_header_restored_with_an_older_time) {
    FileItem fileItem = {.name = "header.h", .seenToken = tokenOfAnEdit()};
    ContentToken now = tokenSeen();
    expectOneHeaderInTheFileTable(&fileItem, &now);
    expect(removeReferencesForFile, when(fileNumber, is_equal_to(42)));
    expect(changeTimeNow, will_return(&noticedTime));

    removeReferencesOfChangedFiles(NULL);
}

Ensure(Rebuild, removes_the_references_of_a_header_that_vanished) {
    FileItem fileItem = {.name = "header.h", .seenToken = tokenSeen()};
    ContentToken now = missingContentToken();
    expectOneHeaderInTheFileTable(&fileItem, &now);
    expect(removeReferencesForFile, when(fileNumber, is_equal_to(42)));
    expect(changeTimeNow, will_return(&noticedTime));

    removeReferencesOfChangedFiles(NULL);

    assert_that(contentTokenIsMissing(fileItem.seenToken));
}

/* A file the removal has not seen has not been read by a parse either, since
 * the parse records the token of what it reads first, so it has no references
 * to remove. On a cold start that is every file */
Ensure(Rebuild, records_the_token_of_a_header_seen_for_the_first_time_and_removes_nothing) {
    FileItem fileItem = {.name = "header.h"};
    ContentToken now = tokenSeen();
    expectOneHeaderInTheFileTable(&fileItem, &now);
    never_expect(removeReferencesForFile);

    removeReferencesOfChangedFiles(NULL);

    assert_that(contentTokensAreSame(fileItem.seenToken, now));
    assert_that(fileTimestampIsZero(fileItem.noticeTime));
}

Ensure(Rebuild, keeps_a_header_that_is_still_missing) {
    FileItem fileItem = {.name = "header.h", .seenToken = missingContentToken()};
    ContentToken now = missingContentToken();
    expectOneHeaderInTheFileTable(&fileItem, &now);
    never_expect(removeReferencesForFile);

    removeReferencesOfChangedFiles(NULL);

    assert_that(fileTimestampIsZero(fileItem.noticeTime));
}

static void expectOneCuInTheFileTable(FileItem *fileItem, ContentToken *contentToken) {
    expect(getNextExistingFileNumber, will_return(42));
    expect(getNextExistingFileNumber, will_return(-1));
    always_expect(getFileItemWithFileNumber, when(fileNumber, is_equal_to(42)), will_return(fileItem));
    always_expect(isCompilationUnit, will_return(true));
    expect(editorContentTokenOf, when(path, is_equal_to_string(fileItem->name)), will_return(contentToken));
}

/* A CU follows the header's rule, but keeps its include references, since they
 * are the only edges of the include graph for <...> includes */
Ensure(Rebuild, removes_the_references_and_knowledge_of_a_cu_whose_content_changed) {
    FileItem fileItem = {.name = "source.c", .seenToken = tokenSeen(),
                         .knowledgeTime = {.tv_sec = 1500, .tv_nsec = 0}};
    ContentToken now = tokenOfAnEdit();
    expectOneCuInTheFileTable(&fileItem, &now);
    expect(removeReferencesForFileExceptIncludes, when(fileNumber, is_equal_to(42)));
    never_expect(removeReferenceableItemsForFile);

    removeReferencesOfChangedFiles(NULL);

    assert_that(fileTimestampIsZero(fileItem.knowledgeTime));
    assert_that(contentTokensAreSame(fileItem.seenToken, now));
}

static void expectTwoHeadersInTheFileTable(FileItem *leaf, ContentToken *leafToken,
                                           FileItem *other, ContentToken *otherToken) {
    expect(getNextExistingFileNumber, will_return(42));
    expect(getNextExistingFileNumber, will_return(43));
    expect(getNextExistingFileNumber, will_return(-1));
    expect(getFileItemWithFileNumber, when(fileNumber, is_equal_to(42)), will_return(leaf));
    expect(getFileItemWithFileNumber, when(fileNumber, is_equal_to(43)), will_return(other));
    always_expect(isCompilationUnit, will_return(false));
    expect(editorContentTokenOf, will_return(leafToken));
    expect(editorContentTokenOf, will_return(otherToken));
}

/* What a header emits depends on what it includes (ADR-0035) */
Ensure(Rebuild, removes_the_references_of_a_header_that_includes_a_changed_one) {
    FileItem leaf = {.name = "leaf.h", .seenToken = tokenSeen()};
    FileItem mid = {.name = "mid.h", .seenToken = tokenSeen()};
    ContentToken leafNow = tokenOfAnEdit();
    ContentToken midNow = tokenSeen();
    expectTwoHeadersInTheFileTable(&leaf, &leafNow, &mid, &midNow);
    expect(changeTimeNow, will_return(&noticedTime));
    static int closureOfMid[] = {42};
    expect(collectIncludeClosureOf, when(fileNumber, is_equal_to(43)),
           will_set_contents_of_parameter(fileNumbers, closureOfMid, sizeof(closureOfMid)),
           will_return(1));
    expect(removeReferencesForFile, when(fileNumber, is_equal_to(42)));
    expect(removeReferencesForFile, when(fileNumber, is_equal_to(43)));

    removeReferencesOfChangedFiles(NULL);

    assert_that(fileTimestampsEqual(mid.noticeTime, noticedTime));
}

Ensure(Rebuild, keeps_the_references_of_a_header_that_does_not_include_a_changed_one) {
    FileItem leaf = {.name = "leaf.h", .seenToken = tokenSeen()};
    FileItem other = {.name = "other.h", .seenToken = tokenSeen()};
    ContentToken leafNow = tokenOfAnEdit();
    ContentToken otherNow = tokenSeen();
    expectTwoHeadersInTheFileTable(&leaf, &leafNow, &other, &otherNow);
    expect(changeTimeNow, will_return(&noticedTime));
    expect(collectIncludeClosureOf, when(fileNumber, is_equal_to(43)), will_return(0));
    expect(removeReferencesForFile, when(fileNumber, is_equal_to(42)));

    removeReferencesOfChangedFiles(NULL);

    assert_that(fileTimestampIsZero(other.noticeTime));
}

/* An operation on a name builds the whole project after the reach, so what the
 * reach builds is not collected again */
Ensure(Rebuild, collects_the_out_of_date_cus_that_are_not_on_the_other_list) {
    FileItem fileItem = {.name = "source.c"};
    expect(getNextExistingFileNumber, will_return(1));
    expect(getNextExistingFileNumber, will_return(2));
    expect(getNextExistingFileNumber, will_return(-1));
    always_expect(getFileItemWithFileNumber, will_return(&fileItem));
    always_expect(isCompilationUnit, will_return(true));
    always_expect(knowledgeIsOutOfDate, will_return(true));
    BuildList *reach = buildListOf(1);
    BuildList *wholeProject = newBuildList(MAX_CUS_TO_REPARSE);

    collectOutOfDateCUsNotIn(wholeProject, reach, NULL);

    assert_that(buildListCount(wholeProject), is_equal_to(1));
    freeBuildList(wholeProject);
    freeBuildList(reach);
}
