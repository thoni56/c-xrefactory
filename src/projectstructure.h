#ifndef PROJECTSTRUCTURE_H_INCLUDED
#define PROJECTSTRUCTURE_H_INCLUDED

#include <stdbool.h>

#include "stringlist.h"

extern StringList *scanProjectForFilesAndIncludes(const char *projectDir, StringList *includeDirs, StringList *prunePaths);
extern void markMissingFilesAsDeleted(StringList *discoveredFiles);
extern void rescanChangedFiles(StringList *includeDirs);
extern bool isUnderDirectory(const char *path, const char *dir);
extern bool needsAWalkOfItsOwn(char *dir, char *root);
extern bool isAnOwnFile(char *path, char *root, StringList *listedDirs, StringList *prunePaths);

#endif
