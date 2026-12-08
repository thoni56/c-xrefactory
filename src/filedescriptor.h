#ifndef FILEDESCRIPTOR_H_INCLUDED
#define FILEDESCRIPTOR_H_INCLUDED

#include "characterreader.h"
#include "lexembuffer.h"
#include "position.h"


/* Whether all of a file is inside one #ifndef MACRO ... #endif, an include guard */
typedef enum {
    GUARD_CANDIDATE,            /* nothing read yet */
    GUARD_OPEN,                 /* inside the #ifndef that came first */
    GUARD_CLOSED,               /* its #endif is read, and nothing since */
    GUARD_NONE                  /* something outside it, or an #else of it */
} IncludeGuardState;

typedef struct fileDescriptor {
    char *fileName ;
    int lineNumber ;
    struct cppIfStack *ifStack;   /* #if stack */
    LexemBuffer        lexemBuffer;
    CharacterBuffer    characterBuffer;
    IncludeGuardState  guardState;
    char              *guardMacro;    /* the macro of the #ifndef that came first */
    Position           guardPosition; /* where that #ifndef names it */
    struct cppIfStack *guardIf;       /* its entry on ifStack */
} FileDescriptor;

typedef struct {
    FileDescriptor stack[INCLUDE_STACK_SIZE];
    int pointer;
} IncludeStack;


extern FileDescriptor currentFile;

extern IncludeStack includeStack;


extern void fillFileDescriptor(FileDescriptor *fileDescriptor, char *name, char *bbase, int bsize,
                               FILE *file, unsigned filepos);

#endif
