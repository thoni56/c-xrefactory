#ifndef OPTIONS_H_INCLUDED
#define OPTIONS_H_INCLUDED

#include <stdbool.h>
#include <stdio.h>

#include "argumentsvector.h"
#include "constants.h"
#include "memory.h"
#include "position.h"
#include "refactorings.h"
#include "server.h"
#include "stringlist.h"


#define END_OF_OPTIONS_STRING "end-of-options"


typedef enum {
    UndefinedMode = 0,
    ServerMode
} Mode;

typedef struct variable {
    char *name;
    char *value;
} Variable;

typedef enum resolveDialog {
    RESOLVE_DIALOG_DEFAULT,
    RESOLVE_DIALOG_ALWAYS,
    RESOLVE_DIALOG_NEVER,
} ResolveDialog;

typedef enum {
    SEARCH_FULL,
    SEARCH_DEFINITIONS,
    SEARCH_FULL_SHORT,
    SEARCH_DEFINITIONS_SHORT
} SearchKind;

typedef enum {
    RC_NONE,     // no response yet
    RC_CONTINUE, // user confirmed, continue
    RC_CANCEL,   // user declined, cancel
} ConfirmationAnswer;


#define NO_CURSOR_OFFSET -1


/* protected data type */
typedef struct pointerLocationList LocationList;

extern void *pointerLocationOf(LocationList *list);
extern LocationList *nextPointerLocationList(LocationList *list);
extern bool containsPointerLocation(LocationList *list, void *location);


/*
 * Option source categories:
 *
 * SESSION     - Command line only, fixed for the server's lifetime.
 * PROJECT     - From .c-xrefrc config file. Cached across requests via
 *               checkpoint. Re-read when config file mtime changes.
 * REQUEST     - Piped from editor client, per-request. Never persisted
 *               across requests.
 * REFACTORING - Set internally by refactoring engine. Only meaningful
 *               during a refactoring operation.
 * INTERNAL    - Bookkeeping, not a user-facing option.
 */
typedef struct options {
    /* --- SESSION: Command line only, fixed for the server's lifetime --- */
    Mode mode;                                  /* SESSION */
    bool exit;                                  /* SESSION */
    bool cxrefProtocol;                         /* SESSION */
    char *commandlog;                           /* SESSION */
    char *outputFileName;                       /* SESSION */
    bool errors;                                /* SESSION */
    bool lexemTrace;                            /* SESSION */
    bool fileTrace;                             /* SESSION */
    bool statistics;                            /* SESSION */
    bool progressUnthrottled;                   /* SESSION, so a test sees every progress record */

    /* --- PROJECT: From .c-xrefrc config file, cached via checkpoint --- */
    char *compiler;                             /* PROJECT */
    char *definitionStrings;                    /* PROJECT */
    StringList *pruneNames;                     /* PROJECT */
    StringList *includeDirs;                    /* PROJECT */
    char *cxFileLocation;                       /* PROJECT */
    char *cFilesSuffixes;                       /* PROJECT */
    bool fileNamesCaseSensitive;                /* PROJECT */

    /* --- REQUEST: Piped from editor client, per-request --- */
    ServerOperation serverOperation;            /* REQUEST */
    char *project;                              /* REQUEST */
    char *pushName;                             /* REQUEST */
    char *browsedName;                          /* REQUEST */
    char *variableToGet;                        /* REQUEST */
    char *membershipFile;                       /* REQUEST, the file -get-membership asks about */
    char *projectToOpen;                        /* REQUEST, the directory -openproject opens */
    char *dumpSelection;                        /* REQUEST, e.g. "knowledge" for -dump=knowledge */
    char *searchString;                         /* REQUEST */
    SearchKind searchKind;                      /* REQUEST */
    bool completionCaseSensitive;               /* REQUEST */
    bool exactPositionResolve;                  /* REQUEST */
    char *cursorLineColumn;                     /* REQUEST */
    int cursorOffset;                           /* REQUEST */
    int markOffset;                             /* REQUEST */
    int filterValue;                            /* REQUEST */
    ResolveDialog manualResolve;                /* REQUEST */
    int lineNumberOfMenuSelection;              /* REQUEST */
    int lineLength;                             /* REQUEST */
    int maxCompletions;                         /* REQUEST */
    int index;                                  /* REQUEST */
    ConfirmationAnswer presetAnswer;            /* REQUEST */

    /* --- REFACTORING: Set internally by refactoring engine --- */
    Refactoring theRefactoring;                 /* REFACTORING */
    ConfirmationAnswer continueRefactoring;     /* REFACTORING */
    char *renameTo;                             /* REFACTORING */
    char *moveTargetFile;                       /* REFACTORING */
    char *refactorParameterName;                /* REFACTORING */
    char *refactorParameterValue;               /* REFACTORING */
    char *refactorTargetLine;                   /* REFACTORING */
    int parameterNumber;                        /* REFACTORING */
    int toParameterNumber;                      /* REFACTORING */

    /* --- INTERNAL: Bookkeeping, not user-facing --- */
    char *detectedProjectRoot;                  /* INTERNAL */
    int variablesCount;                         /* INTERNAL */
    Variable variables[MAX_SET_GET_OPTIONS];    /* INTERNAL */
    LocationList *allUsedStringOptions;         /* INTERNAL */
    LocationList *allUsedStringListOptions;     /* INTERNAL */
    Memory memory;                              /* INTERNAL */
} Options;


/* PUBLIC DATA: */
extern Options options;            // current options
extern Options savedOptions;
extern Options presetOptions;


/* FUNCTIONS */

extern void aboutMessage(void);
extern void usage(void);

extern void setOptionVariable(char *name, char *val);
extern char *getOptionVariable(char *name);

extern StringList *resolvePrunePaths(void);
extern void recoverMemoryFromIncludeList(void);

extern int addRequestFileToFileTable(StringList *operands);
extern void processOptions(ArgumentsVector args, StringList **operands);

/* Handling of allocated string and string list options that need to be "shifted" on deep copy */
extern char *allocateStringForOption(char **pointerToOption, char *string);
extern void addToStringListOption(StringList **pointerToOption, char *string);
extern void deepCopyOptionsFromTo(Options *src, Options *dest);

extern char *expandPredefinedSpecialVariables_static(char *output, char *inputFilename);

extern bool readOptionsIntoArgs(FILE *file, Position *position, ArgumentsVector *outArgs, Memory *memory);
extern int getOptionFromFile(FILE *file, Position *position, char *foundText, int *chars_read);
extern ArgumentsVector readOptionsFromFile(char *fileName);
extern ArgumentsVector readOptionsFromPipe(void);

extern void searchForProjectConfigFileAndProjectForFile(char *filename, char *optionsFilename);
extern void applyConventionBasedDatabasePath(void);
extern void reportUnsupportedOptions(void);

extern void printOptionsMemoryStatistics(void);

#endif
