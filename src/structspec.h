#ifndef STRUCTSPEC_H_INCLUDED
#define STRUCTSPEC_H_INCLUDED

#include "constants.h"
#include "typemodifier.h"


typedef struct {
    struct symbol     *currentStructure; /* current class, NULL for loc vars. */
    struct symbol     *nextMember;
    unsigned           memberFindCount;
    int                anonymousUnionsCount;
    struct symbol     *anonymousUnions[MAX_ANONYMOUS_FIELDS]; /* anonymous unions */
} StructMemberFindInfo;

typedef struct structSpec {
    struct symbol      *members;        /* str. records, should be a table of   */
    struct typeModifier type;           /* this structure type */
    struct typeModifier ptrtype;        /* this structure pointer type */
    unsigned memberSearchCounter;       /* tmp counter when looking for a record it
                                           flags searched classes */
} StructSpec;

#endif
