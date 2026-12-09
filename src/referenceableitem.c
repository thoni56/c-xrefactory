#include "referenceableitem.h"

#include <stdio.h>
#include <stdlib.h>

#include "commons.h"
#include "filetable.h"


Usage usageOfReferenceAt(ReferenceableItem *item, Position position) {
    for (Reference *r = item->references; r != NULL; r = r->next)
        if (positionsAreEqual(r->position, position))
            return r->usage;
    return UsageNone;
}

ReferenceableItem makeReferenceableItem(char *name, Type type, Storage storage,
                                        Visibility visibility, int includeFile) {
    ReferenceableItem item;

    item.linkName = name;
    item.type = type;
    item.storage = storage;
    item.visibility = visibility;
    if (includeFile != NO_FILE_NUMBER) /* Only '#include' can have a file number */
        assert(type == TypeCppInclude);
    item.includeFileNumber = includeFile;

    item.references = NULL;
    item.placeOfLastAdd = NULL;
    item.next = NULL;

    return item;
}
