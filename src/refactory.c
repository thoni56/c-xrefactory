#include "refactory.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "argumentsvector.h"
#include "commons.h"
#include "cpp_conditionals.h"
#include "cxref.h"
#include "editor.h"
#include "editorbuffer.h"
#include "editormarker.h"
#include "extract.h"
#include "filetable.h"
#include "globals.h"
#include "head.h"
#include "list.h"
#include "log.h"
#include "id.h"
#include "misc.h"
#include "move_function.h"
#include "options.h"
#include "organize_includes.h"
#include "parsers.h"
#include "parsing.h"
#include "position.h"
#include "ppc.h"
#include "progress.h"
#include "protocol.h"
#include "refactorings.h"
#include "referenceableitemtable.h"
#include "server.h"
#include "session.h"
#include "startup.h"
#include "undo.h"


#define RRF_CHARS_TO_PRE_CHECK_AROUND 1
#define MAX_NARGV_OPTIONS_COUNT 50


static EditorUndo *refactoringStartingPoint;

static char *serverDefaultArguments[] = {
    "c-xref",
    //& "-debug",
    "-server",
    NULL,
};


Options refactoringOptions;


static int argumentCount(char **argv) {
    int count;
    for (count = 0; *argv != NULL; count++, argv++)
        ;
    return count;
}

/* Interactive command loop for refactoring operations that need user input.
 *
 * Called from refactoring operations (like rename) when user interaction is needed,
 * typically via displayResolutionDialog() to handle name collisions or symbol selection.
 *
 * OPERATION:
 * - Reads commands from stdin via readOptionsFromPipe() (sent by editor/test driver)
 * - Processes interactive commands like -olcxmenufilter, -olcxfilter
 * - Continues looping until:
 *   1. -continuerefactoring is received (sets continueRefactoring = RC_CONTINUE)
 *   2. Empty input (pipedOptions.argc <= 1)
 *
 * IMPORTANT: After this function returns, control goes back to refactory() which
 * then exits the process. The editor should NOT send <exit> after -continuerefactoring.
 */
static void beInteractive(void) {
    ENTER();
    // Use a local copy so we don't clobber the server loop's global savedOptions
    static Options localSavedOptions;
    deepCopyOptionsFromTo(&options, &localSavedOptions);
    for (;;) {
        closeOutputFile();
        ppcSynchronize();
        deepCopyOptionsFromTo(&localSavedOptions, &options);

        ArgumentsVector args = {.argc = argumentCount(serverDefaultArguments), .argv = serverDefaultArguments};
        processOptions(args, NULL);

        ArgumentsVector pipedOptions = readOptionsFromPipe();
        openOutputFile(refactoringOptions.outputFileName);
        if (pipedOptions.argc <= 1)
            break;

        initServer(pipedOptions);
        if (options.continueRefactoring != RC_NONE)
            break;

        callServer(args, pipedOptions);
        answerEditorAction();
    }
    LEAVE();
}

// -------------------- end of interface to edit server sub-task ----------------------
////////////////////////////////////////////////////////////////////////////////////////

static void displayResolutionDialog(char *message, int messageType) {
    char buf[TMP_BUFF_SIZE];
    strcpy(buf, message);
    ppcDisplaySelection(buf, messageType);
    beInteractive();
}

#define STANDARD_SELECT_SYMBOLS_MESSAGE                                                                           \
    "Select classes in left window. These classes will be processed during refactoring. It is highly "            \
    "recommended to process whole hierarchy of related classes all at once. Unselection of any class and its "    \
    "exclusion from refactoring may cause changes in your program behaviour."
#define STANDARD_C_SELECT_SYMBOLS_MESSAGE                                                                         \
    "There are several symbols referred from this place. Continuing this refactoring will process the selected "  \
    "symbols all at once."

static void pushReferences(EditorMarker *point, ServerOperation operation, char *resolveMessage,
                           int messageType) {
    pushEmptySession(&browsingStack);
    browsingStack.top->operation = operation;

    for (int pass = 1; pass <= numberOfPasses(); pass++) {
        startCompilationUnitForPass(pass);
        startParsingBuffer(point->buffer, PARSE_TO_CREATE_REFERENCES);
        parsingConfig.cursorOffset = point->offset;
        callParser();
    }

    assert(browsingStack.top != NULL);
    if (browsingStack.top->hkSelectedSym == NULL) {
        errorMessage(ERR_ST, "No symbol found at the cursor.");
    }
    createSelectionMenuForOperation(browsingStack.top->operation);
    if (resolveMessage != NULL && showSelectionMenu(browsingStack.top->operation)) {
        displayResolutionDialog(resolveMessage, messageType);
    }
}

static void safetyCheck(EditorMarker *point) {
    ArgumentsVector startupOptions = {
        .argc = argumentCount(serverDefaultArguments),
        .argv = serverDefaultArguments
    };
    Prerequisites *prerequisites = collectPrerequisites();
    removeReferencesOfChangedFiles(prerequisites);
    BuildList *buildList = newBuildList(MAX_CUS_TO_REPARSE);
    collectOutOfDateHeldCUs(buildList, prerequisites);
    buildKnowledgeOfAll(buildList, startupOptions);
    freeBuildList(buildList);
    freePrerequisites(prerequisites);
    pushReferences(point, OP_INTERNAL_SAFETY_CHECK, NULL, 0);
}

static char *getIdentifierOnMarker_static(EditorMarker *marker) {
    EditorBuffer *buffer;
    char         *start, *end, *textMax, *textMin;
    static char   identifier[TMP_STRING_SIZE];

    buffer = marker->buffer;
    assert(buffer && buffer->allocation.text && marker->offset <= buffer->allocation.bufferSize);
    start    = buffer->allocation.text + marker->offset;
    textMin = buffer->allocation.text;
    textMax = buffer->allocation.text + buffer->allocation.bufferSize;
    // move to the beginning of identifier
    Language language = getLanguageFor(buffer->fileName);
    for (; start >= textMin && isIdentifierCharacter(*start, language); start--)
        ;
    for (start++; start < textMax && isdigit(*start); start++)
        ;
    // now get it
    for (end = start; end < textMax && isIdentifierCharacter(*end, language); end++)
        ;
    int length = end - start;
    assert(length < TMP_STRING_SIZE - 1);
    strncpy(identifier, start, length);
    identifier[length] = 0;

    return identifier;
}

static char *getStringInInclude_static(EditorMarker *marker) {
    EditorBuffer *buffer;
    char         *start, *end, *textMax, *textMin;
    static char   string[TMP_STRING_SIZE];

    buffer = marker->buffer;
    assert(buffer && buffer->allocation.text && marker->offset <= buffer->allocation.bufferSize);
    start   = buffer->allocation.text + marker->offset;
    textMin = buffer->allocation.text;
    textMax = buffer->allocation.text + buffer->allocation.bufferSize;

    // Move to the beginning of #include
    for (; start >= textMin && *start != '#'; start--)
        ;
    // TODO ensure we are on an '#include'?
    // Move to first quote or angle bracket
    for (start++; start < textMax && *start != '"' && *start != '<'; start++)
        ;
    // now get it
    for (end = start+1; end < textMax && *end != '"' && *end != '>'; end++)
        ;
    end++;                      /* Include the terminating character */

    int length = end - start;
    assert(length < TMP_STRING_SIZE - 1);
    strncpy(string, start, length);
    string[length] = 0;

    return string;
}

static void replaceString(EditorMarker *marker, int len, char *newString) {
    replaceStringInEditorBuffer(marker->buffer, marker->offset, len, newString,
                                strlen(newString), &editorUndo);
}

static void checkedReplaceString(EditorMarker *marker, char *oldString, char *newString) {
    char *stringInBuffer  = marker->buffer->allocation.text + marker->offset;
    int len = strlen(oldString);
    bool match = strncmp(oldString, stringInBuffer, len) == 0;
    if (match) {
        replaceString(marker, len, newString);
    } else {
        char tmpBuff[TMP_BUFF_SIZE];
        sprintf(tmpBuff, "checked replacement of '%s' to '%s' failed on '", oldString, newString);
        int d = strlen(tmpBuff);
        for (int i = 0; i < len; i++)
            tmpBuff[d++] = stringInBuffer[i];
        tmpBuff[d++] = '\'';
        tmpBuff[d++] = 0;
        errorMessage(ERR_INTERNAL, tmpBuff);
    }
}

// -------------------------- Undos

static void editorFreeSingleUndo(EditorUndo *uu) {
    if (uu->u.replace.str != NULL && uu->u.replace.strlen != 0) {
        switch (uu->operation) {
        case UNDO_REPLACE_STRING:
            free(uu->u.replace.str);
            break;
        case UNDO_RENAME_BUFFER:
            free(uu->u.rename.name);
            break;
        case UNDO_MOVE_BLOCK:
            break;
        default:
            errorMessage(ERR_INTERNAL, "Unknown operation to undo");
        }
    }
    free(uu);
}

typedef enum {
    GENERATE_FULL_OUTPUT,
    GENERATE_NO_OUTPUT,
} GenerateOutputKind;

static void editorApplyUndos(EditorUndo *undos, EditorUndo *until, EditorUndo **undoP, GenerateOutputKind generate) {
    EditorUndo   *u, *next;
    EditorMarker *m1, *m2;
    u = undos;
    while (u != until && u != NULL) {
        switch (u->operation) {
        case UNDO_REPLACE_STRING:
            if (generate == GENERATE_FULL_OUTPUT) {
                ppcReplace(u->buffer->fileName, u->u.replace.offset,
                           u->buffer->allocation.text + u->u.replace.offset, u->u.replace.size,
                           u->u.replace.str);
            }
            replaceStringInEditorBuffer(u->buffer, u->u.replace.offset, u->u.replace.size,
                                        u->u.replace.str, u->u.replace.strlen, undoP);

            break;
        case UNDO_RENAME_BUFFER:
            if (generate == GENERATE_FULL_OUTPUT) {
                ppcGotoOffsetPosition(u->buffer->fileName, 0);
                ppcGenRecord(PPC_MOVE_FILE_AS, u->u.rename.name);
            }
            renameEditorBuffer(u->buffer, u->u.rename.name, undoP);
            break;
        case UNDO_MOVE_BLOCK:
            m1 = newEditorMarker(u->buffer, u->u.moveBlock.offset);
            m2 = newEditorMarker(u->u.moveBlock.dbuffer, u->u.moveBlock.doffset);
            if (generate == GENERATE_FULL_OUTPUT) {
                ppcGotoMarker(m1);
                ppcValueRecord(PPC_REFACTORING_CUT_BLOCK, u->u.moveBlock.size, "");
            }
            moveBlockInEditorBuffer(m1, m2, u->u.moveBlock.size, undoP);
            if (generate == GENERATE_FULL_OUTPUT) {
                ppcGotoMarker(m1);
                ppcGenRecord(PPC_REFACTORING_PASTE_BLOCK, "");
            }
            freeEditorMarker(m2);
            freeEditorMarker(m1);
            break;
        default:
            errorMessage(ERR_INTERNAL, "Unknown operation to undo");
        }
        next = u->next;
        editorFreeSingleUndo(u);
        u = next;
    }
    assert(u == until);
}

static void editorUndoUntil(EditorUndo *until, EditorUndo **undoundo) {
    editorApplyUndos(editorUndo, until, undoundo, GENERATE_NO_OUTPUT);
    editorUndo = until;
}

void applyWholeRefactoringFromUndo(void) {
    EditorUndo *redoTrack;
    redoTrack = NULL;
    editorUndoUntil(refactoringStartingPoint, &redoTrack);
    editorApplyUndos(redoTrack, NULL, NULL, GENERATE_FULL_OUTPUT);
}


static void renameFromTo(EditorMarker *marker, char *originalName, char *newName) {
    char *actualName = getIdentifierOnMarker_static(marker);
    log_debug("renameFromTo: oldName='%s' actName='%s' offset=%d file='%s'",
              originalName, actualName, marker->offset, marker->buffer->fileName);
    assert(strcmp(actualName, originalName) == 0);
    checkedReplaceString(marker, originalName, newName);
}

static EditorMarker *createMarkerAt(EditorBuffer *buf, int offset) {
    if (offset >= 0)
        return newEditorMarker(buf, offset);
    else
        return NULL;
}

static EditorMarker *getPointFromOptions(EditorBuffer *buf) {
    assert(buf);
    return createMarkerAt(buf, refactoringOptions.cursorOffset);
}

static EditorMarker *getMarkFromOptions(EditorBuffer *buf) {
    assert(buf);
    return createMarkerAt(buf, refactoringOptions.markOffset);
}

static void pushMarkersAsReferences(EditorMarkerList **markers, SessionStackEntry *refs, char *name) {
    Reference *rr;

    rr = convertEditorMarkersToReferences(markers);
    for (BrowsingMenu *mm = refs->menu; mm != NULL; mm = mm->next) {
        if (strcmp(mm->referenceable.linkName, name) == 0) {
            for (Reference *r = rr; r != NULL; r = r->next) {
                addReferenceToList(r, &mm->referenceable.references);
            }
        }
    }
    freeReferences(rr);
    recomputeSelectedReferenceable(refs);
}

// ------------------------- Trivial prechecks --------------------------------------

static void askForReallyContinueConfirmation(void) {
    ppcAskConfirmation("The refactoring may change program behaviour, really continue?");
}

// ---------------------------------------------------------------------------------

static void putConflictsInSession(EditorMarkerList *diff1, EditorMarkerList *diff2,
                                  SessionStackEntry *diffrefs) {
    for (BrowsingMenu *mm = diffrefs->menu; mm != NULL; mm = mm->next) {
        mm->selected = true;
        mm->visible  = true;
        mm->filterLevel   = 07777777;
        // hack, freeing now all diffs computed by old method
        freeReferences(mm->referenceable.references);
        mm->referenceable.references = NULL;
    }
    pushMarkersAsReferences(&diff1, diffrefs, LINK_NAME_SAFETY_CHECK_MISSED);
    pushMarkersAsReferences(&diff2, diffrefs, LINK_NAME_SAFETY_CHECK_MISSED);
    freeEditorMarkerListButNotMarkers(diff1);
    freeEditorMarkerListButNotMarkers(diff2);
}

static void askAboutTheConflicts(void) {
    if (refactoringOptions.theRefactoring == AVR_RENAME_MODULE) {
        /* TODO: Handle whatever this for C! Does it even happen!?!? */
        displayResolutionDialog("The module already exists and is referenced in the original"
                                "project. Renaming will join two modules without possibility"
                                "of inverse refactoring",
                                PPCV_BROWSER_TYPE_WARNING);
    } else {
        displayResolutionDialog("These references may be misinterpreted after refactoring",
                                PPCV_BROWSER_TYPE_WARNING);
    }
}

static bool makeSafetyCheckAndUndo(EditorMarker *point, EditorMarkerList **occs, EditorUndo *startPoint,
                                   EditorUndo **redoTrack) {
    EditorMarker *defin = point;

    olcxPushSpecialCheckMenuSym(LINK_NAME_SAFETY_CHECK_MISSED);
    safetyCheck(defin);

    EditorMarkerList *chks = convertReferencesToEditorMarkers(browsingStack.top->references);

    EditorMarkerList *diff1, *diff2;
    editorMarkersDifferences(occs, &chks, &diff1, &diff2);

    freeEditorMarkerListAndMarkers(chks);

    editorUndoUntil(startPoint, redoTrack);

    SessionStackEntry *refs, *origrefs, *newrefs, *diffrefs;
    origrefs = newrefs = diffrefs = NULL;
    int pbflag; UNUSED pbflag;
    SAFETY_CHECK_GET_SYM_LISTS(refs, origrefs, newrefs, diffrefs, pbflag);
    assert(origrefs != NULL && newrefs != NULL && diffrefs != NULL);

    deleteSession(&browsingStack, newrefs);
    if (diff1 == NULL && diff2 == NULL) {
        /* No conflicts */
        return true;
    }
    /* The conflicts are on top while the dialog shows them */
    putConflictsInSession(diff1, diff2, diffrefs);
    askAboutTheConflicts();
    return false;
}

typedef struct collateSearch {
    Position position;
    char    *linkName;          /* out */
} CollateSearch;

static void findCollateSymbolAtPosition(ReferenceableItem *item, void *searchP) {
    CollateSearch *search = searchP;

    if (search->linkName != NULL || item->type != TypeCppCollate)
        return;
    for (Reference *r = item->references; r != NULL; r = r->next) {
        if (positionsAreEqual(r->position, search->position)) {
            search->linkName = item->linkName;
            return;
        }
    }
}

/* A name can be formed by ## instead of written out. The paste records a
   TypeCppCollate item, named with the ## still in it, at the position of the
   pasted token. Returns that name, or NULL. */
static char *pastedNameAtMarker(EditorMarker *marker) {
    CollateSearch search = {.position = makePositionFromEditorMarker(marker), .linkName = NULL};

    mapOverReferenceableItemTableWithPointer(findCollateSymbolAtPosition, &search);
    return search.linkName;
}

static Result precheckThatSymbolRefsCorresponds(char *oldName, EditorMarkerList *occurrences) {
    /* Pass 1: validate every occurrence resolves to the expected identifier.
     * A mismatch means the name was pasted together by ##, or the stored
     * position is stale - renaming any subset would leave the program in a
     * partially-edited state. Abort before emitting any client-side precheck
     * so the client never sees a partial stream. */
    for (EditorMarkerList *ll = occurrences; ll != NULL; ll = ll->next) {
        EditorMarker *marker = ll->marker;
        char *id = getIdentifierOnMarker_static(marker);
        if (strcmp(id, oldName) != 0) {
            char tmpBuff[TMP_BUFF_SIZE];
            char *pastedName = pastedNameAtMarker(marker);
            ppcGotoMarker(marker);
            if (pastedName != NULL) {
                sprintf(tmpBuff, "This '%s' is made by token pasting (%s). "
                                 "There is no text here to change.", oldName, pastedName);
            } else {
                sprintf(tmpBuff, "This reference does not point to '%s' (found '%s'). "
                                 "The stored position may be stale - try re-saving the file.", oldName, id);
            }
            errorMessage(ERR_ST, tmpBuff);
            return RESULT_ERR;
        }
    }
    /* Pass 2: emit client-side precheck for each occurrence. */
    for (EditorMarkerList *ll = occurrences; ll != NULL; ll = ll->next) {
        EditorMarker *marker = ll->marker;
        int offset1 = marker->offset - RRF_CHARS_TO_PRE_CHECK_AROUND;
        int offset2 = marker->offset + strlen(oldName) + RRF_CHARS_TO_PRE_CHECK_AROUND;
        if (offset1 < 0)
            offset1 = 0;
        if (offset2 >= marker->buffer->allocation.bufferSize)
            offset2 = marker->buffer->allocation.bufferSize - 1;
        EditorMarker *newMarker = newEditorMarker(marker->buffer, offset1);
        ppcPreCheck(newMarker, offset2 - offset1);
        freeEditorMarker(newMarker);
    }
    return RESULT_OK;
}

static void checkedRenameBuffer(EditorBuffer *buffer, char *newName, EditorUndo **undo) {
    if (editorFileExists(newName)) {
        char tmpBuff[TMP_BUFF_SIZE];
        sprintf(tmpBuff, "Renaming buffer %s to an existing file.\nCan I do this?", buffer->fileName);
        ppcAskConfirmation(tmpBuff);
    }
    renameEditorBuffer(buffer, newName, undo);
}

static void moveMarkerOverSpaces(EditorBuffer *buffer, EditorMarker *marker) {
    do {
        marker->offset++;
    } while (isspace(buffer->allocation.text[marker->offset]));
}

static EditorMarker *adjustMarkerForInclude(EditorMarker *marker) {
    EditorBuffer *buffer    = getOpenedAndLoadedEditorBuffer(marker->buffer->fileName);
    EditorMarker *newMarker = newEditorMarker(buffer, marker->offset);

    /* Skip markers that aren't on #include directives - identity references
     * for intermediate headers in the include chain point to #ifndef, not #include */
    if (buffer->allocation.text[newMarker->offset] != '#') {
        freeEditorMarker(newMarker);
        return NULL;
    }
    moveMarkerOverSpaces(buffer, newMarker);
    if (strncmp("include", &buffer->allocation.text[newMarker->offset], strlen("include")) != 0) {
        freeEditorMarker(newMarker);
        return NULL;
    }
    newMarker->offset += strlen("include");
    moveMarkerOverSpaces(buffer, newMarker);
    newMarker->offset++;
    return newMarker;
}

static void renameFile(EditorMarker *marker, char *newName) {
    checkedRenameBuffer(marker->buffer, newName, &editorUndo);
}

static void updateAllIncludeDirectives(EditorMarkerList *markers, char *currentIncludeFileName) {
    char newName[MAX_FILE_NAME_SIZE];
    char newPath[MAX_FILE_NAME_SIZE];
    char currentIncludeFilePath[MAX_FILE_NAME_SIZE];

    strcpy(newName, refactoringOptions.renameTo);
    strcpy(newPath, normalizeFileName_static(newName, cwd));
    strcpy(currentIncludeFilePath, normalizeFileName_static(currentIncludeFileName, cwd));

    EditorMarker *markerForTheFile = NULL;
    for (EditorMarkerList *l = markers; l != NULL; l = l->next) {
        // References for #include always points to the '#' but there is also one that
        // points to the first position in the include file. We need to adjust the
        // markers so they point to the filename, and ignore the marker that points to
        // the include file.
        if (strcmp(l->marker->buffer->fileName, currentIncludeFilePath) == 0) {
            markerForTheFile = l->marker;
        } else {
            EditorMarker *adjustedMarker = adjustMarkerForInclude(l->marker);
            if (adjustedMarker != NULL) {
                checkedReplaceString(adjustedMarker, currentIncludeFileName, newName);
            }
            freeEditorMarker(adjustedMarker);
        }
    }
    renameFile(markerForTheFile, newName);
}

static void simpleRename(EditorMarkerList *markerList, EditorMarker *marker, char *symbolName) {
    assert(refactoringOptions.theRefactoring != AVR_RENAME_INCLUDED_FILE);
    for (EditorMarkerList *l = markerList; l != NULL; l = l->next) {
        renameFromTo(l->marker, symbolName, refactoringOptions.renameTo);
    }
    ppcGotoMarker(marker);
}

static EditorMarkerList *getReferences(EditorMarker *point, char *resolveMessage,
                                       int messageType) {
    EditorMarkerList *occs;
    pushReferences(point, OP_INTERNAL_PUSH_FOR_RENAME, resolveMessage, messageType); /* TODO: WTF do we use "rename"?!? */
    if (browsingStack.top->hkSelectedSym == NULL)
        return NULL;
    occs = convertReferencesToEditorMarkers(browsingStack.top->references);
    return occs;
}

static EditorMarkerList *getAndPreCheckReferences(EditorMarker *point, char *nameOnPoint,
                                                      char *resolveMessage, int messageType) {
    EditorMarkerList *occs;
    occs = getReferences(point, resolveMessage, messageType);
    if (occs == NULL)
        return NULL;
    if (precheckThatSymbolRefsCorresponds(nameOnPoint, occs) != RESULT_OK) {
        freeEditorMarkerListAndMarkers(occs);
        return NULL;
    }
    return occs;
}

static void multipleReferencesInSamePlaceMessage(Reference *r) {
    char tmpBuff[TMP_BUFF_SIZE];
    ppcGotoPosition(r->position);
    sprintf(tmpBuff, "The reference at this place refers to multiple symbols. The refactoring will probably "
                     "damage your program. Do you really want to continue?");
    ppcAskConfirmation(tmpBuff);
}

static void checkForMultipleReferencesInSamePlace(SessionStackEntry *stackEntry, BrowsingMenu *menu) {
    ReferenceableItem *this = &menu->referenceable;

    assert(stackEntry && stackEntry->menu);
    ReferenceableItem *other = &stackEntry->menu->referenceable;

    BrowsingMenu *cms;
    bool matched = findMatchingBrowsingMenuItem(this, stackEntry, &cms, CHECK_IF_SELECTED);

    log_debug(":checking %s to %s (%d)", this->linkName, other->linkName, matched);
    if (!matched && haveSameBareName(this, other)) {
        log_debug("checking %s references", this->linkName);
        for (Reference *r = this->references; r != NULL; r = r->next) {
            if (isReferenceInList(r, stackEntry->references)) {
                multipleReferencesInSamePlaceMessage(r);
            }
        }
    }
}

static void multipleOccurrencesSafetyCheck(void) {
    SessionStackEntry *rstack;

    rstack = browsingStack.top;
    processSelectedReferences(rstack, checkForMultipleReferencesInSamePlace);
}

// -------------------------------------------- Rename

static void renameAtPoint(EditorMarker *point) {
    assert(refactoringOptions.theRefactoring == AVR_RENAME_SYMBOL);
    if (refactoringOptions.renameTo == NULL) {
        errorMessage(ERR_ST, "this refactoring requires -renameto=<new name> option");
    }

    char *message = STANDARD_C_SELECT_SYMBOLS_MESSAGE;

    char nameOnPoint[TMP_STRING_SIZE];
    EditorMarkerList *occurrences;
    strcpy(nameOnPoint, getIdentifierOnMarker_static(point));
    assert(strlen(nameOnPoint) < TMP_STRING_SIZE - 1);
    occurrences = getAndPreCheckReferences(point, nameOnPoint, message, PPCV_BROWSER_TYPE_INFO);
    if (occurrences == NULL)
        return;

    EditorUndo *undoStartPoint = editorUndo;

    multipleOccurrencesSafetyCheck();

    simpleRename(occurrences, point, nameOnPoint);
    //&dumpEditorBuffers();

    EditorUndo *redoTrack = NULL;
    if (!makeSafetyCheckAndUndo(point, &occurrences, undoStartPoint, &redoTrack)) {
        askForReallyContinueConfirmation();
    }

    editorApplyUndos(redoTrack, NULL, NULL, GENERATE_FULL_OUTPUT);

    ppcGotoMarker(point);

    freeEditorMarkerListAndMarkers(occurrences); // O(n^2)!
}

/* The text between the '=' and the ';' of a declaration, without the whitespace around it */
static bool readInitializer(DeclarationResult declaration, char initializer[]) {
    EditorMarker *equals = newEditorMarkerForPosition(declaration.initializer);
    EditorMarker *semicolon = newEditorMarkerForPosition(declaration.end);
    char *text = equals->buffer->allocation.text;
    int start = equals->offset + 1;
    int end = semicolon->offset;
    freeEditorMarker(equals);
    freeEditorMarker(semicolon);

    while (start < end && isspace(text[start]))
        start++;
    while (end > start && isspace(text[end - 1]))
        end--;
    if (end - start >= TMP_STRING_SIZE)
        return false;
    memcpy(initializer, text + start, end - start);
    initializer[end - start] = '\0';
    return true;
}

/* The whole lines of the declaration, from the start of its first line to after the newline
   that follows its ';'. Returns the start. */
static int removeDeclarationLines(EditorMarker *definition, int semicolon) {
    char *text = definition->buffer->allocation.text;
    int size = definition->buffer->allocation.bufferSize;

    int start = definition->offset;
    while (start > 0 && text[start - 1] != '\n')
        start--;
    int end = semicolon;
    while (end < size && text[end] != '\n')
        end++;
    if (end < size)
        end++;

    EditorMarker *lineStart = newEditorMarker(definition->buffer, start);
    replaceString(lineStart, end - start, "");
    freeEditorMarker(lineStart);
    return start;
}

/* NULL if nothing stops the variable from being inlined */
static char *whyTheUsesPreventInlining(EditorMarkerList *occurrences) {
    for (EditorMarkerList *l = occurrences; l != NULL; l = l->next) {
        if (l->usage == UsageLvalUsed)
            return "is assigned again";
        if (l->usage == UsageAddrUsed)
            return "has its address taken";
    }
    return NULL;
}

static char *whyTheDeclarationPreventsInlining(int useCount, DeclarationResult declaration) {
    if (declaration.found && declaration.declaratorCount != 1)
        return "is declared together with other variables";
    if (declaration.found && declaration.initializerIsBraces)
        return "has a brace initializer";
    if (declaration.found && declaration.initializerHasCall && useCount > 1)
        return "is initialized with a call and used more than once";
    if (!declaration.found || declaration.initializer.file == NO_FILE_NUMBER)
        return "has no initializer";
    return NULL;              /* No reason */
}

static void inlineVariable(EditorMarker *point) {
    char name[TMP_STRING_SIZE];
    strcpy(name, getIdentifierOnMarker_static(point));

    EditorMarkerList *occurrences = getReferences(point, STANDARD_C_SELECT_SYMBOLS_MESSAGE, PPCV_BROWSER_TYPE_INFO);
    if (occurrences == NULL)
        return;

    char *reason = whyTheUsesPreventInlining(occurrences);

    EditorMarker *definition = NULL;
    int useCount = 0;
    for (EditorMarkerList *l = occurrences; l != NULL; l = l->next) {
        if (isDefinitionUsage(l->usage))
            definition = l->marker;
        if (l->marker != definition)
            useCount++;
    }

    DeclarationResult declaration = {.found = false};
    if (definition != NULL)
        declaration = parseForDeclaration(definition);

    if (reason == NULL)
        reason = whyTheDeclarationPreventsInlining(useCount, declaration);

    char initializer[TMP_STRING_SIZE];
    if (reason == NULL && !readInitializer(declaration, initializer)) {
        reason = "has no initializer";
    }

    if (reason != NULL) {
        char message[TMP_STRING_SIZE + 90];
        sprintf(message, "'%s' %s, so it cannot be inlined", name, reason);
        errorMessage(ERR_ST, message);
        freeEditorMarkerListAndMarkers(occurrences);
        return;
    }

    if (precheckThatSymbolRefsCorresponds(name, occurrences) != RESULT_OK) {
        freeEditorMarkerListAndMarkers(occurrences);
        return;
    }

    char replacement[TMP_STRING_SIZE + 2];
    if (declaration.initializerPrecedence == PrecedencePostfix)
        strcpy(replacement, initializer);
    else
        sprintf(replacement, "(%s)", initializer);

    for (EditorMarkerList *l = occurrences; l != NULL; l = l->next)
        if (l->marker != definition)
            checkedReplaceString(l->marker, name, replacement);

    EditorMarker *semicolon = newEditorMarkerForPosition(declaration.end);
    int declarationLine = removeDeclarationLines(definition, semicolon->offset);
    freeEditorMarker(semicolon);

    applyWholeRefactoringFromUndo();

    EditorMarker *whereItWas = newEditorMarker(definition->buffer, declarationLine);
    ppcGotoMarker(whereItWas);
    freeEditorMarker(whereItWas);

    freeEditorMarkerListAndMarkers(occurrences);
}

static void updateIncludeGuard(char *includedFileName, char headerPath[]) {
    EditorBuffer *bufferForHeaderFile = findOrCreateAndLoadEditorBufferForFile(headerPath);
    if (bufferForHeaderFile != NULL) {
        char *text = bufferForHeaderFile->allocation.text;
        int textSize = bufferForHeaderFile->allocation.bufferSize;

        /* Find the first non-blank character */
        int pos = 0;
        while (pos < textSize && (text[pos] == ' ' || text[pos] == '\t' || text[pos] == '\n'))
            pos++;

        /* Check for #ifndef GUARD pattern */
        if (pos < textSize && strncmp(text + pos, "#ifndef ", 8) == 0) {
            int ifndefPos = pos + 8; /* position of the guard macro */
            /* Extract the guard macro name */
            int guardEnd = ifndefPos;
            while (guardEnd < textSize && text[guardEnd] != '\n' && text[guardEnd] != ' ')
                guardEnd++;
            int guardLen = guardEnd - ifndefPos;

            char oldGuard[MAX_FILE_NAME_SIZE];
            memcpy(oldGuard, text + ifndefPos, guardLen);
            oldGuard[guardLen] = '\0';

            /* Verify next non-blank line is #define with the same macro */
            int nextLine = guardEnd;
            while (nextLine < textSize && text[nextLine] == '\n')
                nextLine++;
            bool hasMatchingDefine = (nextLine < textSize && strncmp(text + nextLine, "#define ", 8) == 0
                                      && strncmp(text + nextLine + 8, oldGuard, guardLen) == 0);

            if (hasMatchingDefine) {
                int definePos = nextLine + 8; /* position of macro in #define */

                /* Build new guard: replace the old module prefix with new.
                 * Old prefix: uppercase filename "source.h" → "SOURCE_H"
                 * Preserves any suffix like "_INCLUDED" */
                char oldPrefix[MAX_FILE_NAME_SIZE], newPrefix[MAX_FILE_NAME_SIZE];
                strcpy(oldPrefix, includedFileName);
                for (char *p = oldPrefix; *p; p++) {
                    if (*p == '.')
                        *p = '_';
                    else
                        *p = toupper(*p);
                }
                strcpy(newPrefix, refactoringOptions.renameTo);
                for (char *p = newPrefix; *p; p++) {
                    if (*p == '.')
                        *p = '_';
                    else
                        *p = toupper(*p);
                }

                int oldPrefixLen = strlen(oldPrefix);
                /* Only replace if the guard starts with our expected prefix */
                if (strncmp(oldGuard, oldPrefix, oldPrefixLen) == 0) {
                    char newGuard[MAX_FILE_NAME_SIZE];
                    sprintf(newGuard, "%s%s", newPrefix, oldGuard + oldPrefixLen);

                    /* Replace #ifndef first, then #define.  EditorMarkers
                     * track position shifts, so order doesn't affect
                     * correctness.  This order matches the replay output. */
                    EditorMarker *m1 = newEditorMarker(bufferForHeaderFile, ifndefPos);
                    EditorMarker *m2 = newEditorMarker(bufferForHeaderFile, definePos);
                    checkedReplaceString(m1, oldGuard, newGuard);
                    checkedReplaceString(m2, oldGuard, newGuard);
                    freeEditorMarker(m1);
                    freeEditorMarker(m2);
                }
            }
        }
    }
}

static void renameCompanionFile(char headerPath[]) {
    char companionPath[MAX_FILE_NAME_SIZE];
    char newCompanionName[MAX_FILE_NAME_SIZE];

    /* Build current companion path: same as header but with .c suffix */
    strcpy(companionPath, headerPath);
    strcpy(getFileSuffix(companionPath), ".c");

    if (editorFileExists(companionPath)) {
        /* Build new name: renameTo already has .h, replace with .c */
        strcpy(newCompanionName, refactoringOptions.renameTo);
        strcpy(getFileSuffix(newCompanionName), ".c");

        EditorBuffer *buf = findOrCreateAndLoadEditorBufferForFile(companionPath);
        EditorMarker *marker = newEditorMarker(buf, 0);
        renameFile(marker, newCompanionName);
        freeEditorMarker(marker);
    }
}

static void appendSuffixToModuleName(char *moduleName, char *includeFileName, char *result) {
    char *suffix = getFileSuffix(includeFileName);
    sprintf(result, "%s%s", moduleName, suffix);
}

static void renameAtInclude(EditorMarker *point) {
    assert(refactoringOptions.theRefactoring == AVR_RENAME_INCLUDED_FILE
           || refactoringOptions.theRefactoring == AVR_RENAME_MODULE);

    if (refactoringOptions.renameTo == NULL) {
        errorMessage(ERR_ST, "this refactoring requires -renameto=<new name> option");
        return;
    }

    char *message = STANDARD_C_SELECT_SYMBOLS_MESSAGE;

    char includedFileName[TMP_STRING_SIZE];
    EditorMarkerList *occurrences;
    occurrences = getReferences(point, message, PPCV_BROWSER_TYPE_INFO);
    if (occurrences == NULL)
        return;
    strcpy(includedFileName, getStringInInclude_static(point));

    EditorUndo *undoStartPoint = editorUndo;

    /* Skip the multiple-occurrences safety check for include/module rename.
     * Identity references (UsageDefined at offset 0 of headers in the include
     * chain) cause false positives - they're not #include directives.
     *
     * NOTE: If we ever support renaming macro-based includes (#include MACRO),
     * the -pass feature could produce legitimate multiple symbols at the same
     * #include position.  In that case, this check should be reinstated with
     * identity references filtered out. */

    if (includedFileName[0] != '"') {
        errorMessage(ERR_ST, "Only quoted includes (#include \"...\") can be renamed");
        return;
    }

    char *includeFileName = &includedFileName[1];
    includedFileName[strlen(includedFileName)-1] = '\0';

    /* For module rename, the user provides the module name ("target"), not the
     * full filename ("target.h").  Append the original suffix so that
     * updateAllIncludeDirectives gets the correct header filename. */
    if (refactoringOptions.theRefactoring == AVR_RENAME_MODULE) {
        char headerFileName[MAX_FILE_NAME_SIZE];
        appendSuffixToModuleName(refactoringOptions.renameTo, includeFileName, headerFileName);
        allocateStringForOption(&refactoringOptions.renameTo, headerFileName);

    }

    /* For module rename, update include guard before updateAllIncludeDirectives
     * renames the file.  The undo/replay mechanism replays edits in forward
     * order, so guard edits must come before the file rename. */
    char headerPath[MAX_FILE_NAME_SIZE];
    strcpy(headerPath, normalizeFileName_static(includeFileName, cwd));

    if (refactoringOptions.theRefactoring == AVR_RENAME_MODULE) {
        updateIncludeGuard(includeFileName, headerPath);
    }

    updateAllIncludeDirectives(occurrences, includeFileName);

    /* For module rename, also rename the companion .c file */
    if (refactoringOptions.theRefactoring == AVR_RENAME_MODULE) {
        renameCompanionFile(headerPath);
    }

    EditorUndo *redoTrack = NULL;
    editorUndoUntil(undoStartPoint, &redoTrack);
    editorApplyUndos(redoTrack, NULL, NULL, GENERATE_FULL_OUTPUT);

    ppcGotoMarker(point);

    freeEditorMarkerListAndMarkers(occurrences); // O(n^2)!
}

static void clearParameterPositions(void) {
    parameterPosition      = NO_POSITION;
    parameterBeginPosition = NO_POSITION;
    parameterEndPosition   = NO_POSITION;
}

static void parseToTrackParameter(EditorMarker *point, int argn) {
    startCompilationUnit();
    startParsingBuffer(point->buffer, PARSE_TO_TRACK_PARAMETERS);
    parsingConfig.targetParameterIndex = argn;
    parsingConfig.cursorOffset = point->offset;

    pushEmptySession(&browsingStack);

    clearParameterPositions();
    callParser();

    popReferenceOnly();
}

static Result getParameterNamePosition(EditorMarker *point, char *fileName, int argn) {
    parseToTrackParameter(point, argn);

    if (parameterPosition.file != NO_FILE_NUMBER) {
        return RESULT_OK;
    } else {
        return RESULT_ERR;
    }
}

static Result validateReferencePointsToFunction(EditorMarker *marker, char *functionName) {
    char *nameAtMarker = getIdentifierOnMarker_static(marker);
    if (strcmp(nameAtMarker, functionName) != 0) {
        char tmpBuff[TMP_BUFF_SIZE];
        ppcGotoMarker(marker);
        sprintf(tmpBuff, "This reference is not pointing to the function name.");
        errorMessage(ERR_ST, tmpBuff);
        return RESULT_ERR;
    }
    return RESULT_OK;
}

static bool parameterLimitsAreKnown(void) {
    return parameterBeginPosition.file != NO_FILE_NUMBER && parameterEndPosition.file != NO_FILE_NUMBER;
}

static Result getParameterPosition(EditorMarker *point, char *functionOrMacroName, int argn) {
    char *nameOnPoint;

    nameOnPoint = getIdentifierOnMarker_static(point);
    if (strcmp(nameOnPoint, functionOrMacroName) != 0) {
        char tmpBuff[TMP_BUFF_SIZE];
        ppcGotoMarker(point);
        sprintf(tmpBuff, "This reference is not pointing to the function name.");
        errorMessage(ERR_ST, tmpBuff);
        return RESULT_ERR;
    }

    parseToTrackParameter(point, argn);

    Result result = RESULT_OK;
    if (!parameterLimitsAreKnown() || parameterBeginPosition.file == -1 || parameterEndPosition.file == -1) {
        ppcGotoMarker(point);
        errorMessage(ERR_INTERNAL, "Can't get end of parameter.");
        result = RESULT_ERR;
    }
    // check some logical preconditions,
    if (parameterBeginPosition.file != parameterEndPosition.file ||
        parameterBeginPosition.line > parameterEndPosition.line ||
        (parameterBeginPosition.line == parameterEndPosition.line &&
         parameterBeginPosition.col > parameterEndPosition.col)) {
        char tmpBuff[TMP_BUFF_SIZE];
        ppcGotoMarker(point);
        sprintf(tmpBuff, "Something went wrong analysing this parameter, can't get reasonable parameter limits.");
        errorMessage(ERR_ST, tmpBuff);
        result = RESULT_ERR;
    }

    return result;
}

// !!!!!!!!! point and endMarker can be the same marker !!!!!!
static int addStringAsParameter(EditorMarker *point, EditorMarker *endMarkerOrMark, char *fileName,
                                int argumentNumber, char *parameterDeclaration) {
    char         *text;
    char          insertionText[REFACTORING_TMP_STRING_SIZE];
    char         *separator1, *separator2;
    int           insertionOffset;
    EditorMarker *beginMarker;

    insertionOffset = -1;
    Result rr = getParameterPosition(point, fileName, argumentNumber);
    if (rr != RESULT_OK) {
        errorMessage(ERR_INTERNAL, "Problem while adding parameter");
        return insertionOffset;
    }
    if (argumentNumber > parameterCount + 1) {
        errorMessage(ERR_ST, "Parameter number out of limits");
        return insertionOffset;
    }


    text = point->buffer->allocation.text;

    if (endMarkerOrMark == NULL) {
        beginMarker = newEditorMarkerForPosition(parameterBeginPosition);
    } else {
        beginMarker = endMarkerOrMark;
        assert(beginMarker->buffer->fileNumber == parameterBeginPosition.file);
        moveEditorMarkerToLineAndColumn(beginMarker, parameterBeginPosition.line,
                                        parameterBeginPosition.col);
    }

    separator1 = "";
    separator2 = "";
    if (positionsAreEqual(parameterBeginPosition, parameterEndPosition)) {
        if (text[beginMarker->offset] == '(') {
            // function with no parameter
            beginMarker->offset++;
            separator1 = "";
            separator2 = "";
        } else if (text[beginMarker->offset] == ')') {
            // beyond limit
            separator1 = ", ";
            separator2 = "";
        } else {
            char tmpBuff[TMP_BUFF_SIZE];
            ppcGotoMarker(point);
            sprintf(tmpBuff,
                    "Something went wrong here, probably different parameter coordinates at different cpp passes.");
            FATAL_ERROR(ERR_INTERNAL, tmpBuff, EXIT_FAILURE);
            assert(0);
        }
    } else {
        if (text[beginMarker->offset] == '(') {
            separator1 = "";
            separator2 = ", ";
        } else {
            separator1 = " ";
            separator2 = ",";
        }
        beginMarker->offset++;
    }

    int replacementLength = 0;

    if (parameterListIsVoid) {
        /* Then we neeed to remove the "void", or rather everything between the "()" */
        replacementLength = parameterEndPosition.col - parameterBeginPosition.col - 1;
        separator2        = ""; /* And there should be no separator after the new parameter */
    }

    sprintf(insertionText, "%s%s%s", separator1, parameterDeclaration, separator2);
    assert(strlen(parameterDeclaration) < REFACTORING_TMP_STRING_SIZE - 1);

    insertionOffset = beginMarker->offset;
    replaceString(beginMarker, replacementLength, insertionText);

    if (endMarkerOrMark == NULL) {
        freeEditorMarker(beginMarker);
    }

    return insertionOffset;
}

static int isThisSymbolUsed(EditorMarker *marker) {
    int refn;
    pushReferences(marker, OP_INTERNAL_PUSH_FOR_USAGE_CHECK, STANDARD_SELECT_SYMBOLS_MESSAGE, PPCV_BROWSER_TYPE_INFO);
    LIST_LEN(refn, Reference, browsingStack.top->references);
    popReferenceOnly();
    return refn > 1;
}

static int isParameterUsedExceptRecursiveCalls(EditorMarker *pmarker) {
    // TODO: simplification for now - is it used at all?
    return isThisSymbolUsed(pmarker);
}

typedef enum {
    CHECK_FOR_ADD_PARAM,
    CHECK_FOR_DEL_PARAM
} ParameterCheckKind;

static void checkThatParameterIsUnused(EditorMarker *marker, char *functionName, int argn,
                                       ParameterCheckKind checkKind) {
    char          parameterName[TMP_STRING_SIZE];

    Result result = getParameterNamePosition(marker, functionName, argn);
    if (result != RESULT_OK) {
        ppcAskConfirmation("Can not parse parameter definition, continue anyway?");
        return;
    }

    EditorMarker *positionMarker = newEditorMarkerForPosition(parameterPosition);
    strncpy(parameterName, getIdentifierOnMarker_static(positionMarker), TMP_STRING_SIZE);
    parameterName[TMP_STRING_SIZE - 1] = 0;
    if (isParameterUsedExceptRecursiveCalls(positionMarker)) {
        char tmpBuff[TMP_BUFF_SIZE];
        if (checkKind == CHECK_FOR_ADD_PARAM) {
            sprintf(tmpBuff, "parameter '%s' clashes with an existing symbol, continue anyway?", parameterName);
            ppcAskConfirmation(tmpBuff);
        } else if (checkKind == CHECK_FOR_DEL_PARAM) {
            sprintf(tmpBuff, "parameter '%s' is used, delete it anyway?", parameterName);
            ppcAskConfirmation(tmpBuff);
        } else {
            assert(0);
        }
    }
    freeEditorMarker(positionMarker);
}

static void addParameter(EditorMarker *pos, char *fname, int argumentNumber, Usage usage) {
    if (isDefinitionOrDeclarationUsage(usage)) {
        if (addStringAsParameter(pos, NULL, fname, argumentNumber, refactoringOptions.refactorParameterName) != -1)
            // now check that there is no conflict
            if (isDefinitionUsage(usage))
                checkThatParameterIsUnused(pos, fname, argumentNumber, CHECK_FOR_ADD_PARAM);
    } else {
        addStringAsParameter(pos, NULL, fname, argumentNumber, refactoringOptions.refactorParameterValue);
    }
}

/* A function's only parameter leaves (void), since before C23 () declares a
 * function without a prototype. A macro's () is right */
static void deleteParameter(EditorMarker *marker, char *fname, int argumentNumber, Usage usage,
                            bool isMacro) {
    char         *text;
    EditorMarker *m1, *m2;

    Result res = getParameterPosition(marker, fname, argumentNumber);
    if (res != RESULT_OK)
        return;

    m1 = newEditorMarkerForPosition(parameterBeginPosition);
    m2 = newEditorMarkerForPosition(parameterEndPosition);

    text = marker->buffer->allocation.text;

    if (positionsAreEqual(parameterBeginPosition, parameterEndPosition)) {
        if (text[m1->offset] == '(') {
            // function with no parameter
        } else if (text[m1->offset] == ')') {
            // beyond limit
        } else {
            FATAL_ERROR(ERR_INTERNAL,
                       "Something goes wrong, probably different parameter coordinates at different cpp passes.",
                       EXIT_FAILURE);
            assert(0);
        }
        errorMessage(ERR_ST, "Parameter number out of limits");
    } else {
        bool onlyParameter = text[m1->offset] == '(' && text[m2->offset] == ')';
        if (text[m1->offset] == '(') {
            m1->offset++;
            if (text[m2->offset] == ',') {
                m2->offset++;
                // here pass also blank symbols
            }
            moveEditorMarkerToNonBlank(m2, 1);
        }
        if (isDefinitionUsage(usage)) {
            // this must be at the end, because it discards values
            // of parameterBeginPosition and parameterEndPosition
            checkThatParameterIsUnused(marker, fname, argumentNumber, CHECK_FOR_DEL_PARAM);
        }

        assert(m1->offset <= m2->offset);
        bool leavesVoid = onlyParameter && isDefinitionOrDeclarationUsage(usage) && !isMacro;
        replaceString(m1, m2->offset - m1->offset, leavesVoid ? "void" : "");
    }
    freeEditorMarker(m1);
    freeEditorMarker(m2);
}

static void moveParameter(EditorMarker *marker, char *fname, int argFrom, int argTo) {
    char         *text;
    char          par[REFACTORING_TMP_STRING_SIZE];
    int           plen;
    EditorMarker *m1, *m2;

    Result res = getParameterPosition(marker, fname, argFrom);
    if (res != RESULT_OK)
        return;

    m1 = newEditorMarkerForPosition(parameterBeginPosition);
    m2 = newEditorMarkerForPosition(parameterEndPosition);

    text      = marker->buffer->allocation.text;
    plen      = 0;
    par[plen] = 0;

    if (positionsAreEqual(parameterBeginPosition, parameterEndPosition)) {
        if (text[m1->offset] == '(') {
            // function with no parameter
        } else if (text[m1->offset] == ')') {
            // beyond limit
        } else {
            FATAL_ERROR(ERR_INTERNAL,
                       "Something goes wrong, probably different parameter coordinates at different cpp passes.",
                       EXIT_FAILURE);
            assert(0);
        }
        errorMessage(ERR_ST, "Parameter out of limit");
    } else {
        m1->offset++;
        moveEditorMarkerToNonBlank(m1, 1);
        m2->offset--;
        moveEditorMarkerToNonBlank(m2, -1);
        m2->offset++;
        assert(m1->offset <= m2->offset);
        plen = m2->offset - m1->offset;
        strncpy(par, MARKER_TO_POINTER(m1), plen);
        par[plen] = 0;
        deleteParameter(marker, fname, argFrom, UsageUsed, false);
        addStringAsParameter(marker, NULL, fname, argTo, par);
    }
    freeEditorMarker(m1);
    freeEditorMarker(m2);
}

/* The first definition or declaration says how many parameters there are. A
 * parameter list of (void) has none */
static bool hasParameterToDelete(EditorMarkerList *occurrences, char *functionName, int argn) {
    for (EditorMarkerList *l = occurrences; l != NULL; l = l->next) {
        if (!isDefinitionOrDeclarationUsage(l->usage))
            continue;
        if (getParameterPosition(l->marker, functionName, argn) != RESULT_OK)
            return false;
        if (argn > parameterCount) {
            errorMessage(ERR_ST, "Parameter number out of limits");
            return false;
        }
        return true;
    }
    return true;
}

/* A use that is not a call, e.g. a function pointer value, has no argument list. An
 * argument of a macro that calls it gets the list in the macro body, which is before the use */
static bool hasAnArgumentList(EditorMarker *marker, int argn) {
    parseToTrackParameter(marker, argn);
    Position use = makePositionFromEditorMarker(marker);
    return parameterLimitsAreKnown() && parameterBeginPosition.file == use.file
        && positionIsLessThan(use, parameterBeginPosition);
}

/* The argument that the manipulation needs is beyond the call's arguments */
static bool isBeyondTheArguments(int manipulation, int argn1, int argn2) {
    switch (manipulation) {
    case AVR_ADD_PARAMETER:
        return argn1 > parameterCount + 1;
    case AVR_DEL_PARAMETER:
        return argn1 > parameterCount;
    case AVR_MOVE_PARAMETER:
        return argn1 > parameterCount || argn2 > parameterCount;
    }
    return false;
}

static void refuseThisUse(EditorMarker *marker, char message[]) {
    ppcGotoMarker(marker);
    errorMessage(ERR_ST, message);
}

static void applyParameterManipulationToFunction(char *functionName, EditorMarkerList *occurrences,
                                                 int manipulation, int argn1, int argn2, bool isMacro) {
    int progress, count;

    /* Pass 1: validate every occurrence resolves to the expected function name,
     * that every use that is not a definition or declaration is a call, and that
     * every list has the parameter.
     * A mismatch means the reference position is stale or composed - refactoring
     * any subset would leave the program in a partially-edited state. Abort early
     * so no undo records get queued. */
    for (EditorMarkerList *l = occurrences; l != NULL; l = l->next) {
        if (l->usage == UsageUndefinedMacro)
            continue;
        if (validateReferencePointsToFunction(l->marker, functionName) != RESULT_OK)
            return;
        if (!isDefinitionOrDeclarationUsage(l->usage)) {
            if (!hasAnArgumentList(l->marker, argn1)) {
                refuseThisUse(l->marker, "This use is not a call, you need to manually change how its arguments are built.");
                return;
            }
        } else {
            parseToTrackParameter(l->marker, argn1);
        }
        if (isBeyondTheArguments(manipulation, argn1, argn2)) {
            refuseThisUse(l->marker, "Parameter number out of limits");
            return;
        }
    }
    if (manipulation == PPC_AVR_DEL_PARAMETER && !isMacro
        && !hasParameterToDelete(occurrences, functionName, argn1))
        return;

    /* TODO Is it guaranteed that the occurrences always starts with Defined/Declared? */
    LIST_LEN(count, EditorMarkerList, occurrences);
    progress = 0;
    for (EditorMarkerList *l = occurrences; l != NULL; l = l->next) {
        if (l->usage != UsageUndefinedMacro) {
            if (manipulation == PPC_AVR_ADD_PARAMETER) {
                addParameter(l->marker, functionName, argn1, l->usage);
            } else if (manipulation == PPC_AVR_DEL_PARAMETER) {
                deleteParameter(l->marker, functionName, argn1, l->usage, isMacro);
            } else if (manipulation == PPC_AVR_MOVE_PARAMETER) {
                moveParameter(l->marker, functionName, argn1, argn2);
            } else {
                errorMessage(ERR_INTERNAL, "unknown parameter manipulation");
                break;
            }
        }
        writeRelativeProgress((100 * progress++)/count);
    }
    writeRelativeProgress(100);
}

// -------------------------------------- ParameterManipulations

static void applyParameterManipulation(EditorMarker *point, int manipulation, int argn1,
                                       int argn2) {
    char              nameOnPoint[TMP_STRING_SIZE];
    EditorMarkerList *occurrences;

    strcpy(nameOnPoint, getIdentifierOnMarker_static(point));
    pushReferences(point, OP_INTERNAL_PUSH_FOR_ARGUMENT_MANIPULATION, STANDARD_SELECT_SYMBOLS_MESSAGE, PPCV_BROWSER_TYPE_INFO);
    occurrences = convertReferencesToEditorMarkers(browsingStack.top->references);
    bool isMacro = browsingStack.top->hkSelectedSym != NULL
        && browsingStack.top->hkSelectedSym->referenceable.type == TypeMacro;

    ppcGotoMarker(point);

    applyParameterManipulationToFunction(nameOnPoint, occurrences, manipulation, argn1, argn2, isMacro);
    freeEditorMarkerListAndMarkers(occurrences); // O(n^2)!
}

static void parameterManipulation(EditorMarker *point, int manip, int argn1, int argn2) {
    applyParameterManipulation(point, manip, argn1, argn2);
    // and generate output
    applyWholeRefactoringFromUndo();
    ppcGotoMarker(point);
}

// -------------------  Extract

static bool mayExtractDifferentlyInPasses(EditorMarker *point) {
    if (numberOfPasses() <= 1)
        return false;
    DefinitionBoundariesResult bounds = parseForFunctionBoundaries(point);
    if (!bounds.found)
        return false;
    EditorMarker *begin = newEditorMarkerForPosition(bounds.begin);
    EditorMarker *end = newEditorMarkerForPosition(bounds.end);
    bool found = containsCppConditional(point->buffer->allocation.text, begin->offset, end->offset);
    freeEditorMarker(begin);
    freeEditorMarker(end);
    return found;
}

static void parseToExtract(EditorMarker *point, EditorMarker *mark, ExtractMode extractMode) {
    if (mayExtractDifferentlyInPasses(point)) {
        errorMessage(ERR_ST, "The function seems to contain preprocessor conditionals. "
                             "Some of the passes could extract it differently.");
        return;
    }

    startCompilationUnit();
    startParsingBuffer(point->buffer, PARSE_TO_EXTRACT);

    parsingConfig.cursorOffset = point->offset;
    parsingConfig.markOffset = mark->offset;
    parsingConfig.extractMode = extractMode;

    callParser();
}

static void extractFunction(EditorMarker *point, EditorMarker *mark) {
    parseToExtract(point, mark, EXTRACT_FUNCTION);
}

static void extractMacro(EditorMarker *point, EditorMarker *mark) {
    parseToExtract(point, mark, EXTRACT_MACRO);
}

static void extractVariable(EditorMarker *point, EditorMarker *mark) {
    parseToExtract(point, mark, EXTRACT_VARIABLE);
}

void serverPerformRefactoring(void) {
    ENTER();

    deepCopyOptionsFromTo(&options, &refactoringOptions);
    refactoringOptions.serverOperation = OP_INTERNAL_LIST;

    loadAllOpenedEditorBuffers();

    if (requestFileNumber == NO_FILE_NUMBER) {
        errorMessage(ERR_ST, "No input file for refactoring");
        LEAVE();
        return;
    }

    /* Read before the nested server calls below, which set their own request file */
    EditorBuffer *buf = findOrCreateAndLoadEditorBufferForFile(getFileItemWithFileNumber(requestFileNumber)->name);

    EditorMarker *point = getPointFromOptions(buf);
    EditorMarker *mark  = getMarkFromOptions(buf);

    refactoringStartingPoint = editorUndo;

    /* Server is already initialized - no mainTaskEntryInitialisations needed */

    progressFactor = 1;

    switch (refactoringOptions.theRefactoring) {
    case AVR_RENAME_SYMBOL:
        progressFactor = 3;
        renameAtPoint(point);
        break;
    case AVR_EXTRACT_FUNCTION:
        extractFunction(point, mark);
        break;
    case AVR_EXTRACT_MACRO:
        extractMacro(point, mark);
        break;
    case AVR_EXTRACT_VARIABLE:
        extractVariable(point, mark);
        break;
    case AVR_INLINE_VARIABLE:
        inlineVariable(point);
        break;
    case AVR_ADD_PARAMETER:
    case AVR_DEL_PARAMETER:
    case AVR_MOVE_PARAMETER:
        progressFactor = 3;
        parameterManipulation(point, refactoringOptions.theRefactoring, refactoringOptions.parameterNumber,
                              refactoringOptions.toParameterNumber);
        break;
    case AVR_RENAME_MODULE:
    case AVR_RENAME_INCLUDED_FILE:
        progressFactor = 2;
        renameAtInclude(point);
        break;
    case AVR_MOVE_FUNCTION:
        progressFactor = 2;
        moveFunction(point);
        break;
    case AVR_ORGANIZE_INCLUDES:
        organizeIncludes(point);
        break;
    default:
        errorMessage(ERR_ST, "This refactoring is not yet supported via server");
        break;
    }

    writeRelativeProgress(0);
    writeRelativeProgress(100);

    LEAVE();
}
