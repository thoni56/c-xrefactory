#include <string.h>

#include "constants.h"
#include "head.h"
#include "referenceableitem.h"

#define IN_REFTAB_C
#include "referenceableitemtable.h"

#include "memory.h"               /* For XX_ALLOCC */
#include "position.h"
#include "reference.h"
#include "usage.h"
#include "log.h"


static ReferenceableItemTable referenceableItemTable;

/* A file may have references only once one was added to it. The removal walks the
 * whole table, so it skips a file that has none, e.g. a CU in its first parse. */
static bool fileMayHaveReferences[MAX_FILES];

static bool equalReferenceableItems(ReferenceableItem *e1, ReferenceableItem *e2) {
    return e1->type==e2->type
        && e1->storage==e2->storage
        && e1->visibility==e2->visibility
        && e1->includeFileNumber==e2->includeFileNumber
        && strcmp(e1->linkName, e2->linkName)==0;
}


#define HASH_FUN(element) (hashFun(element->linkName) + (unsigned)element->includeFileNumber)
#define HASH_ELEM_EQUAL(e1,e2) equalReferenceableItems(e1, e2)

#include "hashlist.tc"


void initReferenceableItemTable(int size) {
    // We want this in cx_memory, so can't use refTabInit() b.c it allocates in StackMemory
    referenceableItemTable.tab = cxAlloc(size*sizeof(ReferenceableItem *));
    referenceableItemTableNoAllocInit(&referenceableItemTable, size);
    memset(fileMayHaveReferences, 0, sizeof(fileMayHaveReferences));
}

ReferenceableItem *getReferenceableItem(int index) {
    assert(index < referenceableItemTable.size);
    assert(referenceableItemTable.tab[index]);
    return referenceableItemTable.tab[index];
}

int getNextExistingReferenceableItem(int index) {
    for (int i=index; i < referenceableItemTable.size; i++)
        if (referenceableItemTable.tab[i] != NULL)
            return i;
    return -1;
}

int addToReferenceableItemTable(ReferenceableItem *referenceableItem) {
    return referenceableItemTableAdd(&referenceableItemTable, referenceableItem);
}

void pushReferenceableItem(ReferenceableItem *element, int offset) {
    referenceableItemTablePush(&referenceableItemTable, element, offset);
}

bool isMemberInReferenceableItemTable(ReferenceableItem *element, int *offsetP,
                                      ReferenceableItem **foundMemberPointer) {
    return referenceableItemTableIsMember(&referenceableItemTable, element, offsetP,
                                          foundMemberPointer);
}

void mapOverReferenceableItemTable(void (*fun)(ReferenceableItem *)) {
    ENTER();
    referenceableItemTableMap(&referenceableItemTable, fun);
    LEAVE();
}

void mapOverReferenceableItemTableWithPointer(void (*fun)(ReferenceableItem *, void *),
                                              void *pointer) {
    referenceableItemTableMapWithPointer(&referenceableItemTable, fun, pointer);
}

/* Every reference before the place of the last add is before its position, so an add at
 * or after that position can start there */
static Reference **startOfAdd(ReferenceableItem *item, Position position) {
    Reference **place = item->placeOfLastAdd;
    if (place != NULL && *place != NULL && !positionIsLessThan(position, (*place)->position))
        return place;
    return &item->references;
}

Reference **addReferenceToItem(ReferenceableItem *item, Position position, Usage usage) {
    fileMayHaveReferences[position.file] = true;
    item->placeOfLastAdd = addToReferenceList(startOfAdd(item, position), position, usage);
    return item->placeOfLastAdd;
}

static bool isVisibleAt(Reference *r, Position position) {
    return positionsAreEqual(r->position, position) && isVisibleUsage(r->usage);
}

int referenceableItemsAt(Position position, ReferenceableItem *items[], int max) {
    int count = 0;
    for (int i = 0; i < referenceableItemTable.size; i++)
        for (ReferenceableItem *item = referenceableItemTable.tab[i]; item != NULL; item = item->next) {
            if (item->type == TypeCppCollate)
                continue;
            for (Reference *r = item->references; r != NULL; r = r->next) {
                if (isVisibleAt(r, position) && count < max)
                    items[count++] = item;
            }
        }
    return count;
}

static void removeReferencesInFile(ReferenceableItem *item, int fileNumber) {
    item->placeOfLastAdd = NULL;
    Reference **refP = &(item->references);
    while (*refP != NULL) {
        if ((*refP)->position.file == fileNumber) {
            log_trace("removing reference to %s at %d:%d", item->linkName,
                     (*refP)->position.line, (*refP)->position.col);
            *refP = (*refP)->next;  /* Unlink this reference */
        } else {
            refP = &((*refP)->next);  /* Move to next */
        }
    }
}

void removeReferencesForFile(int fileNumber) {
    if (!fileMayHaveReferences[fileNumber])
        return;
    log_trace("removing all references for file number %d", fileNumber);

    for (int i = 0; i < referenceableItemTable.size; i++)
        for (ReferenceableItem *item = referenceableItemTable.tab[i]; item != NULL; item = item->next)
            removeReferencesInFile(item, fileNumber);
}

void removeReferencesForFileExceptIncludes(int fileNumber) {
    log_trace("removing all references except includes for file number %d", fileNumber);

    for (int i = 0; i < referenceableItemTable.size; i++)
        for (ReferenceableItem *item = referenceableItemTable.tab[i]; item != NULL; item = item->next)
            if (item->type != TypeCppInclude)
                removeReferencesInFile(item, fileNumber);
}

void removeAllReferencesExceptIncludes(void) {
    log_trace("removing all references except includes");

    for (int i = 0; i < referenceableItemTable.size; i++)
        for (ReferenceableItem *item = referenceableItemTable.tab[i]; item != NULL; item = item->next)
            if (item->type != TypeCppInclude) {
                item->references = NULL;
                item->placeOfLastAdd = NULL;
            }
}
