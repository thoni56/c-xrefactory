#ifndef CXREF_H_INCLUDED
#define CXREF_H_INCLUDED


#include "browsingmenu.h"
#include "session.h"
#include "server.h"
#include "symbol.h"
#include "usage.h"

typedef enum {
    CHECK_IF_SELECTED,
    DO_NOT_CHECK_IF_SELECTED,
} CheckIfSelectedKind;


enum menuFilterLevels {
    MenuFilterAllWithName        = 0,  // Protocol value sent from Emacs
    MenuFilterExactMatch         = 1,
    MenuFilterExactMatchSameFile = 2,
    MAX_MENU_FILTER_LEVEL,
};

enum refsFilterLevels {
    ReferenceFilterAll                    = 0,  // Protocol value sent from Emacs
    ReferenceFilterExcludeReads           = 1,  // also toplevel usage (USAGE_TOP_LEVEL_USED)
    ReferenceFilterExcludeReadsAndAddress = 2,  // also extend usage (USAGE_EXTEND_USAGE)
    ReferenceFilterDefinitionsOnly        = 3,
    MAX_REF_LIST_FILTER_LEVEL,
};


extern bool isSameReferenceableItem(ReferenceableItem *p1, ReferenceableItem *p2);
extern bool haveSameBareName(ReferenceableItem *p1, ReferenceableItem *p2);
extern void recomputeSelectedReferenceable(SessionStackEntry *refs );
extern void processSelectedReferences(SessionStackEntry *rstack,
                                        void (*referencesMapFun)(SessionStackEntry *rstack,
                                                                 BrowsingMenu *ss));
extern int collectDeclaringFiles(SessionStackEntry *session, int fileNumbers[], int maxFiles);
extern void popReferenceOnly(void);
extern int getFileNumberFromName(char *name);
extern Reference *handleFoundSymbolReference(Symbol *symbol, Position position, Usage usage, int includedFileNumber);
extern void selectReferenceableAtCursor(ReferenceableItem *foundMember, Position defaultPosition,
                                        Usage defaultUsage, Position position, Usage usage);
extern void addTrivialCxReference (char *name, Type type, Storage storage,
                                   Position position, Usage usage);
extern void setCallerPosition(Position position);
extern int findMatchingBrowsingMenuItem(ReferenceableItem *p, SessionStackEntry *rstack,
                                        BrowsingMenu **rss, CheckIfSelectedKind checkIfSelected);
extern BrowsingMenu *createSelectionMenu(ReferenceableItem *dd);

extern void createSelectionMenuForOperation(ServerOperation command);
extern bool showSelectionMenu(ServerOperation operation);
extern bool filterLevelAtLeast(unsigned level, unsigned atLeast);
extern void getLineAndColumnCursorPositionFromCommandLineOptions( int *l, int *c );
extern void olcxPushSpecialCheckMenuSym(char *name);

extern void answerEditorAction(void);

extern void saveReferences(void);


#endif
