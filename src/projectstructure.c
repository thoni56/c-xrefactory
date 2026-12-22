#include "projectstructure.h"

#include <string.h>

#include "commons.h"
#include "contenttoken.h"
#include "editor.h"
#include "editorbuffer.h"
#include "fileio.h"
#include "filetable.h"
#include "globals.h"
#include "log.h"
#include "misc.h"
#include "stringlist.h"

#define SCAN_BUFFER_SIZE 4096
#define SCAN_LINE_LENGTH_MAX 4096


/* Resolve an include path: try includer's directory first, then walk
   includeDirs. Returns the resolved path (pointer to static buffer). */
static char *resolveIncludePath(const char *includedFile, const char *includerPath,
                                StringList *includeDirs) {
    char *dir = directoryName_static((char *)includerPath);
    char *resolved = normalizeFileName_static((char *)includedFile, dir);
    if (fileExists(resolved))
        return resolved;

    for (StringList *d = includeDirs; d != NULL; d = d->next) {
        /* A relative include dir resolves against cwd, as the parser does */
        char includeDir[MAX_FILE_NAME_SIZE];
        strcpy(includeDir, normalizeFileName_static(d->string, cwd));
        resolved = normalizeFileName_static((char *)includedFile, includeDir);
        if (fileExists(resolved))
            return resolved;
    }

    /* Not found anywhere - let the caller decide. Returning a phantom
     * includer-relative path here would add a non-existent file to the
     * file table and pollute the include graph. */
    return NULL;
}

static StringList *addIncludeOnLine(char *line, const char *filePath, int includerFileNumber,
                                    StringList *includeDirs, StringList *discovered) {
    char includedFile[256];
    if (sscanf(line, " # include \"%255[^\"]\"", includedFile) == 1) {
        char *resolved = resolveIncludePath(includedFile, filePath, includeDirs);
        if (resolved != NULL) {
            /* Copy the static buffer before any other call that uses
             * normalizeFileName_static can clobber it. */
            char resolvedPath[MAX_FILE_NAME_SIZE];
            strcpy(resolvedPath, resolved);
            int includedFileNumber = addFileNameToFileTable(resolvedPath);
            addScannedInclude(includerFileNumber, includedFileNumber);
            if (!hasBeenScanned(includedFileNumber))
                discovered = newStringList(strdup(resolvedPath), discovered);
        }
    }

    return discovered;
}

/* A buffer's text is not terminated, and need not end in a newline */
static StringList *scanTextForIncludes(char *text, size_t length, const char *filePath,
                                       int includerFileNumber, StringList *includeDirs) {
    StringList *discovered = NULL;
    char line[SCAN_LINE_LENGTH_MAX+1];
    size_t start = 0;
    while (start < length) {
        char *eol = memchr(text + start, '\n', length - start);
        size_t end = eol != NULL ? (size_t)(eol - text) : length;
        size_t lineLength = end - start < sizeof(line) ? end - start : sizeof(line) - 1;
        memcpy(line, text + start, lineLength);
        line[lineLength] = '\0';
        discovered = addIncludeOnLine(line, filePath, includerFileNumber, includeDirs, discovered);
        start = end + 1;
    }
    return discovered;
}

static char *readFileContent(FILE *file, size_t *length) {
    size_t capacity = SCAN_BUFFER_SIZE;
    char *text = malloc(capacity);
    if (text == NULL)
        FATAL_ERROR(ERR_NO_MEMORY, "scan of a file", EXIT_FAILURE);
    size_t bytesRead;
    *length = 0;
    while ((bytesRead = readFile(file, text + *length, 1, capacity - *length)) > 0) {
        *length += bytesRead;
        if (*length == capacity) {
            capacity *= 2;
            text = realloc(text, capacity);
            if (text == NULL)
                FATAL_ERROR(ERR_NO_MEMORY, "scan of a file", EXIT_FAILURE);
        }
    }
    return text;
}

/* Scan a single file for #include "..." lines, from its buffer when there is
   one, as the parse reads it. Returns a list of newly discovered resolved
   paths (caller must free). */
static StringList *scanFileForIncludes(const char *filePath, int includerFileNumber,
                                       StringList *includeDirs) {
    EditorBuffer *buffer = getOpenedAndLoadedEditorBuffer((char *)filePath);
    if (buffer != NULL) {
        startScanOf(includerFileNumber, editorContentTokenOf((char *)filePath));
        return scanTextForIncludes(getTextInEditorBuffer(buffer), getSizeOfEditorBuffer(buffer),
                                   filePath, includerFileNumber, includeDirs);
    }

    FILE *file = openFile((char *)filePath, "r");
    if (file == NULL)
        return NULL;

    /* Taken before the content is read, so a change while reading is seen later */
    startScanOf(includerFileNumber, contentTokenOf((char *)filePath));

    size_t length;
    char *text = readFileContent(file, &length);
    closeFile(file);

    StringList *discovered = scanTextForIncludes(text, length, filePath, includerFileNumber, includeDirs);
    free(text);
    return discovered;
}

static void prependAllHeadersToWorklist(StringList **worklist, StringList *newHeaders) {
    if (newHeaders != NULL) {
        StringList *tail = newHeaders;
        while (tail->next != NULL)
            tail = tail->next;
        tail->next = *worklist;
        *worklist = newHeaders;
    }
}

static bool isInList(const char *name, StringList *list) {
    for (StringList *s = list; s != NULL; s = s->next) {
        if (strcmp(s->string, name) == 0)
            return true;
    }
    return false;
}

bool isUnderDirectory(const char *path, const char *dir) {
    size_t length = strlen(dir);
    return strncmp(path, dir, length) == 0
        && (path[length] == '\0' || path[length] == FILE_PATH_SEPARATOR);
}

/* A directory with a config of its own is another project's root */
static bool hasConfigFile(const char *dir) {
    char config[MAX_FILE_NAME_SIZE + 16];
    snprintf(config, sizeof(config), "%s%c.c-xrefrc", dir, FILE_PATH_SEPARATOR);
    return fileExists(config);
}

/* A pruned path, or anything under it */
static bool isPruned(const char *path, StringList *prunePaths) {
    for (StringList *p = prunePaths; p != NULL; p = p->next)
        if (isUnderDirectory(path, p->string))
            return true;
    return false;
}

/* A directory between the top and the path has a config of its own, i.e. another project */
static bool isUnderNestedConfig(const char *path, const char *top) {
    char dir[MAX_FILE_NAME_SIZE];
    snprintf(dir, sizeof(dir), "%s", path);
    for (char *separator = strrchr(dir, FILE_PATH_SEPARATOR); separator != NULL;
         separator = strrchr(dir, FILE_PATH_SEPARATOR)) {
        *separator = '\0';
        if (strcmp(dir, top) == 0 || !isUnderDirectory(dir, top))
            return false;
        if (hasConfigFile(dir))
            return true;
    }
    return false;
}

/* The project's own files are those under its root, or under a directory its config
 * lists, and not pruned (ADR-0031) */
bool isAnOwnFile(const char *path, const char *root, StringList *listedDirs, StringList *prunePaths) {
    bool own = isUnderDirectory(path, root) && !isUnderNestedConfig(path, root);
    for (StringList *dir = listedDirs; dir != NULL && !own; dir = dir->next)
        own = strcmp(dir->string, root) != 0 && isUnderDirectory(path, dir->string)
              && !isUnderNestedConfig(path, dir->string);
    return own && !isPruned(path, prunePaths);
}

/* Recursively walk a directory tree, one level at a time via the fileio
 * primitive listFilesInDirectory(). Each compilation unit that is an own file
 * is added to *discoveredCUs and the headers it includes to *worklist. The walk
 * does not descend into a pruned directory, a directory with a config of its
 * own, which has no own files outside a listed directory, or a listed
 * directory, which gets a walk of its own. Depth-first, in listing order. */
static void walkForCompilationUnits(const char *dir, const char *root, StringList *listedDirs,
                                    StringList *prunePaths, StringList *includeDirs,
                                    StringList **discoveredCUs, StringList **worklist) {
    StringList *entries = listFilesInDirectory(dir);
    for (StringList *e = entries; e != NULL; e = e->next) {
        if (isPruned(e->string, prunePaths))
            continue;                       /* pruned: don't descend, don't consider */
        if (isDirectory(e->string)) {
            if (!isInList(e->string, listedDirs) && !hasConfigFile(e->string))
                walkForCompilationUnits(e->string, root, listedDirs, prunePaths, includeDirs,
                                        discoveredCUs, worklist);
        } else if (isCompilationUnit(e->string) && isAnOwnFile(e->string, root, listedDirs, prunePaths)) {
            int cuFileNumber = addFileNameToFileTable(e->string);
            *discoveredCUs = newStringList(e->string, *discoveredCUs);
            StringList *newHeaders = scanFileForIncludes(e->string, cuFileNumber, includeDirs);
            prependAllHeadersToWorklist(worklist, newHeaders);
        }
    }
    freeStringList(entries);
}

/* A listed directory other than the root, and listed for the first time */
static bool isAListedDirToWalk(StringList *dir, const char *root, StringList *listedDirs) {
    if (strcmp(dir->string, root) == 0 || !isDirectory(dir->string))
        return false;
    for (StringList *earlier = listedDirs; earlier != dir; earlier = earlier->next)
        if (strcmp(earlier->string, dir->string) == 0)
            return false;
    return true;
}

static void scanDiscoveredHeaders(StringList *worklist, StringList *includeDirs) {
    while (worklist != NULL) {
        StringList *current = worklist;
        worklist = worklist->next;
        current->next = NULL;

        int headerFileNumber = addFileNameToFileTable(current->string);
        if (!hasBeenScanned(headerFileNumber)) {
            StringList *newHeaders = scanFileForIncludes(current->string, headerFileNumber, includeDirs);
            prependAllHeadersToWorklist(&worklist, newHeaders);
        }
        freeStringList(current);
    }
}

/* The own compilation units of the project, from a walk of the root and one of
 * each listed directory */
StringList *scanProjectForFilesAndIncludes(const char *root, StringList *listedDirs, StringList *prunePaths,
                                           StringList *includeDirs) {
    StringList *worklist = NULL;
    StringList *discoveredCUs = NULL;

    /* Phase 1: recursively discover CUs and scan them for includes */
    walkForCompilationUnits(root, root, listedDirs, prunePaths, includeDirs, &discoveredCUs, &worklist);
    for (StringList *dir = listedDirs; dir != NULL; dir = dir->next)
        if (isAListedDirToWalk(dir, root, listedDirs))
            walkForCompilationUnits(dir->string, root, listedDirs, prunePaths, includeDirs,
                                    &discoveredCUs, &worklist);

    /* Phase 2: transitively scan discovered headers */
    scanDiscoveredHeaders(worklist, includeDirs);
    return discoveredCUs;
}

void markMissingFilesAsDeleted(StringList *discoveredFiles) {
    int fileNumber = getNextExistingFileNumber(0);
    while (fileNumber != -1) {
        FileItem *item = getFileItemWithFileNumber(fileNumber);
        if (isCompilationUnit(item->name) && !isInList(item->name, discoveredFiles)) {
            markFileAsDeleted(fileNumber);
        }
        fileNumber = getNextExistingFileNumber(fileNumber + 1);
    }
}

/* A file the scan has read is read again when its content on disk is not the
 * content it read (ADR-0036), with the headers it now includes for the first
 * time. Before the include graph is collected, since the goal is found from it. */
void rescanChangedFiles(StringList *includeDirs) {
    StringList *worklist = NULL;
    for (int i = getNextExistingFileNumber(0); i != -1; i = getNextExistingFileNumber(i + 1)) {
        FileItem *fileItem = getFileItemWithFileNumber(i);
        if (!hasBeenScanned(i))
            continue;
        if (contentTokensAreSame(editorContentTokenOf(fileItem->name), fileItem->scanToken))
            continue;
        log_debug("'%s' changed since it was scanned, scanning it again", fileItem->name);
        prependAllHeadersToWorklist(&worklist, scanFileForIncludes(fileItem->name, i, includeDirs));
    }
    scanDiscoveredHeaders(worklist, includeDirs);
}
