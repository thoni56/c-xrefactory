#ifndef REFTAB_H_INCLUDED
#define REFTAB_H_INCLUDED

#include "referenceableitem.h"

#define HASH_TAB_NAME referenceableItemTable
#define HASH_TAB_TYPE ReferenceableItemTable
#define HASH_ELEM_TYPE ReferenceableItem

#include "hashlist.th"


#ifndef IN_REFTAB_C
#undef HASH_TAB_NAME
#undef HASH_TAB_TYPE
#undef HASH_ELEM_TYPE
#endif

extern void initReferenceableItemTable(int size);
extern int  addToReferenceableItemTable(ReferenceableItem *referencesItem);
extern void pushReferenceableItem(ReferenceableItem *element, int position);
extern ReferenceableItem *getReferenceableItem(int index);
extern int getNextExistingReferenceableItem(int index);

extern bool isMemberInReferenceableItemTable(ReferenceableItem *item, int *indexP, ReferenceableItem **originP);
extern void mapOverReferenceableItemTable(void (*fun)(ReferenceableItem *));
extern void mapOverReferenceableItemTableWithPointer(void (*fun)(ReferenceableItem *, void *), void *pointer);
extern Reference **addReferenceToItem(ReferenceableItem *item, Position position, Usage usage);

#define MAX_ITEMS_AT_A_POSITION 100
extern int referenceableItemsAt(Position position, ReferenceableItem *items[], int max);

extern void removeReferencesForFile(int fileNumber);
extern void removeReferencesForFileExceptIncludes(int fileNumber);
extern void removeAllReferencesExceptIncludes(void);

#endif
