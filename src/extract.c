#include "extract.h"
#include "extract_internal.h"

#include <string.h>

#include "head.h"
#include "commons.h"
#include "cxref.h"
#include "filedescriptor.h"
#include "globals.h"
#include "list.h"
#include "log.h"
#include "memory.h"
#include "misc.h"
#include "parsing.h"
#include "protocol.h"
#include "ppc.h"
#include "protocol.h"
#include "referenceableitemtable.h"
#include "semact.h"
#include "stackmemory.h"
#include "symboltable.h"


#define EXTRACT_GEN_BUFFER_SIZE 500000
#define EXTRACT_REFERENCE_ARG_STRING "&"
#define EXTRACT_OUTPUT_PARAM_PREFIX "*_"


/* Where the region and the function around it are, found during the parse */
typedef struct {
    bool              extractProcessedFlag;
    struct codeBlock *blockAtBegin;
    struct codeBlock *blockAtEnd;
    unsigned          functionBeginPosition;
    unsigned          previousFunctionBeginPosition;
    int               blockBeginLine;
    int               cxMemoryIndexAtFunctionBegin;
    int               cxMemoryIndexAtFunctionEnd;
    int               cxMemoryIndexAtBlockBegin;
    int               cxMemoryIndexAtBlockEnd;
} Extraction;

static Extraction extraction;

void resetExtraction(void) {
    extraction = (Extraction){0};
}


protected bool isImplicitFunctionShadowLinkName(char *linkName) {
    /* Extract-mode encodes an implicit-decl symbol as
     *     " extern !int! !<name>!()!<file>-<line>-<col>-<counter>"
     * so " extern !int! !" is the fixed flag + storage ("extern") in its own
     * field + base type ("int") + separator/space/separator opening the nnn
     * name wrapper, and "()!" marks the function-type suffix ending just
     * before the position. */
    return strncmp(linkName, " extern !int! !", 15) == 0
        && strstr(linkName, "()!") != NULL;
}

/* Skip storage, type-prefix and declarator fields; the name is the fourth.
 * Returns false for a link name without that form, which anything but a local
 * or an implicit-function shadow has. */
protected bool extractNameFromLinkName(char *linkName, char *name) {
    char *p1 = strchr(linkName, LINK_NAME_SEPARATOR);
    if (p1 == NULL) return false;
    char *p2 = strchr(p1 + 1, LINK_NAME_SEPARATOR);
    if (p2 == NULL) return false;
    char *p3 = strchr(p2 + 1, LINK_NAME_SEPARATOR);
    if (p3 == NULL) return false;
    char *nameStart = p3 + 1;
    char *nameEnd = strchr(nameStart, LINK_NAME_SEPARATOR);
    if (nameEnd == NULL) return false;
    size_t len = nameEnd - nameStart;
    memcpy(name, nameStart, len);
    name[len] = '\0';
    return true;
}

protected void spliceShadowIfMatches(ProgramGraphNode **program, ReferenceableItem *shadowItem) {
    if (!isImplicitFunctionShadowLinkName(shadowItem->linkName))
        return;
    char shadowName[TMP_STRING_SIZE];
    if (!extractNameFromLinkName(shadowItem->linkName, shadowName))
        return;

    for (ProgramGraphNode *p = *program; p != NULL; p = p->next) {
        if (p->reference->usage != UsageDefined)
            continue;
        if (p->regionSide != DATAFLOW_INSIDE_BLOCK)
            continue;
        char localName[TMP_STRING_SIZE];
        if (!extractNameFromLinkName(p->referenceableItem->linkName, localName)
            || strcmp(localName, shadowName) != 0)
            continue;

        for (Reference *r = shadowItem->references; r != NULL; r = r->next) {
            ProgramGraphNode *newNode = cxAlloc(sizeof(ProgramGraphNode));
            newNode->reference = r;
            newNode->referenceableItem = p->referenceableItem;
            newNode->jump = NULL;
            newNode->regionSide = DATAFLOW_OUTSIDE_BLOCK;
            newNode->state = 0;
            newNode->visited = false;
            newNode->classification = CLASSIFIED_AS_NONE;
            newNode->next = *program;
            *program = newNode;
        }
        return;
    }
}


/* ********************** Data Flow analysis bits ********************* */


static bool linearOrder(ProgramGraphNode *n1, ProgramGraphNode *n2);

static void spliceShadowCallback(ReferenceableItem *item, void *programPtr) {
    spliceShadowIfMatches((ProgramGraphNode **) programPtr, item);
}

static void spliceImplicitShadowsIntoGraph(ProgramGraphNode **program) {
    mapOverReferenceableItemTableWithPointer(spliceShadowCallback, program);
    LIST_SORT(ProgramGraphNode, *program, linearOrder);
}

static void dumpProgramToLog(ProgramGraphNode *program) {
    log_trace("[ProgramDump begin]");
    for (ProgramGraphNode *p=program; p!=NULL; p=p->next) {
        log_trace("%p: %2d %2d %s %s", p,
                p->regionSide, p->state,
                p->referenceableItem->linkName,
                usageKindEnumName[p->reference->usage]+5);
        if (p->referenceableItem->type==TypeLabel && p->reference->usage!=UsageDefined) {
            log_trace("    Jump: %p", p->jump);
        }
    }
    log_trace("[ProgramDump end]");
}

/* Non-static because unused - use from debugger */
void dumpProgram(ProgramGraphNode *program) {
    printf("[ProgramDump begin]\n");
    for (ProgramGraphNode *p=program; p!=NULL; p=p->next) {
        printf("%p: %2d %2d %s %s\n", p,
                p->regionSide, p->state,
                p->referenceableItem->linkName,
                usageKindEnumName[p->reference->usage]+5);
        if (p->referenceableItem->type==TypeLabel && p->reference->usage!=UsageDefined) {
            printf("    Jump: %p\n", p->jump);
        }
    }
    printf("[ProgramDump end]\n");
}

Symbol *addContinueBreakLabelSymbol(int labn, char *name) {
    Symbol *symbol;

    if (parsingConfig.purpose != PARSE_TO_EXTRACT)
        return NULL;

    symbol = newSymbolAsLabel(name, name, NO_POSITION, labn);
    symbol->type = TypeLabel;
    symbol->storage = StorageAuto;

    addToSymbolTable(symbol);
    return symbol;
}


void generateContinueBreakReference(char *name) {
    Symbol symbol, *foundSymbol;

    if (parsingConfig.purpose != PARSE_TO_EXTRACT)
        return;

    fillSymbolWithLabel(&symbol, name, name, NO_POSITION, 0);
    symbol.type = TypeLabel;
    symbol.storage = StorageAuto;

    if (symbolTableIsMember(symbolTable, &symbol, NULL, &foundSymbol)) {
        generateInternalLabelReference(foundSymbol->labelIndex, UsageUsed);
    }
}

void generateSwitchCaseFork(bool isLast) {
    Symbol symbol, *foundSymbol;

    if (parsingConfig.purpose != PARSE_TO_EXTRACT)
        return;

    fillSymbolWithLabel(&symbol, SWITCH_LABEL_NAME, SWITCH_LABEL_NAME, NO_POSITION, 0);
    symbol.type = TypeLabel;
    symbol.storage = StorageAuto;

    if (symbolTableIsMember(symbolTable, &symbol, NULL, &foundSymbol)) {
        generateInternalLabelReference(foundSymbol->labelIndex, UsageDefined);
        if (!isLast) {
            foundSymbol->labelIndex++;
            generateInternalLabelReference(foundSymbol->labelIndex, UsageFork);
        }
    }
}

static ProgramGraphNode *newProgramGraphNode(ReferenceableItem *referenceableItem,
                                             Reference *reference, ProgramGraphNode *jump,
                                             char regionSide, char state, char classifcation,
                                             ProgramGraphNode *next
) {
    ProgramGraphNode *programGraph = cxAlloc(sizeof(ProgramGraphNode));

    programGraph->reference = reference;
    programGraph->referenceableItem = referenceableItem;
    programGraph->jump = jump;
    programGraph->regionSide = regionSide;
    programGraph->state = state;
    programGraph->visited = false;
    programGraph->classification = classifcation;
    programGraph->next = next;

    return programGraph;
}

static void extractFunGraphRef(ReferenceableItem *referenceableItem, void *prog) {
    ProgramGraphNode **ap = (ProgramGraphNode **) prog;
    for (Reference *r=referenceableItem->references; r!=NULL; r=r->next) {
        if (cxMemoryPointerIsBetween(r, extraction.cxMemoryIndexAtFunctionBegin,
                                     extraction.cxMemoryIndexAtFunctionEnd)
            ){
            ProgramGraphNode *p = newProgramGraphNode(referenceableItem, r, NULL, 0, 0,
                                                      CLASSIFIED_AS_NONE, *ap);
            *ap = p;
        }
    }
}

static ProgramGraphNode *getGraphAddress(ProgramGraphNode *program, Reference *ref) {
    ProgramGraphNode *result = NULL;

    for (ProgramGraphNode *p=program; result==NULL && p!=NULL; p=p->next) {
        if (p->reference == ref)
            result = p;
    }
    return result;
}

static Reference *getLabelDefinitionReference(ReferenceableItem *lab) {
    Reference *result;

    for (result=lab->references; result!=NULL && result->usage!=UsageDefined; result=result->next)
        ;
    if (result == NULL) {
        char tmpBuff[TMP_BUFF_SIZE];
        sprintf(tmpBuff,"jump to unknown label '%s'",lab->linkName);
        errorMessage(ERR_ST,tmpBuff);
    }
    return result;
}

static ProgramGraphNode *getLabelGraphAddress(ProgramGraphNode *program,
                                                ReferenceableItem     *lab
                                                ) {
    ProgramGraphNode  *res;
    Reference         *defref;
    assert(lab->type == TypeLabel);
    defref = getLabelDefinitionReference(lab);
    res = getGraphAddress(program, defref);
    return res;
}

static bool linearOrder(ProgramGraphNode *n1, ProgramGraphNode *n2) {
    return n1->reference < n2->reference;
}

static ProgramGraphNode *makeProgramGraph(void) {
    ProgramGraphNode *program = NULL;

    mapOverReferenceableItemTableWithPointer(extractFunGraphRef, ((void *) &program));
    LIST_SORT(ProgramGraphNode, program, linearOrder);
    dumpProgramToLog(program);
    for (ProgramGraphNode *p=program; p!=NULL; p=p->next) {
        if (p->referenceableItem->type==TypeLabel && p->reference->usage!=UsageDefined) {
            // resolve the jump
            p->jump = getLabelGraphAddress(program, p->referenceableItem);
        }
    }
    return program;
}

static bool hasBit(unsigned state, DataFlowBits bit) {
    return (state & bit) != 0;
}

static void analyzeVariableDataFlow(ProgramGraphNode *p, ReferenceableItem *referenceableItem,
                                    unsigned incomingState) {
    unsigned propagatingState = incomingState;  // State flowing through the for-loop

    for (; p!=NULL; p=p->next) {
    again:
        // === Avoid redundant processing ===
        if (p->visited && p->state == propagatingState)
            return;  // Fixed point reached; no new information
        p->visited = true;

        // === Accumulate state from incoming + node's stored state ===
        unsigned accumulatedState = (propagatingState | p->state);
        p->state = accumulatedState;

        // === Process node based on type and variable being analyzed ===
        unsigned nodeProcessingState = accumulatedState;
        unsigned valueStateIfAssignedHere = p->regionSide;

        if (p->referenceableItem == referenceableItem) {          // the examined variable
            if (p->reference->usage == UsageAddrUsed) {
                nodeProcessingState = valueStateIfAssignedHere;
                // change only state, so usage is kept
            } else if (p->reference->usage == UsageLvalUsed
                       || p->reference->usage == UsageDefined) {
                // variable is assigned here, so reset its stored state too
                p->state = nodeProcessingState = valueStateIfAssignedHere;
            }
        } else if (p->referenceableItem->type==TypeBlockMarker &&
                   (p->regionSide&DATAFLOW_INSIDE_BLOCK) == 0) {
            // === Region boundary crossing: add special flags ===
            // leaving the block
            if (hasBit(nodeProcessingState, DATAFLOW_INSIDE_BLOCK)) {
                // leaving and value is set from inside, preset for possible reentering
                nodeProcessingState |= DATAFLOW_INSIDE_REENTER;
            }
            if (hasBit(nodeProcessingState, DATAFLOW_OUTSIDE_BLOCK)) {
                // leaving and value is set from outside, set value passing flag
                nodeProcessingState |= DATAFLOW_INSIDE_PASSING;
            }
        }

        // === Handle control flow (labels, gotos, branches) ===
        if (p->referenceableItem->type==TypeLabel) {
            if (p->reference->usage==UsageUsed) {  // goto
                propagatingState = nodeProcessingState;
                p = p->jump;
                goto again;
            } else if (p->reference->usage==UsageFork) {   // branching
                analyzeVariableDataFlow(p->jump, referenceableItem, nodeProcessingState);
            }
        }

        // === Carry forward for next iteration ===
        propagatingState = nodeProcessingState;
    }
}

static bool isValueFromBlockUsedAfter(unsigned outUsages) {
    return hasBit(outUsages, DATAFLOW_INSIDE_BLOCK);
}

static bool hasSimpleOutflowOnly(unsigned inUsages, unsigned outUsages) {
    return !hasBit(inUsages, DATAFLOW_INSIDE_REENTER) && !hasBit(inUsages, DATAFLOW_OUTSIDE_BLOCK)
        && !hasBit(outUsages, DATAFLOW_INSIDE_PASSING);
}

static bool isValueUsedFromOutside(unsigned inUsages) {
    return hasBit(inUsages, DATAFLOW_INSIDE_REENTER);
}

static bool hasAnyUsageInBlock(unsigned inUsages) {
    return inUsages != 0;
}

static bool isVariableUsedOutsideBlock(unsigned outUsages) {
    return hasBit(outUsages, DATAFLOW_INSIDE_BLOCK) || hasBit(outUsages, DATAFLOW_OUTSIDE_BLOCK);
}

static void collectVariableUsages(ProgramGraphNode *program, ProgramGraphNode *variableNode,
                                  unsigned *inUsages, unsigned *outUsages
) {
    ProgramGraphNode *p;

    *inUsages = 0;
    *outUsages = 0;

    for (p = program; p != NULL; p = p->next) {
        if (p->referenceableItem == variableNode->referenceableItem
            && p->reference->usage != UsageNone) {
            if (p->regionSide == DATAFLOW_INSIDE_BLOCK) {
                *inUsages |= p->state;
            } else if (p->regionSide == DATAFLOW_OUTSIDE_BLOCK) {
                *outUsages |= p->state;
            } else
                assert(0);
        }
    }
}

static bool hasStaticLifetime(ReferenceableItem *referenceableItem) {
    return referenceableItem->storage == StorageStatic
        || referenceableItem->storage == StorageThreadLocal;
}

/* A static keeps its value between calls, so a write to it in the block is
 * never dead, whatever the data flow of one call says. It matters when the value
 * is needed anywhere but the block: read in the block before it is written there
 * (the initializer, or an earlier call), or read outside the block. */
static bool isStaticWrittenInBlockAndNeededElsewhere(ProgramGraphNode *program,
                                                     ProgramGraphNode *variableNode,
                                                     unsigned inUsages) {
    bool writtenInBlock = false;
    bool readOutsideBlock = false;

    for (ProgramGraphNode *p = program; p != NULL; p = p->next) {
        if (p->referenceableItem != variableNode->referenceableItem)
            continue;
        Usage usage = p->reference->usage;
        if (p->regionSide == DATAFLOW_INSIDE_BLOCK
            && (usage == UsageLvalUsed || usage == UsageAddrUsed))
            writtenInBlock = true;
        if (p->regionSide == DATAFLOW_OUTSIDE_BLOCK
            && (usage == UsageUsed || usage == UsageAddrUsed))
            readOutsideBlock = true;
    }
    return writtenInBlock && (hasBit(inUsages, DATAFLOW_OUTSIDE_BLOCK) || readOutsideBlock);
}

static ExtractClassification classifyVariableUsingDataFlow(ProgramGraphNode *program,
                                                           ProgramGraphNode *variableNode) {
    ProgramGraphNode *p;
    ReferenceableItem *referenceableItem;
    unsigned inUsages, outUsages;

    referenceableItem = variableNode->referenceableItem;
    for (p=program; p!=NULL; p=p->next) {
        p->state = 0;
        p->visited = false;
    }
    //&dumpProgramToLog(program);
    analyzeVariableDataFlow(program, referenceableItem, DATAFLOW_ANALYZED);
    //&dumpProgramToLog(program);
    collectVariableUsages(program, variableNode, &inUsages, &outUsages);

    // inUsages marks usages in the block (from inside, or from ouside)
    // outUsages marks usages out of block (from inside, or from ouside)
    if (variableNode->regionSide == DATAFLOW_OUTSIDE_BLOCK) {
        // a variable defined outside of the block
        if (hasStaticLifetime(referenceableItem)
            && isStaticWrittenInBlockAndNeededElsewhere(program, variableNode, inUsages))
            return CLASSIFIED_AS_IN_OUT_ARGUMENT;
        if (isValueFromBlockUsedAfter(outUsages)) {
            // a value set in the block is used outside
            if (hasSimpleOutflowOnly(inUsages, outUsages)) {
                return CLASSIFIED_AS_OUT_ARGUMENT;
            } else {
                return CLASSIFIED_AS_IN_OUT_ARGUMENT;
            }
        }
        if (isValueUsedFromOutside(inUsages))
            return CLASSIFIED_AS_IN_OUT_ARGUMENT;
        if (hasBit(inUsages, DATAFLOW_OUTSIDE_BLOCK))
            return CLASSIFIED_AS_VALUE_ARGUMENT;
        if (hasAnyUsageInBlock(inUsages))
            return CLASSIFIED_AS_LOCAL_VAR;
        return CLASSIFIED_AS_NONE;
    } else {
        if (isVariableUsedOutsideBlock(outUsages)) {
            // a variable defined inside the region used outside
            return CLASSIFIED_AS_LOCAL_OUT_ARGUMENT;
        } else {
            return CLASSIFIED_AS_NONE;
        }
    }
}

static unsigned toogleInOutBlock(unsigned *pos) {
    if (*pos == DATAFLOW_INSIDE_BLOCK)
        *pos = DATAFLOW_OUTSIDE_BLOCK;
    else if (*pos == DATAFLOW_OUTSIDE_BLOCK)
        *pos = DATAFLOW_INSIDE_BLOCK;
    else
        assert(0);

    return *pos;
}

static void setInOutBlockFields(ProgramGraphNode *program) {
    ProgramGraphNode *p;
    unsigned    pos;
    pos = DATAFLOW_OUTSIDE_BLOCK;
    for (p=program; p!=NULL; p=p->next) {
        if (p->referenceableItem->type == TypeBlockMarker) {
            toogleInOutBlock(&pos);
        }
        p->regionSide = pos;
    }
}

static bool areThereJumpsInOrOutOfBlock(ProgramGraphNode *program) {
    for (ProgramGraphNode *p=program; p!=NULL; p=p->next) {
        assert(p->referenceableItem!=NULL);
        if (p->referenceableItem->type==TypeLabel) {
            assert(p->reference!=NULL);
            if (p->reference->usage==UsageUsed || p->reference->usage==UsageFork) {
                assert(p->jump != NULL);
                if (p->regionSide != p->jump->regionSide) {
                    //&fprintf(dumpOut,"jump in/out at %s : %x\n",p->referenceableItem->linkName, p);
                    return true;
                }
            }
        }
    }
    return false;
}

/* Storage classes an extractable block-local can have. 'extern' and 'typedef'
 * are excluded on purpose: an 'extern' declared inside the block, and the
 * implicit-declaration shadows spliced in by spliceShadowIfMatches(), name
 * things the extracted function still reaches by name, so they must not become
 * parameters. */
static bool hasBlockLocalStorage(Storage storage) {
    return storage == StorageAuto
        || storage == StorageRegister
        || storage == StorageStatic
        || storage == StorageThreadLocal;
}

/* A block-local is recognised by its link name: everything declared at nesting
 * level > 0 goes through setLocalVariableLinkName(), which prefixes the extract
 * flag, while a file-scope symbol gets "file!name". The link name is the only
 * place the lexical nesting survives -- storage alone cannot tell a
 * block-local 'static' from a file-scope one. */
static bool isLocalVariable(ProgramGraphNode *node) {
    return node->reference->usage==UsageDefined
        &&  node->referenceableItem->type==TypeDefault
        &&  node->referenceableItem->linkName[0]==LINK_NAME_EXTRACT_DEFAULT_FLAG
        &&  hasBlockLocalStorage(node->referenceableItem->storage);
}

static void classifyLocalVariables(ProgramGraphNode *program) {
    for (ProgramGraphNode *node=program; node!=NULL; node=node->next) {
        if (isLocalVariable(node)) {
            node->classification = classifyVariableUsingDataFlow(program, node);
        }
    }
}

/* This should really be split into three different functions, one for
 * each result: name, declarator, declaration...
 * Name... DONE */
/* withStorage=false drops the storage class, which is what a copy needs: the
 * local that an in/out parameter is copied into is not the static it copies. */
static void getLocalVarStringFromLinkName(char *linkName, char *name, char *declarator, char *declaration,
                                          char *declStar, bool shouldCopyName, bool withStorage) {
    char *src, *nameP, *declarationP, *declaratorP;

    log_trace("%s '%s'", __FUNCTION__, linkName);

    // linkName always starts with a space?
    // Storage:
    for (src=linkName+1, declarationP=declaration, declaratorP=declarator;
         *src!=0 && *src!=LINK_NAME_SEPARATOR;
         src++
    ) {
        if (withStorage)
            *declarationP++ = *declaratorP++ = *src;
    }

    assert(*src);
    // Type:
    for (src++; *src!=0 && *src!=LINK_NAME_SEPARATOR; src++, declarationP++, declaratorP++) {
        *declarationP = *declaratorP = *src;
    }
    *declaratorP = 0;

    assert(*src);
    // Declarator:
    for (src++; *src!=0 && *src!=LINK_NAME_SEPARATOR; src++, declarationP++) {
        *declarationP = *src;
    }

    assert(*src);
    declarationP = strmcpy(declarationP, declStar);

    for (nameP=name, src++; *src!=0 && *src!=LINK_NAME_SEPARATOR; src++, nameP++) {
        *nameP = *src;
        if (shouldCopyName)
            *declarationP++ = *src;
    }
    assert(*src);
    *nameP = 0;

    assert(*src);
    for (src++; *src!=0 && *src!=LINK_NAME_SEPARATOR; src++, declarationP++) {
        *declarationP = *src;
    }
    *declarationP = 0;
}

/* withStorage=false drops the storage class, which is what a parameter needs:
 * it can never be 'static' or 'register'. A declaration generated in the
 * enclosing scope keeps it. */
static void getLocalVariableDeclarationFromLinkName(char *linkName, char *declaration,
                                                   char *declarationPrefix, bool shouldCopyName,
                                                   bool withStorage) {
    char *src, *declarationP;

    log_trace("%s '%s'", __FUNCTION__, linkName);

    // linkName always starts with a space?
    // Storage:
    for (src=linkName+1, declarationP=declaration;
         *src!=0 && *src!=LINK_NAME_SEPARATOR;
         src++
    ) {
        if (withStorage)
            *declarationP++ = *src;
    }
    assert(*src);

    // Type/Declarator:
    for (src++; *src!=0 && *src!=LINK_NAME_SEPARATOR; src++, declarationP++) {
        *declarationP = *src;
    }
    assert(*src);

    for (src++; *src!=0 && *src!=LINK_NAME_SEPARATOR; src++, declarationP++) {
        *declarationP = *src;
    }
    assert(*src);

    // Declaration prefix
    declarationP = strmcpy(declarationP, declarationPrefix);

    // Name
    for (src++; *src!=0 && *src!=LINK_NAME_SEPARATOR; src++) {
        if (shouldCopyName)
            *declarationP++ = *src;
    }
    assert(*src);

    // What part is this?
    for (src++; *src!=0 && *src!=LINK_NAME_SEPARATOR; src++, declarationP++) {
        *declarationP = *src;
    }
    *declarationP = 0;
}

/* For the generators, which only ask about locals: any other link name is a bug */
static void getLocalVariableNameFromLinkName(char *linkName, char *name) {
    log_trace("%s '%s'", __FUNCTION__, linkName);

    if (!extractNameFromLinkName(linkName, name))
        assert(0);
}

static void reclassifyInOutVariables(ProgramGraphNode *program) {
    ProgramGraphNode *op = NULL;
    bool uniqueOutFlag = true;

    for (ProgramGraphNode *p=program; p!=NULL; p=p->next) {
        if (parsingConfig.extractMode == EXTRACT_FUNCTION) {
            if (p->classification == CLASSIFIED_AS_OUT_ARGUMENT
                || p->classification == CLASSIFIED_AS_LOCAL_OUT_ARGUMENT
            ) {
                if (op == NULL)
                    op = p;
                else
                    uniqueOutFlag = false;
                // re-classify to in_out
            }
        }
    }

    if (op!=NULL && uniqueOutFlag) {
        if (op->classification == CLASSIFIED_AS_LOCAL_OUT_ARGUMENT) {
            op->classification = CLASSIFIED_AS_LOCAL_RESULT_VALUE;
        } else {
            op->classification = CLASSIFIED_AS_RESULT_VALUE;
        }
        return;
    }

    op = NULL;
    uniqueOutFlag = true;
    for (ProgramGraphNode *p=program; p!=NULL; p=p->next) {
        if (parsingConfig.extractMode == EXTRACT_FUNCTION) {
            if (p->classification == CLASSIFIED_AS_IN_OUT_ARGUMENT) {
                if (op == NULL)
                    op = p;
                else
                    uniqueOutFlag = false;
                // re-classify to in_out
            }
        }
    }

    if (op!=NULL && uniqueOutFlag) {
        op->classification = CLASSIFIED_AS_IN_RESULT_VALUE;
    }
}

/* ************************** macro ********************************* */
/* Preparing for extract function or macro inside expression, e.g.    */
/*     if (some expression) ... and we want extract "some expression" */
/* But how do we know this...                                         */
bool isInExpression = false;

static int strcatf(char *resultingString, char *format, ...) {
    va_list args;
    va_start(args, format);
    return vsprintf(resultingString+strlen(resultingString), format, args);
}

static void generateNewMacroCall(ProgramGraphNode *program, char *extractionName) {
    bool isFirstArgument = true;
    char resultingString[EXTRACT_GEN_BUFFER_SIZE+1] = "";

    if (isInExpression)
        strcatf(resultingString, "%s", extractionName);
    else

        strcatf(resultingString, "\t%s", extractionName);

    for (ProgramGraphNode *p=program; p!=NULL; p=p->next) {
        if (p->classification == CLASSIFIED_AS_VALUE_ARGUMENT
            ||  p->classification == CLASSIFIED_AS_IN_OUT_ARGUMENT
            ||  p->classification == CLASSIFIED_AS_ADDRESS_ARGUMENT
            ||  p->classification == CLASSIFIED_AS_OUT_ARGUMENT
            ||  p->classification == CLASSIFIED_AS_LOCAL_OUT_ARGUMENT
            ||  p->classification == CLASSIFIED_AS_RESULT_VALUE
            ||  p->classification == CLASSIFIED_AS_IN_RESULT_VALUE
            ||  p->classification == CLASSIFIED_AS_LOCAL_VAR
        ) {
            char name[TMP_STRING_SIZE];
            getLocalVariableNameFromLinkName(p->referenceableItem->linkName, name);
            strcatf(resultingString, "%s%s", isFirstArgument?"(":", " , name);
            isFirstArgument = false;
        }
    }

    if (isInExpression)
        strcatf(resultingString, "%s)", isFirstArgument?"(":"");
    else
        strcatf(resultingString, "%s);\n", isFirstArgument?"(":"");

    assert(strlen(resultingString)<EXTRACT_GEN_BUFFER_SIZE-1);
    ppcGenRecord(PPC_STRING_VALUE, resultingString);
}

static void generateNewMacroHead(ProgramGraphNode *program, char *extractionName) {
    bool isFirstArgument = true;
    char resultingString[EXTRACT_GEN_BUFFER_SIZE+1] = "";

    strcatf(resultingString, "#define %s", extractionName);
    for (ProgramGraphNode *p=program; p!=NULL; p=p->next) {
        if (p->classification == CLASSIFIED_AS_VALUE_ARGUMENT
            ||  p->classification == CLASSIFIED_AS_IN_OUT_ARGUMENT
            ||  p->classification == CLASSIFIED_AS_OUT_ARGUMENT
            ||  p->classification == CLASSIFIED_AS_LOCAL_OUT_ARGUMENT
            ||  p->classification == CLASSIFIED_AS_ADDRESS_ARGUMENT
            ||  p->classification == CLASSIFIED_AS_RESULT_VALUE
            ||  p->classification == CLASSIFIED_AS_IN_RESULT_VALUE
            ||  p->classification == CLASSIFIED_AS_LOCAL_VAR
        ) {
            char name[MAX_EXTRACT_FUN_HEAD_SIZE];
            getLocalVariableNameFromLinkName(p->referenceableItem->linkName, name);
            strcatf(resultingString, "%s%s", isFirstArgument?"(":"," , name);
            isFirstArgument = false;
        }
    }
    strcatf(resultingString, "%s) {\\\n", isFirstArgument?"(":"");
    assert(strlen(resultingString)<EXTRACT_GEN_BUFFER_SIZE-1);
    ppcGenRecord(PPC_STRING_VALUE, resultingString);
}

static void generateNewMacroTail(void) {
    ppcGenRecord(PPC_STRING_VALUE, "}\n\n");
}



/* ********************** C function **************************** */


static void generateNewFunctionCall(ProgramGraphNode *program, char *extractionName) {
    bool isFirstArgument = true;
    char resultingString[EXTRACT_GEN_BUFFER_SIZE+1] = "";

    char lastDeclarator[TMP_STRING_SIZE] = "";
    int lastDeclaratorLength = 0;
    for (ProgramGraphNode *p=program; p!=NULL; p=p->next) {
        if (p->classification == CLASSIFIED_AS_LOCAL_OUT_ARGUMENT) {
            char name[TMP_STRING_SIZE];
            char declarator[TMP_STRING_SIZE];
            char declaration[TMP_STRING_SIZE];
            getLocalVarStringFromLinkName(p->referenceableItem->linkName, name, declarator, declaration, "", true, true);
            if (strcmp(lastDeclarator, declarator) == 0) {
                strcatf(resultingString, ",%s", declaration+lastDeclaratorLength);
            } else {
                if (lastDeclarator[0] != 0)
                    strcat(resultingString, ";\n");
                strcpy(lastDeclarator, declarator);
                lastDeclaratorLength = strlen(lastDeclarator);
                strcatf(resultingString, "\t%s", declaration);
            }
        }
    }
    if (lastDeclarator[0] != 0)
        strcat(resultingString, ";\n");

    ProgramGraphNode *p;
    for (p=program; p!=NULL; p=p->next) {
        if (p->classification == CLASSIFIED_AS_RESULT_VALUE
            || p->classification == CLASSIFIED_AS_LOCAL_RESULT_VALUE
            || p->classification == CLASSIFIED_AS_IN_RESULT_VALUE
        )
            break;
    }
    if (p!=NULL) {
        char name[TMP_STRING_SIZE];
        char declaration[TMP_STRING_SIZE];
        getLocalVariableNameFromLinkName(p->referenceableItem->linkName, name);
        /* Declared in the caller's scope, so it keeps its storage class */
        getLocalVariableDeclarationFromLinkName(p->referenceableItem->linkName, declaration, "", true, true);
        if (p->classification == CLASSIFIED_AS_LOCAL_RESULT_VALUE) {
            strcatf(resultingString, "\t%s = ", declaration);
        } else {
            strcatf(resultingString,"\t%s = ", name);
        }
    } else {
        if (!isInExpression)
            strcat(resultingString, "\t");
    }
    strcatf(resultingString, "%s", extractionName);

    for (ProgramGraphNode *p=program; p!=NULL; p=p->next) {
        if (p->classification == CLASSIFIED_AS_VALUE_ARGUMENT
            || p->classification == CLASSIFIED_AS_IN_RESULT_VALUE
        ) {
            char name[TMP_STRING_SIZE];
            getLocalVariableNameFromLinkName(p->referenceableItem->linkName, name);
            strcatf(resultingString, "%s%s", isFirstArgument?"(":", " , name);
            isFirstArgument = false;
        }
    }
    for (ProgramGraphNode *p=program; p!=NULL; p=p->next) {
        if (p->classification == CLASSIFIED_AS_IN_OUT_ARGUMENT
            || p->classification == CLASSIFIED_AS_ADDRESS_ARGUMENT
            || p->classification == CLASSIFIED_AS_OUT_ARGUMENT
            || p->classification == CLASSIFIED_AS_LOCAL_OUT_ARGUMENT
        ) {
            char name[TMP_STRING_SIZE];
            getLocalVariableNameFromLinkName(p->referenceableItem->linkName, name);
            strcatf(resultingString, "%s&%s", isFirstArgument?"(":", " , name);
            isFirstArgument = false;
        }
    }

    if (isInExpression)         /* TODO - how can we know this...? */
        strcatf(resultingString, "%s)", isFirstArgument?"(":"");
    else
        strcatf(resultingString, "%s);\n", isFirstArgument?"(":"");
    assert(strlen(resultingString)<EXTRACT_GEN_BUFFER_SIZE-1);

    ppcGenRecord(PPC_STRING_VALUE, resultingString);
}

static void generateNewFunctionHead(ProgramGraphNode *program, char *extractionName) {
    char nhead[MAX_EXTRACT_FUN_HEAD_SIZE+2];
    int nhi, ldclaLen;
    char ldcla[TMP_STRING_SIZE];
    char declarator[TMP_STRING_SIZE];
    char declaration[MAX_EXTRACT_FUN_HEAD_SIZE];
    char name[MAX_EXTRACT_FUN_HEAD_SIZE];
    int isFirstArgument = true;
    char resultingString[EXTRACT_GEN_BUFFER_SIZE+1] = "";

    /* function header */
    nhi = 0;
    sprintf(nhead+nhi,"%s",extractionName);
    nhi += strlen(nhead+nhi);
    for (ProgramGraphNode *p=program; p!=NULL; p=p->next) {
        if (p->classification == CLASSIFIED_AS_VALUE_ARGUMENT
            || p->classification == CLASSIFIED_AS_IN_RESULT_VALUE
        ) {
            getLocalVariableDeclarationFromLinkName(p->referenceableItem->linkName, declaration, "", true, false);
            sprintf(nhead+nhi, "%s%s", isFirstArgument?"(":", " , declaration);
            nhi += strlen(nhead+nhi);
            isFirstArgument = false;
        }
    }
    for (ProgramGraphNode *p=program; p!=NULL; p=p->next) {
        if (p->classification == CLASSIFIED_AS_IN_OUT_ARGUMENT
            ||  p->classification == CLASSIFIED_AS_OUT_ARGUMENT
            ||  p->classification == CLASSIFIED_AS_LOCAL_OUT_ARGUMENT
        ) {
            getLocalVariableDeclarationFromLinkName(p->referenceableItem->linkName, declaration, EXTRACT_OUTPUT_PARAM_PREFIX,
                                                    true, false);
            sprintf(nhead+nhi, "%s%s", isFirstArgument?"(":", " , declaration);
            nhi += strlen(nhead+nhi);
            isFirstArgument = false;
        }
    }
    for (ProgramGraphNode *p=program; p!=NULL; p=p->next) {
        if (p->classification == CLASSIFIED_AS_ADDRESS_ARGUMENT) {
            getLocalVariableDeclarationFromLinkName(p->referenceableItem->linkName, declaration, EXTRACT_REFERENCE_ARG_STRING, true, false);
            sprintf(nhead+nhi, "%s%s", isFirstArgument?"(":", " , declaration);
            nhi += strlen(nhead+nhi);
            isFirstArgument = false;
        }
    }
    sprintf(nhead+nhi, "%s)", isFirstArgument?"(":"");
    nhi += strlen(nhead+nhi);

    strcat(resultingString, "static ");

    ProgramGraphNode *p;
    for (p=program; p!=NULL; p=p->next) {
        if (p->classification == CLASSIFIED_AS_RESULT_VALUE
            || p->classification == CLASSIFIED_AS_LOCAL_RESULT_VALUE
            || p->classification == CLASSIFIED_AS_IN_RESULT_VALUE)
            break;
    }
    if (p==NULL) {
        strcatf(resultingString,"void %s",nhead);
    } else {
        /* The new function is already emitted as 'static', so never repeat it here */
        getLocalVariableDeclarationFromLinkName(p->referenceableItem->linkName, declaration, nhead, false, false);
        strcatf(resultingString, "%s", declaration);
    }

    /* function body */
    strcat(resultingString, " {\n");
    ldcla[0] = 0;
    ldclaLen = 0;
    isFirstArgument = true;
    for (ProgramGraphNode *p=program; p!=NULL; p=p->next) {
        if (p->classification == CLASSIFIED_AS_IN_OUT_ARGUMENT
            || p->classification == CLASSIFIED_AS_LOCAL_VAR
            || p->classification == CLASSIFIED_AS_OUT_ARGUMENT
            || p->classification == CLASSIFIED_AS_RESULT_VALUE
            || (p->referenceableItem->storage == StorageExtern
                && p->reference->usage == UsageDeclared)
        ) {
            getLocalVariableNameFromLinkName(p->referenceableItem->linkName, name);
            getLocalVarStringFromLinkName(p->referenceableItem->linkName, name, declarator, declaration, "", true,
                                          p->classification != CLASSIFIED_AS_IN_OUT_ARGUMENT);
            if (strcmp(ldcla,declarator)==0) {
                strcatf(resultingString, ",%s",declaration+ldclaLen);
            } else {
                strcpy(ldcla,declarator); ldclaLen=strlen(ldcla);
                if (isFirstArgument)
                    strcatf(resultingString, "\t%s",declaration);
                else
                    strcatf(resultingString, ";\n\t%s",declaration);
            }
            if (p->classification == CLASSIFIED_AS_IN_OUT_ARGUMENT) {
                strcatf(resultingString, " = %s%s", EXTRACT_OUTPUT_PARAM_PREFIX, name);
            }
            isFirstArgument = false;
        }
    }
    if (!isFirstArgument)
        strcat(resultingString, ";\n");
    assert(strlen(resultingString)<EXTRACT_GEN_BUFFER_SIZE-1);
    ppcGenRecord(PPC_STRING_VALUE, resultingString);
}

static void generateNewFunctionTail(ProgramGraphNode *program) {
    char name[TMP_STRING_SIZE];
    char resultingString[EXTRACT_GEN_BUFFER_SIZE+1] = "";

    for (ProgramGraphNode *p=program; p!=NULL; p=p->next) {
        if (p->classification == CLASSIFIED_AS_IN_OUT_ARGUMENT
            ||  p->classification == CLASSIFIED_AS_OUT_ARGUMENT
            ||  p->classification == CLASSIFIED_AS_LOCAL_OUT_ARGUMENT
        ) {
            getLocalVariableNameFromLinkName(p->referenceableItem->linkName, name);
            strcatf(resultingString, "\t%s%s = %s;\n", EXTRACT_OUTPUT_PARAM_PREFIX,
                    name, name);
        }
    }
    for (ProgramGraphNode *p=program; p!=NULL; p=p->next) {
        if (p->classification == CLASSIFIED_AS_RESULT_VALUE
            || p->classification == CLASSIFIED_AS_IN_RESULT_VALUE
            || p->classification == CLASSIFIED_AS_LOCAL_RESULT_VALUE
        ) {
            getLocalVariableNameFromLinkName(p->referenceableItem->linkName, name);
            strcatf(resultingString, "\n\treturn %s;\n", name);
        }
    }
    strcat(resultingString, "}\n\n");
    assert(strlen(resultingString)<EXTRACT_GEN_BUFFER_SIZE-1);
    ppcGenRecord(PPC_STRING_VALUE, resultingString);
}


/* ******************************************************************* */

static bool programStructureMismatch() {
    return extraction.cxMemoryIndexAtFunctionBegin > extraction.cxMemoryIndexAtBlockBegin
        || extraction.cxMemoryIndexAtBlockBegin > extraction.cxMemoryIndexAtBlockEnd
        || extraction.cxMemoryIndexAtBlockEnd > extraction.cxMemoryIndexAtFunctionEnd
        || extraction.blockAtBegin != extraction.blockAtEnd;
}

static void generateNewVariableAccess(char *extractionName) {
    ppcGenRecord(PPC_STRING_VALUE, extractionName);
}

static void generateNewVariableDeclaration(char *extractionName) {
    char resultingString[EXTRACT_GEN_BUFFER_SIZE+1] = "";
    /* TODO: How do we generate the correct type? This must already be done when extracting function? */
    sprintf(resultingString, "int %s = ", extractionName);
    ppcGenRecord(PPC_STRING_VALUE, resultingString);
}

static void generateNewVariableTail(void) {
    ppcGenRecord(PPC_STRING_VALUE, ";");
}

static void generateLineNumber(int lineNumber) {
    ppcValueRecord(PPC_INT_VALUE, lineNumber, "");
}

/* The line after the previous definition, unless that ended on the line where this
 * function begins, as when a macro expands to several definitions on one line */
static unsigned extractionInsertionPosition(void) {
    if (parsedInfo.functionNameLine > 0
        && extraction.functionBeginPosition > (unsigned)parsedInfo.functionNameLine) {
        return extraction.previousFunctionBeginPosition;
    }
    return extraction.functionBeginPosition;
}

/* The link name of a local is " storage!type!declarator!name!declarator suffix" */
static bool isArray(char *linkName) {
    char *suffix = linkName;
    for (int i = 0; i < 4; i++) {
        suffix = strchr(suffix, LINK_NAME_SEPARATOR);
        if (suffix == NULL)
            return false;
        suffix++;
    }
    return *suffix == '[';
}

/* A C function can't return an array, and the array would be local to it */
static bool refuseToReturnAnArray(ProgramGraphNode *program) {
    for (ProgramGraphNode *p=program; p!=NULL; p=p->next) {
        if (p->classification == CLASSIFIED_AS_LOCAL_RESULT_VALUE
            && isArray(p->referenceableItem->linkName)) {
            char name[TMP_STRING_SIZE];
            char message[TMP_STRING_SIZE+100];
            getLocalVariableNameFromLinkName(p->referenceableItem->linkName, name);
            sprintf(message, "'%s' is an array, so it can't be returned. Declare it before the region.",
                    name);
            errorMessage(ERR_ST, message);
            return true;
        }
    }
    return false;
}

/* Needs no program graph: the region is an expression, so its markers
 * are a syntax error and the graph can miss what recovery skipped. */
static void makeVariableExtraction(void) {
    char *extractionName = "newVariable_";

    ppcBeginWithStringAttribute(PPC_EXTRACTION_DIALOG, PPCA_TYPE, extractionName);
    generateNewVariableAccess(extractionName);
    generateNewVariableDeclaration(extractionName);
    generateNewVariableTail();
    generateLineNumber(extraction.blockBeginLine);
    ppcEnd(PPC_EXTRACTION_DIALOG);
}

static void makeExtraction(void) {
    ProgramGraphNode *program;

    if (programStructureMismatch()) {
        errorMessage(ERR_ST, "Region / program structure mismatch");
        return;
    }

    if (parsingConfig.extractMode == EXTRACT_VARIABLE) {
        makeVariableExtraction();
        return;
    }

    log_trace("!cxMemories: funBegin, blockBegin, blockEnd, funEnd: %x, %x, %x, %x",
              extraction.cxMemoryIndexAtFunctionBegin,
              extraction.cxMemoryIndexAtBlockBegin,
              extraction.cxMemoryIndexAtBlockEnd, extraction.cxMemoryIndexAtFunctionEnd);
    assert(extraction.cxMemoryIndexAtFunctionBegin);
    assert(extraction.cxMemoryIndexAtBlockBegin);
    assert(extraction.cxMemoryIndexAtBlockEnd);
    assert(extraction.cxMemoryIndexAtFunctionEnd);

    program = makeProgramGraph();
    setInOutBlockFields(program);
    spliceImplicitShadowsIntoGraph(&program);
    dumpProgramToLog(program);

    if (parsingConfig.extractMode!=EXTRACT_MACRO && areThereJumpsInOrOutOfBlock(program)) {
        errorMessage(ERR_ST, "There are jumps in or out of region");
        return;
    }
    classifyLocalVariables(program);
    reclassifyInOutVariables(program);
    if (parsingConfig.extractMode == EXTRACT_FUNCTION && refuseToReturnAnArray(program))
        return;

    char *extractionName;
    if (parsingConfig.extractMode==EXTRACT_MACRO) {
        extractionName = "NEW_MACRO_";
    } else
        extractionName = "newFunction_";

    ppcBeginWithStringAttribute(PPC_EXTRACTION_DIALOG, PPCA_TYPE, extractionName);

    if (parsingConfig.extractMode==EXTRACT_MACRO) {
        generateNewMacroCall(program, extractionName);
        generateNewMacroHead(program, extractionName);
        generateNewMacroTail();
        generateLineNumber(extractionInsertionPosition());
    } else {
        generateNewFunctionCall(program, extractionName);
        generateNewFunctionHead(program, extractionName);
        generateNewFunctionTail(program);
        generateLineNumber(extractionInsertionPosition());
    }

    ppcEnd(PPC_EXTRACTION_DIALOG);
}


void actionsBeforeAfterExternalDefinition(void) {
    if (extraction.cxMemoryIndexAtBlockEnd != 0
        // you have to check for matching class method
        // i.e. for case 'void mmm() { //blockbeg; ...; //blockend; class X { mmm(){}!!}; }'
        && extraction.cxMemoryIndexAtFunctionBegin != 0
        && extraction.cxMemoryIndexAtFunctionBegin <= extraction.cxMemoryIndexAtBlockBegin
        // is it an extraction action ?
        && parsingConfig.purpose == PARSE_TO_EXTRACT && (!extraction.extractProcessedFlag)) {
        // O.K. make extraction
        extraction.cxMemoryIndexAtFunctionEnd = cxMemory.index;
        makeExtraction();
        extraction.extractProcessedFlag = true;
        /* here should be a longjmp to stop file processing !!!! */
        /* No, all this extraction should be after parsing ! */
    }
    extraction.cxMemoryIndexAtFunctionBegin = cxMemory.index;

    int currentLine;
    if (includeStack.pointer > 0) {
        currentLine = includeStack.stack[0].lineNumber;
    } else {
        currentLine = currentFile.lineNumber;
    }

    static int previousBefLineNumber = -1;
    if (currentLine != previousBefLineNumber) {
        extraction.previousFunctionBeginPosition = extraction.functionBeginPosition;
        extraction.functionBeginPosition = currentLine + 1;
    }
    previousBefLineNumber = currentLine;
}


void extractActionOnBlockMarker(void) {
    if (extraction.cxMemoryIndexAtBlockBegin == 0) {
        extraction.cxMemoryIndexAtBlockBegin = cxMemory.index;
        extraction.blockAtBegin = currentBlock->outerBlock;
        extraction.blockBeginLine = currentFile.lineNumber;
    } else {
        assert(extraction.cxMemoryIndexAtBlockEnd == 0);
        extraction.cxMemoryIndexAtBlockEnd = cxMemory.index;
        extraction.blockAtEnd = currentBlock->outerBlock;
    }
    Position pos = makePosition(currentFile.characterBuffer.fileNumber, 0, 0);
    addTrivialCxReference("Block", TypeBlockMarker, StorageDefault, pos, UsageUsed);
}

void deleteContinueBreakSymbol(Symbol *symbol) {
    if (parsingConfig.purpose == PARSE_TO_EXTRACT)
        deleteSymDef(symbol);
}
