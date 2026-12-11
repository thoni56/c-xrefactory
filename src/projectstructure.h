#ifndef PROJECTSTRUCTURE_H_INCLUDED
#define PROJECTSTRUCTURE_H_INCLUDED

#include "stringlist.h"

extern StringList *scanProjectForFilesAndIncludes(const char *projectDir, StringList *includeDirs, StringList *prunePaths);
extern void markMissingFilesAsDeleted(StringList *discoveredFiles);
extern void rescanChangedFiles(StringList *includeDirs);
extern bool isUnderDirectory(const char *path, const char *dir);
extern bool isAnOwnListedDirectory(char *dir, char *root);
extern bool isPruned(const char *path, StringList *prunePaths);

#endif
