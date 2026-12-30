#include "id.h"

#include <ctype.h>
#include <stdio.h>


Id makeId(char *name, Symbol *symbol, Position position) {
    Id id;
    id.name     = name;
    id.symbol   = symbol;
    id.position = position;
    id.next     = NULL;
    return id;
}

IdList makeIdList(Id id, IdList *next) {
    IdList l;
    l.id = id;
    l.next = next;
    return l;
}

bool isIdentifierCharacter(int ch, Language language) {
    /* GCC and Clang allow '$' in C identifiers too */
    return isalnum(ch) || ch == '_' || ch == '$';
}
