#ifndef GLOBALS_H_INCLUDED
#define GLOBALS_H_INCLUDED

#include <stdio.h>

#include "completion.h"
#include "constants.h"
#include "id.h"
#include "proto.h"
#include "usage.h"


typedef enum {
    IPP_FUNCTION_BEGIN,
    IPP_FUNCTION_END,
    IPP_VARIABLE_BEGIN,
    IPP_VARIABLE_END,
    IPP_DECLARATION_BEGIN,
    IPP_DECLARATION_END,      /* the ';' */
    IPP_INITIALIZER_BEGIN,    /* the '=' */
    IPP_MAX
} ImportantParsedPositionKind;

extern Position parsedPositions[IPP_MAX];


extern char cwd[MAX_FILE_NAME_SIZE]; /* current working directory */
extern char ppcTmpBuff[MAX_PPC_RECORD_SIZE];


extern bool cxResizingBlocked;
extern unsigned memberFindCount;

extern FILE *errOut;


/* Variables for capturing parameter positions */
extern bool parameterListIsVoid; /* Is what looks like a parameter declaration actually "void" */
extern int parameterCount;
extern Position parameterPosition;
extern Position parameterBeginPosition;
extern Position parameterEndPosition;

extern Id yyIdBuffer[YYIDBUFFER_SIZE];
extern int yyIdBufferIndex;

extern char *cppVarArgsName;

extern FILE *outputFile;

extern ParsedInfo parsedInfo;

extern TypeModifier defaultIntModifier;
extern Symbol defaultIntDefinition;
extern TypeModifier defaultPackedTypeModifier;
extern TypeModifier defaultVoidModifier;
extern Symbol defaultVoidDefinition;
extern TypeModifier errorModifier;
extern Symbol errorSymbol;

extern TypeModifier *structMemberCompletionType;
extern TypeModifier *upLevelFunctionCompletionType;
extern char *tokenNamesTable[];
extern int tokenNameLengthsTable[];

extern int requestFileNumber;


extern int currentPass;

extern Completions collectedCompletions;


/* ********* vars for on-line additions after EOF ****** */

extern bool completionPositionFound;
extern bool completionStringServed;
extern Usage olstringUsage;
extern char *completionStringInMacroBody;

/* Server session project lock - see definitions in globals.c. */
extern char *lockedProject;

#endif
