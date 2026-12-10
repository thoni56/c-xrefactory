#include "rebuild.h"

#include <stdlib.h>
#include <string.h>          /* strdup */

#include "characterreader.h" /* closeCharacterBuffer */
#include "commons.h"         /* silenceMessages, resumeMessages */
#include "cxref.h"
#include "editor.h"
#include "editorbuffertable.h"
#include "filedescriptor.h"  /* currentFile */
#include "filetable.h"
#include "globals.h"         /* currentPass */
#include "log.h"
#include "misc.h"
#include "options.h"
#include "parsing.h"         /* parseToCreateReferences */
#include "progress.h"
#include "referenceableitemtable.h"
#include "startup.h"         /* initializeFileProcessing */
#include "timestamp.h"       /* fileTimestampNow, if it doesn't come via another header */


/* The CUs to build, at most capacity of them */
struct buildList {
    int  *fileNumbers;
    int   capacity;
    int   count;
    int   skippedCapped; /* Out of date, but did not fit */
    bool *built;         /* By file number, on the list or parsed by the operation */
    bool  stripRequest;  /* The operation parses the request CU, from scratch */
};

BuildList *newBuildList(int capacity) {
    BuildList *list = calloc(1, sizeof(BuildList));
    list->fileNumbers = malloc(capacity * sizeof(int));
    list->capacity = capacity;
    list->built = calloc(MAX_FILES, sizeof(bool));
    return list;
}

void freeBuildList(BuildList *list) {
    free(list->fileNumbers);
    free(list->built);
    free(list);
}

bool addToBuildList(BuildList *list, int fileNumber) {
    if (list->built[fileNumber])
        return true;
    if (list->count < list->capacity) {
        list->fileNumbers[list->count++] = fileNumber;
        list->built[fileNumber] = true;
        return true;
    }
    list->skippedCapped++;
    return false;
}

static void setupProgress(BuildList *list) {
    char heading[128];
    int totalFound = list->count + list->skippedCapped;
    char *files = totalFound == 1 ? "file" : "files";
    if (list->skippedCapped > 0)
        snprintf(heading, sizeof(heading), "Analysing %d of %d %s...", list->count, totalFound, files);
    else
        snprintf(heading, sizeof(heading), "Analysing %d %s...", list->count, files);
    initProgress(heading);
}

/* The request is parsed by the operation itself, not here */
void collectRequestCUForStripping(BuildList *list, Prerequisites *prerequisites, int requestFileNumber) {
    if (isCompilationUnit(getFileItemWithFileNumber(requestFileNumber)->name)
        && knowledgeIsOutOfDate(prerequisites, requestFileNumber)) {
        list->built[requestFileNumber] = true;
        list->stripRequest = true;
    }
}

/* An operation that parses nothing has its request built like any other CU (#91) */
void collectRequestCUToBuild(BuildList *list, Prerequisites *prerequisites, int requestFileNumber) {
    if (isCompilationUnit(getFileItemWithFileNumber(requestFileNumber)->name)
        && knowledgeIsOutOfDate(prerequisites, requestFileNumber))
        addToBuildList(list, requestFileNumber);
}

/* Only after the collecting, since the request's include references lead to its
 * siblings. Never for a header: its references were put there by its includers,
 * and parsing it on its own cannot put them all back. */
void stripRequestCU(BuildList *list, int requestFileNumber) {
    if (list->stripRequest) {
        log_debug("file has changed content, removing old references for file %d",
                  requestFileNumber);
        removeReferencesForFile(requestFileNumber);
    }
}

/* The siblings of the request: the CUs that reach the request file or a header it
 * includes, at any depth, also through a file that is not a CU, such as a mock or
 * another header. Those out of date go on the build list. */
void collectSiblingCUs(BuildList *list, Prerequisites *prerequisites, int requestFileNumber) {
    log_info("Siblings of '%s' (fileNumber=%d)",
             getFileItemWithFileNumber(requestFileNumber)->name, requestFileNumber);

    bool *asked = calloc(MAX_FILES, sizeof(bool)); /* A sibling shares many headers */

    /* The request file first, since browsing can start in a header, and then the
     * headers it includes */
    int *headers = malloc((MAX_FILES + 1) * sizeof(int));
    headers[0] = requestFileNumber;
    int headerCount = 1 + collectIncludeClosureOf(prerequisites, requestFileNumber, &headers[1], MAX_FILES);
    int skippedCurrent = 0;

    int *siblingCUs = malloc(MAX_FILES * sizeof(int));
    for (int h = 0; h < headerCount; h++) {
        int headerIndex = headers[h];
        FileItem *headerFileItem = getFileItemWithFileNumber(headerIndex);
        if (isCompilationUnit(headerFileItem->name))
            continue; /* Skip CUs, only look at headers */

        int siblingCount = collectCUsIncluding(prerequisites, headerIndex, siblingCUs, 0, MAX_FILES);
        for (int j = 0; j < siblingCount; j++) {
            int siblingFileNum = siblingCUs[j];
            if (siblingFileNum == requestFileNumber)
                continue;

            FileItem *siblingItem = getFileItemWithFileNumber(siblingFileNum);
            if (asked[siblingFileNum])
                continue;
            asked[siblingFileNum] = true;
            if (list->built[siblingFileNum])
                continue; /* Held, and on the list already */
            if (!knowledgeIsOutOfDate(prerequisites, siblingFileNum)) {
                skippedCurrent++;
                continue;
            }

            if (addToBuildList(list, siblingFileNum))
                log_debug("Sibling CU '%s' shares header with request file", siblingItem->name);
        }
    }

    free(siblingCUs);
    free(headers);
    free(asked);

    log_info("Siblings: %d to build, %d skipped (current)", list->count, skippedCurrent);
}

/* The CUs that reach the files, i.e. a file that is a CU and every CU including a file,
   those out of date. From the files that declare a symbol this is the symbol's reach */
void collectCUsReaching(BuildList *list, Prerequisites *prerequisites, int fileNumbers[], int fileCount) {
    log_info("Reach of %d declaring file(s)", fileCount);
    int *cus = malloc(MAX_FILES * sizeof(int));
    int cuCount = 0;
    for (int f = 0; f < fileCount; f++) {
        if (isCompilationUnit(getFileItemWithFileNumber(fileNumbers[f])->name) && cuCount < MAX_FILES)
            cus[cuCount++] = fileNumbers[f];
        cuCount = collectCUsIncluding(prerequisites, fileNumbers[f], cus, cuCount, MAX_FILES);
    }
    int toBuild = 0, skippedCurrent = 0;
    for (int i = 0; i < cuCount; i++) {
        if (list->built[cus[i]])
            continue;
        if (!knowledgeIsOutOfDate(prerequisites, cus[i])) {
            skippedCurrent++;
            continue;
        }
        if (addToBuildList(list, cus[i]))
            toBuild++;
    }
    free(cus);
    log_info("Reach: %d to build, %d skipped (current)", toBuild, skippedCurrent);
}

/* The CUs out of date that are not on the other list */
void collectOutOfDateCUsNotIn(BuildList *list, BuildList *other, Prerequisites *prerequisites) {
    for (int i = getNextExistingFileNumber(0); i != -1; i = getNextExistingFileNumber(i + 1)) {
        FileItem *fileItem = getFileItemWithFileNumber(i);
        if (!other->built[i] && isCompilationUnit(fileItem->name) && !fileItem->isDeleted
            && knowledgeIsOutOfDate(prerequisites, i))
            addToBuildList(list, i);
    }
}

void markAllCompilationUnitsStale(void) {
    for (int i = getNextExistingFileNumber(0); i != -1; i = getNextExistingFileNumber(i + 1)) {
        FileItem *fileItem = getFileItemWithFileNumber(i);
        if (isCompilationUnit(fileItem->name)) {
            fileItem->knowledgeTime = NULL_TIMESTAMP;
        }
    }
}

/* A header that includes a changed one changes with it, since what it emits
 * depends on what it includes. Every CU that reaches it also reaches the
 * changed one, so no other CU becomes out of date (ADR-0035). The graph was
 * collected before anything was removed. */
static void removeReferencesOfIncludersOfChanged(Prerequisites *prerequisites, int headers[], FileItem *items[],
                                                 int headerCount, FileTimestamp changedAt[]) {
    int *closure = malloc(MAX_FILES * sizeof(int));
    for (int h = 0; h < headerCount; h++) {
        if (!fileTimestampIsZero(changedAt[headers[h]]))
            continue;
        int closureCount = collectIncludeClosureOf(prerequisites, headers[h], closure, MAX_FILES);
        for (int c = 0; c < closureCount && c < MAX_FILES; c++) {
            if (!fileTimestampIsZero(changedAt[closure[c]])) {
                log_debug("'%s' includes a changed header, removing its references", items[h]->name);
                removeReferencesForFile(headers[h]);
                if (fileTimestampIsLessThan(items[h]->noticeTime, changedAt[closure[c]]))
                    items[h]->noticeTime = changedAt[closure[c]];
                break;
            }
        }
    }
    free(closure);
}

/* Its include references lead to its siblings until it is built */
static void removeReferencesOfChangedCu(int fileNumber, FileItem *fileItem) {
    removeReferencesForFileExceptIncludes(fileNumber);
    fileItem->knowledgeTime = NULL_TIMESTAMP;
}

/* The CUs that reach it are out of date by the time the change was noticed */
static void removeReferencesOfChangedHeader(int fileNumber, FileItem *fileItem) {
    removeReferencesForFile(fileNumber);
    fileItem->noticeTime = changeTimeNow();
}

/* A file has changed when its content token is not the one last seen, and the
 * change of a header is stamped when it is noticed (ADR-0036). A changed CU
 * loses its knowledge too, but keeps its include references, which lead to its
 * siblings until it is built. A file not seen before has not been read by a parse
 * either, since the parse records the token of what it reads first, so it has no
 * references to remove. */
void removeReferencesOfChangedFiles(Prerequisites *prerequisites) {
    int *headers = malloc(MAX_FILES * sizeof(int));
    FileItem **items = malloc(MAX_FILES * sizeof(FileItem *));
    FileTimestamp *changedAt = calloc(MAX_FILES, sizeof(FileTimestamp)); /* Zero if not */
    int headerCount = 0;
    bool anyChanged = false;

    for (int i = getNextExistingFileNumber(0); i != -1; i = getNextExistingFileNumber(i + 1)) {
        FileItem *fileItem = getFileItemWithFileNumber(i);
        bool isCu = isCompilationUnit(fileItem->name);
        if (!isCu) {
            headers[headerCount] = i;
            items[headerCount++] = fileItem;
        }
        ContentToken contentToken = editorContentTokenOf(fileItem->name);
        if (contentTokenIsMissing(fileItem->seenToken)) {
            fileItem->seenToken = contentToken;
            continue;
        }
        if (contentTokensAreSame(fileItem->seenToken, contentToken))
            continue;

        log_debug("'%s' changed, removing its references", fileItem->name);
        if (isCu) {
            removeReferencesOfChangedCu(i, fileItem);
        } else {
            removeReferencesOfChangedHeader(i, fileItem);
            changedAt[i] = fileItem->noticeTime;
            anyChanged = true;
        }
        fileItem->needsBrowsingStackRefresh = true;
        fileItem->seenToken = contentToken;
    }

    if (anyChanged)
        removeReferencesOfIncludersOfChanged(prerequisites, headers, items, headerCount, changedAt);

    free(changedAt);
    free(items);
    free(headers);
}

int buildListCount(BuildList *list) {
    return list->count;
}

/* The CUs that reach a file, at any depth, in the include graph the request took
 * before anything was removed. Collect CU file numbers into the provided array,
 * deduplicating against entries already present. */
int collectCUsIncluding(Prerequisites *prerequisites, int fileNumber, int cuFileNumbers[], int cuCount,
                        int maxCUs) {
    FileItem *fileItem = getFileItemWithFileNumber(fileNumber);
    log_debug("Looking for CUs that include '%s'", fileItem->name);

    int *includers = malloc(MAX_FILES * sizeof(int));
    int includerCount = collectIncluderClosureOf(prerequisites, fileNumber, includers, MAX_FILES);

    for (int i = 0; i < includerCount; i++) {
        int includerFileNum = includers[i];
        FileItem *includer = getFileItemWithFileNumber(includerFileNum);
        if (isCompilationUnit(includer->name)) {
            /* Deduplicate against CUs already collected (from other files) */
            bool alreadyCollected = false;
            for (int j = 0; j < cuCount; j++) {
                if (cuFileNumbers[j] == includerFileNum) {
                    alreadyCollected = true;
                    break;
                }
            }
            if (!alreadyCollected && cuCount < maxCUs) {
                cuFileNumbers[cuCount++] = includerFileNum;
                log_debug("CU '%s' (transitively) includes '%s'", includer->name, fileItem->name);
            }
        }
    }

    if (cuCount == 0)
        log_debug("No CUs found that include '%s'", fileItem->name);

    free(includers);
    return cuCount;
}

/* Only a CU whose content the client holds */
static bool heldCUIsOutOfDate(Prerequisites *prerequisites, EditorBuffer *buffer) {
    if (!holdsAuthoritativeContent(buffer))
        return false;
    FileItem *fileItem = getFileItemWithFileNumber(buffer->fileNumber);
    return !fileItem->isDeleted && isCompilationUnit(fileItem->name)
           && knowledgeIsOutOfDate(prerequisites, buffer->fileNumber);
}

/* Held CUs whose knowledge is out of date. They go first, so the cap never
 * leaves one of them out. */
void collectOutOfDateHeldCUs(BuildList *list, Prerequisites *prerequisites) {
    for (int i = 0; i != -1; i = getNextExistingEditorBufferIndex(i + 1)) {
        for (EditorBufferList *l = getEditorBufferListElementAt(i); l != NULL; l = l->next) {
            int fileNumber = l->buffer->fileNumber;
            FileItem *fileItem = getFileItemWithFileNumber(fileNumber);
            if (heldCUIsOutOfDate(prerequisites, l->buffer)) {
                if (!editorFileExists(fileItem->name)) {
                    log_debug("Out-of-date CU '%s' no longer exists, marking as deleted",
                              fileItem->name);
                    markFileAsDeleted(fileNumber);
                } else {
                    addToBuildList(list, fileNumber);
                }
            }
        }
    }
}

/* Parse a file using the full initializeFileProcessing machinery (project
 * discovery, options, checkpoint) with multi-pass support.  Saves and
 * restores REQUEST-level option fields that initOptions() inside
 * initializeFileProcessing would otherwise wipe. */
static bool parseFileWithFullInit(char *fileName, int fileNumber, ArgumentsVector startupOptions) {
    bool parsed = false;
    int savedCursorOffset = options.cursorOffset;
    int savedIndex = options.index;
    ServerOperation savedServerOperation = options.serverOperation;
    /* A string option lives in the options' own memory, which the reset frees, so it is
     * copied out and allocated again. A stopgap until the options partition: every other
     * REQUEST option is reset here too. */
    char *savedDumpSelection = options.dumpSelection != NULL ? strdup(options.dumpSelection) : NULL;

    ArgumentsVector emptyArgs = {.argc = 0, .argv = NULL};
    /* The request CU is the file the user is in, so its build reports, the config load
     * included, as the request's own parse did */
    bool reports = fileNumber == requestFileNumber;
    if (!reports)
        silenceMessages();
    for (currentPass = 1; currentPass <= numberOfPasses(); currentPass++) {
        if (initializeFileProcessing(startupOptions, emptyArgs, fileName)) {
            options.cursorOffset = NO_CURSOR_OFFSET;
            if (reports && currentPass == 1)
                announceAnalysing(fileName);
            parseToCreateReferences(fileName);
            parsed = true;
            closeCharacterBuffer(&currentFile.characterBuffer);
            currentFile.characterBuffer.file = stdin;
        }
        currentFile.characterBuffer.isAtEOF = false;
    }
    if (!reports)
        resumeMessages();

    options.cursorOffset = savedCursorOffset;
    options.index = savedIndex;
    options.serverOperation = savedServerOperation;
    if (savedDumpSelection != NULL) {
        allocateStringForOption(&options.dumpSelection, savedDumpSelection);
        free(savedDumpSelection);
    }
    return parsed;
}

static void buildKnowledgeOfCU(int fileNumber, ArgumentsVector startupOptions) {
    FileItem *fileItem = getFileItemWithFileNumber(fileNumber);
    char *fileName = fileItem->name;
    if (!editorFileExists(fileName)) {
        markFileAsDeleted(fileNumber);
        return;
    }
    removeReferencesForFile(fileNumber);
    /* Taken before the content is read, so an edit during the parse makes the
     * knowledge out of date. */
    FileTimestamp knowledgeTime = fileTimestampNow();
    bool parsed = parseFileWithFullInit(fileName, fileNumber, startupOptions);
    if (parsed) {
        fileItem->knowledgeTime = knowledgeTime;
        /* What a request built, for the tests of goals (BUILT_PER_REQUEST in tests/Makefile.server) */
        log_info("Built '%s'", fileName);
    }
}

void buildKnowledgeOfAll(BuildList *list, ArgumentsVector startupOptions) {
    if (list->count == 0)
        return;

    log_info("Building %d CU(s)", list->count);
    if (options.cxrefProtocol)
        setupProgress(list);

    for (int i = 0; i < list->count; i++) {
        buildKnowledgeOfCU(list->fileNumbers[i], startupOptions);
        getFileItemWithFileNumber(list->fileNumbers[i])->needsBrowsingStackRefresh = true;
        if (options.cxrefProtocol)
            writeProgressInformation(list->count - i - 1);
        /* Save the snapshot every 100 CUs, so a long build survives Ctrl-g or a crash */
        if ((i + 1) % 100 == 0)
            saveReferences();
    }
    if (options.cxrefProtocol)
        finishProgress();
}
