#include "parsing.h"

#include "editorbuffer.h"
#include "editormarker.h"
#include "filedescriptor.h"
#include "filetable.h"
#include "globals.h"
#include "log.h"
#include "misc.h"
#include "options.h"
#include "parsers.h"
#include "position.h"
#include "startup.h"
#include "yylex.h"


/* Global parsing configuration - set before parsing starts */
ParsingConfig parsingConfig;
ParsingResult parsingResult;


int currentFileNumber = -1;     /* Currently parsed file, maybe a header file */


ParsePurpose getParserPurpose(ServerOperation serverOp) {
    switch (serverOp) {
        case OP_COMPLETION:
            return PARSE_TO_COMPLETE;
        default:
            return PARSE_TO_CREATE_REFERENCES;
    }
}


void syncParsingConfigFromOptions(Options options) {
    parsingConfig.purpose = getParserPurpose(options.serverOperation);

    parsingConfig.includeDirs = options.includeDirs;
    parsingConfig.defines = options.definitionStrings;

    parsingConfig.cursorOffset = options.cursorOffset;
    parsingConfig.markOffset = options.markOffset;
    parsingConfig.targetParameterIndex = options.index;

    parsingConfig.positionOfSelectedReference = NO_POSITION;
}

void setupParsingConfig(int fileNumber) {
  syncParsingConfigFromOptions(options);
  parsingConfig.fileNumber = fileNumber;
  parsingConfig.fileName = getFileItemWithFileNumber(fileNumber)->name;
  parsingConfig.language = getLanguageFor(parsingConfig.fileName);
}

void clearParameterPositions(void) {
    parameterPosition = NO_POSITION;
    parameterBeginPosition = NO_POSITION;
    parameterEndPosition = NO_POSITION;
}

bool needsReferenceAtCursor(ParsePurpose purpose) {
    return purpose != PARSE_TO_EXTRACT
        && purpose != PARSE_TO_COMPLETE
        && purpose != PARSE_TO_VALIDATE_MOVE_TARGET;
}

bool allowsDuplicateReferences(ParsePurpose purpose) {
    return purpose == PARSE_TO_EXTRACT;
}

/* The operation's own fields, e.g. the cursor offset, are set after this,
 * since the setup takes the rest from the options */
void startParsingBuffer(EditorBuffer *buffer, ParsePurpose purpose) {
    initInput(NULL, buffer, "\n", buffer->fileName);

    setupParsingConfig(buffer->fileNumber);
    parsingConfig.purpose = purpose;
}

static void parseFor(EditorMarker *marker, ParsePurpose purpose) {
    startCompilationUnit();
    startParsingBuffer(marker->buffer, purpose);
    parsingConfig.cursorOffset = marker->offset;

    /* Clear previous results */
    parsingResult = (ParsingResult){
        .function = {.found = false, .begin = NO_POSITION, .end = NO_POSITION},
        .variable = {.found = false, .begin = NO_POSITION, .end = NO_POSITION},
        .declaration = {.found = false},
        .moveTargetAccepted = false
    };

    callParser();
}

bool isValidMoveTarget(EditorMarker *target) {
    parseFor(target, PARSE_TO_VALIDATE_MOVE_TARGET);
    return parsingResult.moveTargetAccepted;
}

void parseForParameterList(EditorMarker *point, int argn) {
    startCompilationUnit();
    startParsingBuffer(point->buffer, PARSE_TO_TRACK_PARAMETERS);
    parsingConfig.targetParameterIndex = argn;
    parsingConfig.cursorOffset = point->offset;

    clearParameterPositions();
    callParser();
}

DefinitionBoundariesResult parseForFunctionBoundaries(EditorMarker *marker) {
    parseFor(marker, PARSE_TO_GET_FUNCTION_BOUNDS);
    return parsingResult.function;
}

DefinitionBoundariesResult parseForDefinitionBoundaries(EditorMarker *marker) {
    parseFor(marker, PARSE_TO_GET_FUNCTION_BOUNDS);
    if (parsingResult.function.found)
        return parsingResult.function;
    return parsingResult.variable;
}

DeclarationResult parseForDeclaration(EditorMarker *marker) {
    parseFor(marker, PARSE_TO_GET_DECLARATION);
    return parsingResult.declaration;
}

void initializeParsingSubsystem(void) {
    initializeCoreSubsystems();

    /* Copy preset options as baseline (file suffixes, defaults, etc.)
     * This gives us the same baseline as XRef mode without the expensive
     * project discovery and compiler interrogation that initializeFileProcessing does. */
    deepCopyOptionsFromTo(&presetOptions, &options);

    /* Override mode to ServerMode - required by parser assertions */
    options.mode = ServerMode;

    /* Prevent lowercasing of filenames on case-sensitive filesystems.
     * This ensures buffer lookups match how files were stored during didOpen. */
    options.fileNamesCaseSensitive = true;

    saveProjectBaseline();
}

void parseToCreateReferences(const char *fileName) {
    EditorBuffer *buffer;

    /* Try to get editor buffer first (preferred for LSP, refactoring, xref with open editors) */
    buffer = getOpenedAndLoadedEditorBuffer((char *)fileName);

    /* Fall back to disk file if editor buffer not found (common in xref batch mode) */
    if (buffer == NULL) {
        buffer = findOrCreateAndLoadEditorBufferForFile((char *)fileName);
        if (buffer == NULL) {
            log_error("parseToCreateReferences: Could not open '%s'", fileName);
            return;
        }
    }

    startParsingBuffer(buffer, PARSE_TO_CREATE_REFERENCES);

    log_trace("parseToCreateReferences: Parsing '%s' as %s", fileName,
              parsingConfig.language == LANG_YACC ? "YACC" : "C");

    /* Parse the file - populating the ReferenceableItemTable */
    callParser();

    log_trace("parseToCreateReferences: Completed parsing '%s'", fileName);
}
