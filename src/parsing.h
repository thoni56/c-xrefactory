#ifndef PARSING_H_INCLUDED
#define PARSING_H_INCLUDED

/**
 * @file parsing.h
 * @brief Parsing Subsystem Interface
 *
 * Parsing Subsystem Architecture
 * ==============================
 *
 * This module provides the public interface to the parsing subsystem,
 * decoupling parsing behavior from server operations.
 *
 * Flow during parsing:
 *
 *   server.c, refactory.c, move_function.c (orchestration)
 *     │ sets parsingConfig.purpose, or calls a query, e.g. parseForDeclaration()
 *     ↓
 *   c_parser.y / yacc_parser.y (parsing infrastructure)
 *     │
 *     ├─→ yylex.c / lexer.c (tokenization)
 *     │   └─→ needsReferenceAtCursor() → collects the position of the reference the cursor is inside
 *     │
 *     ├─→ semact.c (core semantic actions - called from grammar rules)
 *     │   ├─→ symbol tables, type checking
 *     │   └─→ reference.c (manages reference lists)
 *     │       └─→ allowsDuplicateReferences()
 *     │
 *     ├─→ extract.c (feature semantic actions - if PARSE_TO_EXTRACT)
 *     │   └─→ track blocks, variables, control flow
 *     │
 *     └─→ complete.c (feature semantic actions - if PARSE_TO_COMPLETE)
 *         └─→ build completion candidates
 *
 * Results flow back through parsingResult:
 *
 *   c_parser.y / yylex.c write parsingResult, e.g. the declaration at the cursor
 *     ↓
 *   parsing.c: a query calls parseFor(), which clears it and parses, then returns its part
 *     ↓
 *   the caller gets a value, e.g. a DeclarationResult, and never reads parsingResult
 *
 * Module Categories:
 * - Parsing Infrastructure: Core parsing and lexical analysis
 * - Core Semantic Actions: General-purpose symbol/type handling (semact.c)
 * - Feature Semantic Actions: Operation-specific analysis (extract.c, complete.c)
 * - Parsing Support Libraries: Data structures and utilities (reference.c)
 * - Orchestration: High-level coordination (server.c, refactory.c, cxref.c)
 */

#include <stdbool.h>

#include "editorbuffer.h"
#include "extract.h"
#include "head.h"
#include "options.h"
#include "precedence.h"
#include "position.h"
#include "server.h"
#include "stringlist.h"

typedef struct editorMarker EditorMarker;

/**
 * The parser's working state during one parse.
 */
typedef struct parsedInfo {
    bool              regionMarkerAtCursorInserted;
    bool              regionMarkerAtMarkInserted;
    struct symbol    *function;
    int               declaratorCount;  /* In the declaration being parsed */
    Position          initializerBegin; /* The '=' of its first declarator */
    Precedence        initializerPrecedence; /* Of the last initializer parsed */
    bool              initializerIsBraces;  /* For the last initializer parsed */
    Position          lastCallPosition; /* The '(' of the last call parsed */
    int               functionNameLine; /* Where the name of the function begins */
} ParsedInfo;

extern ParsedInfo parsedInfo;

/**
 * What a parse is for: it decides the parser's behaviour.
 * Decouples parsing from server operation types.
 */
typedef enum {
    PARSE_TO_CREATE_REFERENCES,    /* Just parse, create references */
    PARSE_TO_GET_FUNCTION_BOUNDS,  /* Record function boundaries */
    PARSE_TO_GET_DECLARATION,      /* Record the declaration around the cursor */
    PARSE_TO_VALIDATE_MOVE_TARGET, /* Check if position is valid move target */
    PARSE_TO_EXTRACT,              /* Extract refactoring - track blocks/vars */
    PARSE_TO_TRACK_PARAMETERS,     /* Track parameter positions for navigation */
    PARSE_TO_COMPLETE              /* Complete code at cursor */
} ParsePurpose;

/**
 * Parsing configuration including purpose and context.
 * This is the input to the parsing subsystem - set before parsing starts.
 */
typedef struct {
    ParsePurpose     purpose;                     /* Why are we parsing? */
    int              fileNumber;                  /* The fileNumber for the "main" file
                                                   * that the parse started from. */
    char            *fileName;
    Language         language;
    StringList      *includeDirs;                 /* -I include directories */
    char            *defines;                     /* -D preprocessor definitions */
    int              markOffset;                  /* Byte offset of the mark (one end of
                                                   * the selection), -1 if no
                                                   * selection */
    int              cursorOffset;                /* Byte offset of cursor (other end)
                                                   * in the file sent by the legacy
                                                   * client... */
    Position         positionOfSelectedReference; /* ... which the lexer turns into a
                                                   * position by inspecting the lexems
                                                   * to find the one the cursorOffset is
                                                   * inside. The _beginning_ of that
                                                   * lexem becomes the position. */
    ExtractMode      extractMode;   /* Which extraction type (function/macro/variable) */
    int              targetParameterIndex; /* Which parameter to track (for PARSE_TO_TRACK_PARAMETERS) */
} ParsingConfig;

/**
 * Global parsing configuration.
 * Set this before calling parser to configure its behavior.
 */
extern ParsingConfig parsingConfig;

/**
 * Result of parsing to find definition boundaries.
 */
typedef struct {
    bool     found;            /* True if definition containing cursor was found */
    Position begin;            /* Start of definition (including comments/attributes) */
    Position end;              /* End of definition (past closing brace and newline) */
} DefinitionBoundariesResult;

/**
 * Result of parsing to find the declaration around the cursor.
 */
typedef struct {
    bool     found;            /* True if a declaration inside a block is around the cursor */
    Position begin;            /* Start of the declaration */
    Position end;              /* Its ';' */
    Position initializer;      /* The '=' of its first declarator, or NO_POSITION */
    int      declaratorCount;
    Precedence initializerPrecedence;
    bool     initializerIsBraces;
    bool     initializerHasCall;
} DeclarationResult;

/**
 * What a parse to track parameters found about the list at the selected reference.
 */
typedef struct {
    Position position;      /* The parameter's name */
    Position begin;
    Position end;
    int      count;
    bool     isVoid;        /* What looks like a parameter declaration is "void" */
    bool     hasEllipsis;   /* The list ends with "...", which a call never has */
} ParameterList;

/**
 * What a parse found, for the purpose in parsingConfig.
 * The parsers write it and only parsing.c reads it. It is cleared before each parse.
 */
typedef struct {
    DefinitionBoundariesResult function;
    DefinitionBoundariesResult variable;
    DeclarationResult          declaration;
    bool                       moveTargetAccepted;
    ParameterList              parameterList;
} ParsingResult;

extern ParsingResult parsingResult;

/**
 * The filenumber for the currently parsed file, might be an include file.
 * Parsing internal use only.
 */
extern int currentFileNumber;

/**
 * Convert server operation to parser purpose.
 * Maps a server operation to a parse purpose.
 *
 * @param serverOp      Server operation from request
 * @return              The parse purpose
 */
extern ParsePurpose getParserPurpose(ServerOperation serverOp);

extern void syncParsingConfigFromOptions(Options options);

/**
 * Check if a parse purpose needs to record the reference at the cursor position.
 *
 * @param purpose       Parser purpose to check
 * @return              True if the purpose needs to know what symbol/reference the cursor is on
 */
extern bool needsReferenceAtCursor(ParsePurpose purpose);

/**
 * Check if a parse purpose allows duplicate references at the same position.
 * A parse to extract needs all references, including duplicates, to analyse the data flow.
 *
 * @param purpose       Parser purpose to check
 * @return              True if the purpose allows duplicate references
 */
extern bool allowsDuplicateReferences(ParsePurpose purpose);

/**
 * Check if a marker position is valid for moving a function to.
 * Convenience function that uses current global options.
 *
 * @param target        Editor marker at target position
 * @return              True if position is valid for moving a function to
 */
extern bool isValidMoveTarget(EditorMarker *target);

/**
 * Get the boundaries of the function containing the marker position.
 * Convenience function that uses current global options.
 *
 * @param marker        Editor marker at cursor position
 * @return              Result with function boundaries, or found=false if no function at cursor
 */
extern DefinitionBoundariesResult parseForFunctionBoundaries(EditorMarker *marker);

/**
 * Get the boundaries of the function definition, or the top level declaration of a single
 * variable, containing the marker position.
 *
 * @param marker        Editor marker at cursor position
 * @return              Result with the boundaries, or found=false if there is no such definition
 */
extern DefinitionBoundariesResult parseForDefinitionBoundaries(EditorMarker *marker);

/**
 * Get the declaration inside a block that is around the marker position.
 *
 * @param marker        Editor marker at cursor position
 * @return              Result with the declaration, or found=false if there is none
 */
extern DeclarationResult parseForDeclaration(EditorMarker *marker);

/**
 * Initialize the parsing subsystem.
 * Must be called once before any parsing operations.
 * Sets up minimal state needed for parsing to work.
 */
extern void initializeParsingSubsystem(void);

/**
 * Parse a file to create references in the reference database.
 * Handles both editor buffers and disk files: tries editor buffer first,
 * falls back to loading from disk if not found.
 * Works for all modes: LSP, xref batch processing, and refactoring.
 * Language is automatically determined from the filename extension.
 *
 * @param fileName      Absolute path to the file to parse
 */
extern void parseToCreateReferences(const char *fileName);
extern void setupParsingConfig(int fileNumber);
extern void startParsingBuffer(EditorBuffer *buffer, ParsePurpose purpose);
extern ParameterList parseForParameterList(EditorMarker *marker, int argn);

#endif
