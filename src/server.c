#include "server.h"

#include <stdlib.h>
#include <string.h>

#include "commons.h"
#include "complete.h"
#include "cxfile.h"
#include "cxref.h"
#include "editor.h"
#include "editorbuffer.h"
#include "editormarker.h"
#include "filedescriptor.h"
#include "fileio.h"
#include "filetable.h"
#include "freshness.h"
#include "globals.h"
#include "head.h"
#include "log.h"
#include "misc.h"
#include "options.h"
#include "parsers.h"
#include "parsing.h"
#include "ppc.h"
#include "progress.h"
#include "projectstructure.h"
#include "session.h"
#include "startup.h"
#include "timestamp.h"
#include "yylex.h"
#include "rebuild.h"
#include "referenceableitemtable.h"
#include "referenceableitem.h"


const char *operationNamesTable[] = {
    ALL_OPERATION_ENUMS(GENERATE_ENUM_STRING)
};


/* Once-per-process flag: true after the first request's project context has been fully
 * initialized (savedOptions synced, snapshot loaded). */
static bool projectContextInitialized = false;

static bool opensBrowsingSession(ServerOperation operation) {
    return operation==OP_BROWSE_PUSH
        ||  operation==OP_BROWSE_PUSH_ONLY
        ||  operation==OP_BROWSE_PUSH_AND_CALL_MACRO
        ||  operation==OP_GET_AVAILABLE_REFACTORINGS
        ||  operation==OP_BROWSE_PUSH_NAME
        ||  operation==OP_UNUSED_IN_PROJECT
        ||  operation==OP_UNUSED_IN_FILE
        ||  operation==OP_INTERNAL_LIST
        ||  operation==OP_REFACTORY
        ;
}

/* Nothing is known before the open, so only the open and -about may come first */
static bool needsAnOpenProject(ServerOperation operation) {
    return operation != OP_OPEN_PROJECT && operation != OP_ABOUT;
}

/* Operations that need every CU parsed: a name can live in any of them, and
   parse-all asks for all of them. */
static bool needsWholeProjectParsed(ServerOperation operation) {
    return operation==OP_PARSE_ALL
        ||  operation==OP_SEARCH
        ||  operation==OP_UNUSED_IN_PROJECT
        ||  operation==OP_BROWSE_PUSH_NAME
        ;
}

static const char *parseAllPromptFor(ServerOperation operation) {
    switch (operation) {
    case OP_SEARCH:           return "searching";
    case OP_UNUSED_IN_PROJECT:    return "checking for unused";
    case OP_BROWSE_PUSH_NAME: return "browsing";
    default:                  assert(0); return "";
    }
}

static bool requiresProcessingInputFile(ServerOperation operation) {
    return operation==OP_COMPLETION
           || operation == OP_SEARCH
           || opensBrowsingSession(operation)
        ;
}

/* The identifiers in a macro body are only code once some compilation unit
 * expands the macro. A CU can only expand it if it includes the file defining
 * it, so the includers of the request file bound the candidates - and the
 * include graph knows them without parsing anything (ADR-0027). */
static int collectCompilationUnitsExpandingTheMacro(Prerequisites *prerequisites, int cuFileNumbers[],
                                                    int maxCUs) {
    int cuCount = collectCUsIncluding(prerequisites, requestFileNumber, cuFileNumbers, 0, maxCUs);

    if (cuCount == 0)
        log_debug(":no compilation unit includes '%s', so nothing expands the macro",
                  getFileItemWithFileNumber(requestFileNumber)->name);
    return cuCount;
}

/* The file this request named, as a bare argument on the request's own command
 * line, or NO_FILE_NUMBER when the request named none (menu and filter
 * operations). */
static int requestFileArgument = -1;

protected void setRequestFileArgument(int fileNumber) {
    requestFileArgument = fileNumber;
}

/* Prepare the single input file this request is about, the one it named. Menu
 * and filter operations name none: they work on the session, not on a file. */
protected bool prepareInputFileForRequest(void) {
    requestFileNumber = requestFileArgument;
    return requestFileNumber != NO_FILE_NUMBER;
}

static void closeInputFile(void) {
    if (currentFile.characterBuffer.file != stdin) {
        closeCharacterBuffer(&currentFile.characterBuffer);
    }
}

/* A push looks up the symbol at the cursor in the table, once the request CU is current */
static bool looksUpTheSymbolAtTheCursor(ServerOperation operation) {
    return operation == OP_BROWSE_PUSH;
}

/* Search and push by name look up the name in the table, they parse nothing */
static bool looksUpTheSymbolByName(ServerOperation operation) {
    return operation == OP_SEARCH || operation == OP_BROWSE_PUSH_NAME;
}

/* The operation's own parse rebuilds the request CU, so it is stripped first */
static bool stripsItsRequestCU(ServerOperation operation) {
    return requiresProcessingInputFile(operation)
        && !looksUpTheSymbolByName(operation)
        && !looksUpTheSymbolAtTheCursor(operation);
}

/* The operation answers from the table, and only needs the request CU */
static bool answersFromItsRequestCU(ServerOperation operation) {
    return looksUpTheSymbolAtTheCursor(operation)
        || !requiresProcessingInputFile(operation);
}

static void parseInputFile(void) {
    if (options.fileTrace)
        fprintf(stderr, "parseInputFile: '%s\n", currentFile.fileName);

    /* Bridge: Sync parsingConfig for all operations using this entry point */
    setupParsingConfig(requestFileNumber);

    if (!looksUpTheSymbolByName(options.serverOperation)) {
        log_debug("parse start");
        if (currentPass == 1)
            announceAnalysing(currentFile.fileName);
        callParser();
        log_debug("parse end");
    } else
        log_debug("Not parsing input: search and push by name look the name up in the table");

    closeInputFile();
}

void initServer(ArgumentsVector args) {
    clearAvailableRefactorings();
    StringList *operands = NULL;
    processOptions(args, &operands); /* no include or define options */
    setRequestFileArgument(addRequestFileToFileTable(operands));
    freeStringList(operands);
    initCompletions(&collectedCompletions, 0, NO_POSITION);
}


protected void singlePass(ArgumentsVector args, ArgumentsVector nargs, Prerequisites *prerequisites, char *fileName) {
    bool inputOpened = false;

    inputOpened = initializeFileProcessing(args, nargs, fileName);

    parsingConfig.fileNumber = currentFile.characterBuffer.fileNumber;

    if (inputOpened) {
        bool parses = !looksUpTheSymbolByName(options.serverOperation);
        FileItem *fileItem = getFileItemWithFileNumber(parsingConfig.fileNumber);

        /* Taken before the content is read, as in buildKnowledgeOfCU() */
        FileTimestamp knowledgeTime = fileTimestampNow();
        parseInputFile();
        if (parses) {
            fileItem->knowledgeTime = knowledgeTime;
        }
    }
    if (options.cursorOffset == 0) {
        // special case, push the file as include reference
        if (opensBrowsingSession(options.serverOperation)) {
            Position position = makePosition(parsingConfig.fileNumber, 1, 0);
            parsingConfig.positionOfSelectedReference = position;
            addFileAsIncludeReference(parsingConfig.fileNumber);
        }
    }
    if (completionPositionFound && !completionStringServed) {
        /* Cursor is on an identifier inside a macro body, which is not a symbol until
         * some compilation unit expands the macro. Parse every CU that can, so each
         * meaning the identifier has becomes a referent of its own and the answer is
         * the whole set (ADR-0027) - one of them is a goto, several are the menu. */
        int cuFileNumbers[MAX_CUS_TO_REPARSE];
        int cuCount = collectCompilationUnitsExpandingTheMacro(prerequisites, cuFileNumbers,
                                                               MAX_CUS_TO_REPARSE);
        for (int i = 0; i < cuCount; i++) {
            log_debug(":parsing '%s' to expand the macro",
                      getFileItemWithFileNumber(cuFileNumbers[i])->name);
            inputOpened = initializeFileProcessing(args, nargs,
                                                   getFileItemWithFileNumber(cuFileNumbers[i])->name);
            if (inputOpened) {
                parseInputFile();
            }
        }
    }
}

static void processFile(ArgumentsVector startupOptions, ArgumentsVector requestOptions,
                        Prerequisites *prerequisites) {
    FileItem *fileItem = getFileItemWithFileNumber(requestFileNumber);

    for (currentPass=1; currentPass <= numberOfPasses(); currentPass++) {
        assert(fileItem->name!=NULL);
        singlePass(startupOptions, requestOptions, prerequisites, fileItem->name);
        if (completionStringServed && !opensBrowsingSession(options.serverOperation))
            break;
    }
}


static void scanProjectStructure() {
    StringList *prunePaths = resolvePrunePaths();
    StringList *discoveredCUs = scanProjectForFilesAndIncludes(
        options.detectedProjectRoot, getProjectConfig()->sourceDirs, prunePaths, options.includeDirs);
    freeStringList(prunePaths);
    markMissingFilesAsDeleted(discoveredCUs);
    freeStringList(discoveredCUs);
}

/* Analysing within the cap is not worth a question (ADR-0032, time budget) */
protected bool needsConfirmationToAnalyseThatMany(int outOfDateCUs) {
    return outOfDateCUs > MAX_CUS_TO_REPARSE;
}

static int countCompilationUnits(void) {
    int count = 0;
    for (int i = getNextExistingFileNumber(0); i != -1; i = getNextExistingFileNumber(i + 1)) {
        FileItem *fi = getFileItemWithFileNumber(i);
        if (isCompilationUnit(fi->name) && !fi->isDeleted)
            count++;
    }
    return count;
}

bool setUpProject(char *fileName, ArgumentsVector startupOptions, ArgumentsVector requestOptions) {
    bool initialized = initializeProjectContext(fileName, startupOptions, requestOptions);
    if (!initialized) {
        /* No project configuration found - c-xrefactory cannot operate. */
        return false;
    }
    loadSnapshotFromStore();
    projectContextInitialized = true;
    return true;
}

static bool findChangedFiles(BuildList *buildList, ArgumentsVector startupOptions,
                             ArgumentsVector requestOptions) {
    loadAllOpenedEditorBuffers();

    /* Close preloaded buffers that the client no longer sends - the user has saved
     * and/or closed the file in the editor. Without this, the server would keep parsing
     * from preloaded content the client has dropped. */
    closeEditorBuffersNoLongerHeld(buildList);

    bool configChanged = false;
    /* A project is only found with its root, see applyConventionBasedDatabasePath() */
    assert(options.detectedProjectRoot[0] != '\0');
    if (isProjectConfigChanged()) {
        reloadProjectConfig(startupOptions, requestOptions);
        configChanged = true;
    }
    return configChanged;
}

static Prerequisites *scanIncludesOfChangedFiles(bool configChanged) {
    /* The first request, or a config change, scans
       everything, otherwise the changed files are rescanned */
    static bool scanDone = false;
    assert(projectContextInitialized);
    if (!scanDone || configChanged) {
        scanProjectStructure();
        scanDone = true;
    } else {
        rescanChangedFiles(options.includeDirs);
    }
    return collectPrerequisites();
}

static void removeReferences(bool configChanged, Prerequisites *prerequisites) {
    if (configChanged) {
        /* A config change is a change of every file (ADR-0035) */
        removeAllReferencesExceptIncludes();
        markAllCompilationUnitsStale();
    }
    removeReferencesOfChangedFiles(prerequisites);
}

/* Operations whose target is the symbols of the session on top */
static bool browsesSessionSymbols(ServerOperation operation) {
    return operation == OP_BROWSE_NEXT
        || operation == OP_BROWSE_PREVIOUS;
}

/* The reach of the session's symbols: the files declaring them come from the session,
 * since a changed header loses its references in the table until it is built again */
static void collectCUsReachingSymbolsOf(BuildList *buildList, Prerequisites *prerequisites,
                                        SessionStackEntry *session) {
    int *declaringFiles = malloc(MAX_FILES * sizeof(int));
    int fileCount = collectDeclaringFiles(session, declaringFiles, MAX_FILES);
    collectCUsReaching(buildList, prerequisites, declaringFiles, fileCount);
    free(declaringFiles);
}

static void collectGoal(ServerOperation operation, int fileNumber, BuildList *buildList,
                        BuildList *wholeProject, bool projectWasOpen, bool hasInputFile,
                        Prerequisites *prerequisites) {
    /* The held CUs that are out of date are in every code request's goal, so every code
     * request sees what is in the editor, but only in a project that was open already */
    if (projectWasOpen)
        collectOutOfDateHeldCUs(buildList, prerequisites);

    if (hasInputFile && stripsItsRequestCU(operation))
        collectRequestCUForStripping(buildList, prerequisites, fileNumber);

    if (hasInputFile && answersFromItsRequestCU(operation))
        collectRequestCUToBuild(buildList, prerequisites, fileNumber);

    /* An operation on the session's symbols: the CUs that reach the files declaring them */
    if (browsesSessionSymbols(operation)) {
        if (browsingStack.top != NULL)
            collectCUsReachingSymbolsOf(buildList, prerequisites, browsingStack.top);
    }
    /* Sibling CUs that share headers with the request file but are out of date,
     * e.g. on a cold start. A push builds the reach of its symbol instead, after the
     * request CU (buildTheReachOfTheSymbolAtTheCursor()) */
    else if (hasInputFile && !needsWholeProjectParsed(operation)
             && !looksUpTheSymbolAtTheCursor(operation))
        collectSiblingCUs(buildList, prerequisites, fileNumber);

    /* An operation on a name: every other CU that is out of date, built after asking */
    if (needsWholeProjectParsed(operation))
        collectOutOfDateCUsNotIn(wholeProject, buildList, prerequisites);
}

/* Above the budget the user is asked */
static bool okToAnalyse(ServerOperation operation, int outOfDateCUs) {
    if (operation == OP_PARSE_ALL)    /* Parsing everything is the request */
        return true;
    if (!needsConfirmationToAnalyseThatMany(outOfDateCUs))
        return true;
    if (options.presetAnswer != RC_NONE)
        return options.presetAnswer == RC_CONTINUE;
    char msg[TMP_STRING_SIZE];
    sprintf(msg, "%d of %d files need analysing. Analyse all before %s?", outOfDateCUs,
            countCompilationUnits(), parseAllPromptFor(operation));
    return ppcWaitConfirmation(msg);
}

static void buildAfterAsking(ServerOperation operation, ArgumentsVector startupOptions, BuildList *list) {
    int outOfDateCUs = buildListCount(list);
    if (okToAnalyse(operation, outOfDateCUs))
        buildKnowledgeOfAll(list, startupOptions);
}

/* The position of the identifier at the cursor, NO_POSITION if there is none, e.g. a push
 * on the file itself */
static Position positionOfTheCursor(int fileNumber, int cursorOffset) {
    if (cursorOffset <= 0)
        return NO_POSITION;
    EditorBuffer *buffer = findOrCreateAndLoadEditorBufferForFile(getFileItemWithFileNumber(fileNumber)->name);
    if (buffer == NULL)
        return NO_POSITION;
    EditorMarker cursor = {.buffer = buffer, .offset = cursorOffset};
    return positionOfIdentifierAtMarker(&cursor);
}

static bool anyIsAMacro(ReferenceableItem *items[], int count) {
    for (int i = 0; i < count; i++)
        if (items[i]->type == TypeMacro)
            return true;
    return false;
}

static void selectTheItemsAt(Position position, ReferenceableItem *items[], int count) {
    for (int i = 0; i < count; i++)
        selectReferenceableAtCursor(items[i], NO_POSITION, UsageNone, position, usageOfReferenceAt(items[i], position));
}

/* The build of the request CU has reported, or it was current */
static void parseSilentlyForTheSymbolAtTheCursor(ArgumentsVector startupOptions, ArgumentsVector requestOptions,
                                                 Prerequisites *prerequisites) {
    silenceMessages();
    processFile(startupOptions, requestOptions, prerequisites);
    resumeMessages();
}

static int itemsAt(Position position, ReferenceableItem *items[]) {
    int count = 0;
    if (position.file != NO_FILE_NUMBER)
        count = referenceableItemsAt(position, items, MAX_ITEMS_AT_A_POSITION);
    return count;
}

static bool lookupFailed(ReferenceableItem *items[], int count) {
    return count == 0 || anyIsAMacro(items, count);
}

/* The symbol at the cursor from the table. Nothing there, or a macro, whose #define the best
 * fit of the parse picks, is left to the parse. */
static void selectTheSymbolAtTheCursor(ArgumentsVector startupOptions, ArgumentsVector requestOptions,
                                       Prerequisites *prerequisites) {
    ReferenceableItem *items[MAX_ITEMS_AT_A_POSITION];
    Position position = positionOfTheCursor(requestFileNumber, options.cursorOffset);
    int count = itemsAt(position, items);

    if (lookupFailed(items, count))
        parseSilentlyForTheSymbolAtTheCursor(startupOptions, requestOptions, prerequisites);
    else
        selectTheItemsAt(position, items, count);
}

static void restoreRequestOptions(ArgumentsVector requestOptions) {
    /* A build starts each CU from the project's options without the request's
     * (initializeFileProcessing()), so the request gets its own back */
    deepCopyOptionsFromTo(&savedOptions, &options);
    processOptions(requestOptions, NULL);
}

static void collectCUsReachingItems(BuildList *reach, Prerequisites *prerequisites, ReferenceableItem *items[],
                                    int count) {
    int *declaringFiles = malloc(MAX_FILES * sizeof(int));
    int fileCount = collectDeclaringFilesOf(items, count, declaringFiles, MAX_FILES);
    collectCUsReaching(reach, prerequisites, declaringFiles, fileCount);
    free(declaringFiles);
}

/* Before the items at a position are looked up. The changed files are rescanned and
 * their references removed, and the request CU is built if it is out of date */
void prepareTheRequestFile(int fileNumber, ArgumentsVector startupOptions) {
    Prerequisites *prerequisites = scanIncludesOfChangedFiles(false);
    removeReferencesOfChangedFiles(prerequisites);
    BuildList *requestCU = newBuildList(MAX_FILES);
    collectRequestCUToBuild(requestCU, prerequisites, fileNumber);
    buildKnowledgeOfAll(requestCU, startupOptions);
    freeBuildList(requestCU);
    freePrerequisites(prerequisites);
}

/* The CUs that reach the files declaring the items, built when they are out of date. The
 * first call scans the project */
void buildTheReachOf(ReferenceableItem *items[], int count, ArgumentsVector startupOptions) {
    Prerequisites *prerequisites = scanIncludesOfChangedFiles(false);
    BuildList *reach = newBuildList(MAX_FILES);
    collectCUsReachingItems(reach, prerequisites, items, count);
    buildKnowledgeOfAll(reach, startupOptions);
    freeBuildList(reach);
    freePrerequisites(prerequisites);
}

/* Only a CU is built as the request CU, so in a header nothing may be known yet, and its
 * includers are what the answer needs. In a CU, nothing found is a local after a restart,
 * or no symbol, and the parse of the request CU is the answer */
static bool requestIsAHeader(int fileNumber) {
    return !isCompilationUnit(getFileItemWithFileNumber(fileNumber)->name);
}

/* The CUs that reach the files declaring the symbols at the cursor, a macro's #defines too.
 * When nothing is found, a header keeps its includers */
static void buildTheReachOfTheSymbolAtTheCursor(int fileNumber, int cursorOffset,
                                                ArgumentsVector startupOptions,
                                                ArgumentsVector requestOptions,
                                                Prerequisites *prerequisites) {
    restoreRequestOptions(requestOptions);
    ReferenceableItem *items[MAX_ITEMS_AT_A_POSITION];
    Position position = positionOfTheCursor(fileNumber, cursorOffset);
    int count = itemsAt(position, items);

    BuildList *reach = newBuildList(MAX_FILES);
    if (count > 0)
        collectCUsReachingItems(reach, prerequisites, items, count);
    else if (requestIsAHeader(fileNumber))
        collectSiblingCUs(reach, prerequisites, fileNumber);
    buildKnowledgeOfAll(reach, startupOptions);
    freeBuildList(reach);
}

static void parseForTheAnswer(ArgumentsVector startupOptions, ArgumentsVector requestOptions,
                              bool hasInputFile, Prerequisites *prerequisites) {
    restoreRequestOptions(requestOptions);

    if (opensBrowsingSession(options.serverOperation))
        pushEmptySession(&browsingStack);

    if (requiresProcessingInputFile(options.serverOperation)) {
        if (hasInputFile && looksUpTheSymbolAtTheCursor(options.serverOperation)) {
            selectTheSymbolAtTheCursor(startupOptions, requestOptions, prerequisites);
        } else if (hasInputFile) {
            processFile(startupOptions, requestOptions, prerequisites);
        } else if (options.serverOperation != OP_SEARCH) {
            errorMessage(ERR_ST, "No input file");
        }
    }
}

/* A project request reads the project configuration as it is now. Its seen token
   stays, and the next code request scans and removes for the change. */
static void rereadTheProjectConfiguration(ArgumentsVector startupOptions, ArgumentsVector requestOptions) {
    if (!projectContextInitialized)
        return;
    if (isProjectConfigChanged())
        reloadProjectConfig(startupOptions, requestOptions);
}

/* The project requests: answered from the project and the server, not from references
   (ADR-0039). They carry no preload, hold and release nothing, and build nothing. */
static bool isAProjectRequest(ServerOperation operation) {
    return operation == OP_GET_ENV_VALUE || operation == OP_GET_MEMBERSHIP
           || operation == OP_OPEN_PROJECT || operation == OP_ABOUT
           || operation == OP_DUMP; /* shows the table as it is, refreshing would change it */
}

static Prerequisites *prepareTheKnowledgeFor(ServerOperation operation, int fileNumber, int cursorOffset,
                                             ArgumentsVector startupOptions,
                                             ArgumentsVector requestOptions, bool projectWasOpen,
                                             bool hasInputFile)
{
    /* CHANGED */
    BuildList *buildList = newBuildList(MAX_FILES);
    bool configChanged = findChangedFiles(buildList, startupOptions, requestOptions);

    /* DISCOVER + SCAN */
    Prerequisites *prerequisites = scanIncludesOfChangedFiles(configChanged);

    /* REMOVE */
    removeReferences(configChanged, prerequisites);

    /* GOAL */
    BuildList *wholeProject = newBuildList(MAX_FILES);
    collectGoal(operation, fileNumber, buildList, wholeProject, projectWasOpen, hasInputFile, prerequisites);

    /* Another REMOVE... */
    stripRequestCU(buildList, fileNumber);

    /* BUILD */
    buildKnowledgeOfAll(buildList, startupOptions);
    buildAfterAsking(operation, startupOptions, wholeProject);

    /* REACH: a push builds the reach of the symbol it finds in the request CU */
    if (hasInputFile && looksUpTheSymbolAtTheCursor(operation))
        buildTheReachOfTheSymbolAtTheCursor(fileNumber, cursorOffset, startupOptions, requestOptions, prerequisites);

    freeBuildList(buildList);
    freeBuildList(wholeProject);

    return prerequisites;
}

void callServer(ArgumentsVector startupOptions, ArgumentsVector requestOptions) {

    ENTER();

    bool projectWasOpen = projectContextInitialized;
    bool hasInputFile = prepareInputFileForRequest();

    /* SETUP */
    if (!projectContextInitialized && options.serverOperation == OP_OPEN_PROJECT) {
        if (!setUpProject(options.projectToOpen, startupOptions, requestOptions)) {
            errorMessage(ERR_ST, NO_PROJECT_CONFIGURATION_MESSAGE);
            LEAVE();
            return;
        }
    }

    if (isAProjectRequest(options.serverOperation)) {
        /* The membership reads the include graph, and is asked right after the open */
        if (options.serverOperation == OP_OPEN_PROJECT)
            freePrerequisites(scanIncludesOfChangedFiles(false));
        rereadTheProjectConfiguration(startupOptions, requestOptions);
        LEAVE();
        return;
    }

    Prerequisites *prerequisites =
        prepareTheKnowledgeFor(options.serverOperation, requestFileNumber, options.cursorOffset, startupOptions, requestOptions, projectWasOpen, hasInputFile);

    /* ANSWER */
    parseForTheAnswer(startupOptions, requestOptions, hasInputFile, prerequisites);

    freePrerequisites(prerequisites);
    LEAVE();
}

static long millisecondsSince(struct timespec start) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (now.tv_sec - start.tv_sec) * 1000 + (now.tv_nsec - start.tv_nsec) / 1000000;
}

void server(ArgumentsVector args) {
    ArgumentsVector pipedOptions;

    ENTER();
    cxResizingBlocked = true;

    deepCopyOptionsFromTo(&options, &savedOptions);
    for(;;) {
        currentPass = ANY_PASS;
        deepCopyOptionsFromTo(&savedOptions, &options);
        /* The operation is the request's own, never the previous request's */
        options.serverOperation = OP_NONE;

        pipedOptions = readOptionsFromPipe();
        struct timespec requestStart;
        clock_gettime(CLOCK_MONOTONIC, &requestStart);
        // TODO -o option on command line should catch also file not found
        openOutputFile(options.outputFileName);
        //&dumpArguments(nargc, nargv);

        progressOffset = 0;
        progressFactor = 1;

        log_trace("Server: Getting request");
        clearHeldThisRequestFlags();
        initServer(pipedOptions);
        if (outputFile==stdout && options.outputFileName!=NULL) {
            openOutputFile(options.outputFileName);
        }
        if (options.serverOperation == OP_NONE) {
            /* Nothing to do, e.g. a request with only a -continue */
            if (options.presetAnswer != RC_NONE)
                log_warn("An answer without a request, it is ignored");
        } else if (lockedProject == NULL && needsAnOpenProject(options.serverOperation)) {
            errorMessage(ERR_ST, "No project is open - the client must send -openproject first");
        } else if (lockedProject != NULL && options.serverOperation == OP_OPEN_PROJECT) {
            char tmpBuff[TMP_BUFF_SIZE];
            sprintf(tmpBuff, "A project is already open: %s", lockedProject);
            errorMessage(ERR_ST, tmpBuff);
        } else {
            callServer(args, pipedOptions);
            if (options.serverOperation == OP_ABOUT) {
                aboutMessage();
            } else {
                answerEditorAction();
            }
        }

        closeAllEditorBuffersIfClosable();
        closeOutputFile();
        if (options.cxrefProtocol)
            ppcSynchronize();
        log_info("Request %s answered in %ld ms", operationNamesTable[options.serverOperation],
                 millisecondsSince(requestStart));
        log_trace("Server: Request answered");
    }
    LEAVE();
}
