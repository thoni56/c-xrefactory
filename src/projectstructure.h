#ifndef PROJECTSTRUCTURE_H_INCLUDED
#define PROJECTSTRUCTURE_H_INCLUDED

#include <stdbool.h>

#include "stringlist.h"

extern StringList *scanProjectForFilesAndIncludes(const char *root, StringList *listedDirs, StringList *prunePaths, StringList *includeDirs);
extern void markMissingFilesAsDeleted(StringList *discoveredFiles);
extern void rescanChangedFiles(StringList *includeDirs);
extern bool isUnderDirectory(const char *path, const char *dir);
extern bool isAnOwnFile(const char *path, const char *root, StringList *listedDirs, StringList *prunePaths);

#endif
