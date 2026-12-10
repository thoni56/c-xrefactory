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

static bool isAlreadyIn(int fileNumbers[], int fileCount, int fileNumber) {
    for (int i = 0; i < fileCount; i++)
        if (fileNumbers[i] == fileNumber)
            return true;
    return false;
}

/* Adds the files where the item is defined or declared, if not there already */
int addDeclaringFilesOf(ReferenceableItem *item, int fileNumbers[], int fileCount, int maxFiles) {
    for (Reference *r = item->references; r != NULL; r = r->next)
        if (isDefinitionOrDeclarationUsage(r->usage) && fileCount < maxFiles
            && !isAlreadyIn(fileNumbers, fileCount, r->position.file))
            fileNumbers[fileCount++] = r->position.file;
    return fileCount;
}

/* The files where the items are defined or declared, each once */
int collectDeclaringFilesOf(ReferenceableItem *items[], int count, int fileNumbers[], int maxFiles) {
    int fileCount = 0;
    for (int i = 0; i < count; i++)
        fileCount = addDeclaringFilesOf(items[i], fileNumbers, fileCount, maxFiles);
    return fileCount;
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
