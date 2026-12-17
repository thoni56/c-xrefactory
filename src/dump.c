#include "dump.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "commons.h"
#include "constants.h"
#include "filetable.h"
#include "misc.h"
#include "ppc.h"
#include "protocol.h"
#include "referenceableitemtable.h"
#include "timestamp.h"


static int compareFileNumbersByName(const void *a, const void *b) {
    return strcmp(getFileItemWithFileNumber(*(const int *)a)->name,
                  getFileItemWithFileNumber(*(const int *)b)->name);
}

typedef struct {
    int *numbers;
    int  count;
} FileNumbers;

/* Every file in the table, sorted by name, without the "no file" entry. The caller frees
 * the numbers. */
static FileNumbers collectFileNumbersByName(void) {
    FileNumbers files = {.numbers = NULL, .count = 0};
    for (int i = getNextExistingFileNumber(0); i != -1; i = getNextExistingFileNumber(i + 1)) {
        if (i == NO_FILE_NUMBER)
            continue;
        files.numbers = realloc(files.numbers, (files.count + 1) * sizeof(int));
        files.numbers[files.count++] = i;
    }
    qsort(files.numbers, files.count, sizeof(int), compareFileNumbersByName);
    return files;
}

static void dumpKnowledge(void) {
    FileNumbers files = collectFileNumbersByName();

    for (int i = 0; i < files.count; i++) {
        FileItem *fileItem = getFileItemWithFileNumber(files.numbers[i]);
        char      fact[MAX_PPC_RECORD_SIZE];
        snprintf(fact, sizeof(fact), "%s: %s", fileItem->name,
                 fileTimestampIsZero(fileItem->knowledgeTime) ? "no knowledge" : "knowledge");
        ppcGenRecord(PPC_INFORMATION, fact);
    }
    free(files.numbers);
}

typedef struct {
    char **facts;
    int    count;
} Facts;

static void collectSymbolFact(ReferenceableItem *item, void *pointer) {
    Facts *facts = pointer;
    char   name[MAX_CX_SYMBOL_SIZE];
    prettyPrintLinkName(name, item->linkName, sizeof(name) - 1);
    char fact[MAX_PPC_RECORD_SIZE];
    snprintf(fact, sizeof(fact), "%s: %s", name,
             item->visibility == VisibilityLocal ? "local" : "global");
    facts->facts = realloc(facts->facts, (facts->count + 1) * sizeof(char *));
    facts->facts[facts->count++] = strdup(fact);
}

static int compareFacts(const void *a, const void *b) {
    return strcmp(*(char *const *)a, *(char *const *)b);
}

/* Every symbol in the table, by its name without the file part of a link name, and its
 * visibility, sorted */
static void dumpSymbols(void) {
    Facts facts = {.facts = NULL, .count = 0};
    mapOverReferenceableItemTableWithPointer(collectSymbolFact, &facts);
    qsort(facts.facts, facts.count, sizeof(char *), compareFacts);

    for (int i = 0; i < facts.count; i++) {
        ppcGenRecord(PPC_INFORMATION, facts.facts[i]);
        free(facts.facts[i]);
    }
    free(facts.facts);
}

void dumpTable(char *selection) {
    if (strcmp(selection, "knowledge") == 0)
        dumpKnowledge();
    else if (strcmp(selection, "symbols") == 0)
        dumpSymbols();
    else {
        char message[MAX_PPC_RECORD_SIZE];
        snprintf(message, sizeof(message), "Nothing to dump for '%s', the selections are: knowledge, symbols",
                 selection);
        errorMessage(ERR_ST, message);
    }
}
