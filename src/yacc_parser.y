/*
  Our yacc does not support %expect, but this should be it for the Yacc grammar

  %expect 24
  %expect-rr 34

  ../../../byacc-1.9/yacc: 24 shift/reduce conflicts, 34 reduce/reduce conflicts.

  NOTE: Don't edit the C-rules in this file, they are overwritten by
  Makefile magic that extracts the rules from the C parser and inserts
  them at the marker below.

*/
%{

#define yacc_yylex yylex

#include "yacc_parser.h"

#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "ast.h"
#include "commons.h"
#include "complete.h"
#include "counters.h"
#include "cxref.h"
#include "extract.h"
#include "filetable.h"
#include "globals.h"
#include "list.h"
#include "log.h"
#include "parsing.h"
#include "semact.h"
#include "stackmemory.h"
#include "symbol.h"
#include "yylex.h"


#ifndef YYDEBUG
#define YYDEBUG 0
#endif
#define yacc_yyerror styyerror
#define yyErrorRecovery styyErrorRecovery


static Symbol *l_yaccUnion = NULL;
static Symbol *l_currentType = NULL;

static void addRuleLocalVariable(Id *name, int order);
static void addYaccSymbolReference(Id *name, int usage);

%}

/* Token definitions *must* be the same in all parsers. The following
   is a marker, it must be the same as in the Makefile check */
/* START OF COMMON TOKEN DEFINITIONS */

/* ************************* SPECIALS ****************************** */

%token TYPE_NAME

/* ************************* OPERATORS ****************************** */
/* common */
%token INC_OP DEC_OP LEFT_OP RIGHT_OP LE_OP GE_OP EQ_OP NE_OP
%token AND_OP OR_OP MUL_ASSIGN DIV_ASSIGN MOD_ASSIGN ADD_ASSIGN
%token SUB_ASSIGN LEFT_ASSIGN RIGHT_ASSIGN AND_ASSIGN
%token XOR_ASSIGN OR_ASSIGN

/* c-only */
%token PTR_OP ELLIPSIS

/* ************************** KEYWORDS ******************************** */

%token STATIC BREAK CASE CHAR CONST CONTINUE DEFAULT DO DOUBLE ELSE
%token FLOAT FOR GOTO IF INT LONG RETURN SHORT SWITCH VOID VOLATILE WHILE

/* c-special */
%token TYPEDEF EXTERN AUTO REGISTER SIGNED UNSIGNED STRUCT UNION ENUM
%token SIZEOF RESTRICT _ATOMIC _BOOL _THREADLOCAL _NORETURN _STATIC_ASSERT
%token INLINE ASM_KEYWORD TYPEOF
/* hmm */
%token ANONYMOUS_MODIFIER

%token TRUE_LITERAL FALSE_LITERAL NULL_LITERAL

/* gcc specials */
%token LABEL

/* ******************** COMPLETION SPECIAL TOKENS ******************** */

%token COMPLETE_FOR_STATEMENT1 COMPLETE_FOR_STATEMENT2

/* c-only */
%token COMPLETE_TYPE_NAME
%token COMPLETE_STRUCT_NAME COMPLETE_STRUCT_MEMBER_NAME COMPLETE_UP_FUN_PROFILE
%token COMPLETE_ENUM_NAME COMPLETE_LABEL_NAME COMPLETE_OTHER_NAME

/* yacc-special */
%token COMPLETE_YACC_LEXEM_NAME

/* ************************** CPP-TOKENS ****************************** */
/* c-only */
%token CPP_TOKENS_START
%token CPP_INCLUDE CPP_INCLUDE_NEXT CPP_DEFINE CPP_IFDEF CPP_IFNDEF CPP_IF CPP_ELSE CPP_ENDIF
%token CPP_ELIF CPP_UNDEF
%token CPP_PRAGMA CPP_LINE
%token CPP_DEFINE0       /* macro with no argument */
%token CPP_TOKENS_END

%token CPP_COLLATION     /* ## in macro body */
%token CPP_DEFINED_OP    /* defined(xxx) in #if */
%token CPP_HAS_INCLUDE_OP /* __has_include(xxx) in #if */
%token CPP_HAS_INCLUDE_NEXT_OP /* __has_include_next(xxx) in #if */

/* ******************************************************************** */
/* special token signaling end of input */
%token EOI_TOKEN

/* ******************************************************************** */
%token OL_MARKER_TOKEN OL_MARKER_TOKEN1 OL_MARKER_TOKEN2

/* ******************************************************************** */
%token TMP_TOKEN1 TMP_TOKEN2

/* ************************ MULTI TOKENS START ************************ */
%token MULTI_TOKENS_START

/* commons */
%token IDENTIFIER CONSTANT LONG_CONSTANT
%token FLOAT_CONSTANT DOUBLE_CONSTANT
%token STRING_LITERAL CHAR_LITERAL
%token LINE_TOKEN
%token IDENT_TO_COMPLETE        /* identifier under cursor */

/* c-only */
%token CPP_MACRO_ARGUMENT IDENT_NO_CPP_EXPAND

/* ******************************************************************
 * LAST_TOKEN is to dimension the lexemEnum arrays, should always be
 * the last token, duh! If not, there is a token that is not explicitly
 * declared above. */

%token LAST_TOKEN

/* END OF COMMON TOKEN DEFINITIONS */
/* Token definitions *must* be the same in all parsers. The above
   is a marker, it must be the same as in the Makefile check */

%union {
#include "yystype.h"
}

%type <ast_id> IDENTIFIER identifier struct_identifier enum_identifier
%type <ast_id> field_identifier STRUCT UNION struct_or_union
%type <ast_id> user_defined_type TYPE_NAME lexem
%type <ast_id> designator, designator_list
%type <ast_idList> designation_opt, initializer, initializer_list, eq_initializer_opt
%type <ast_integer> assignment_operator
%type <ast_integer> pointer CONSTANT rule_body _ncounter_ _nlabel_ _ngoto_ _nfork_
%type <ast_unsigned> storage_class_specifier type_specifier1
%type <ast_unsigned> type_modality_specifier Save_index
%type <ast_symbol> init_declarator declarator declarator2 struct_declarator
%type <ast_symbol> type_specifier_list type_mod_specifier_list
%type <ast_symbol> type_specifier_list0
%type <ast_symbol> top_init_declarations
%type <ast_symbol> declaration_specifiers init_declarations
%type <ast_symbol> declaration_modality_specifiers declaration_specifiers0
%type <ast_symbol> enumerator parameter_declaration
%type <ast_symbol> function_head_declaration function_definition_head
%type <ast_symbol> struct_declaration_list struct_declaration
%type <ast_symbol> struct_declarator_list
%type <ast_symbolList> enumerator_list enumerator_list_comma
%type <ast_symbol> fun_arg_init_declarations fun_arg_declaration
%type <ast_symbolPositionListPair> parameter_list parameter_type_list
%type <ast_symbolPositionListPair> parameter_identifier_list identifier_list
%type <ast_positionList> argument_expr_list argument_expr_list_opt

%type <ast_typeModifiers> type_specifier2
%type <ast_typeModifiers> struct_or_union_specifier struct_or_union_define_specifier
%type <ast_typeModifiers> enum_specifier enum_define_specifier
%type <ast_typeModifiers> type_name abstract_declarator abstract_declarator2

%type <ast_expressionType> primary_expr postfix_expr unary_expr cast_expr compound_literal
%type <ast_expressionType> multiplicative_expr additive_expr shift_expr
%type <ast_expressionType> relational_expr equality_expr and_expr exclusive_or_expr
%type <ast_expressionType> inclusive_or_expr logical_and_expr logical_or_expr
%type <ast_expressionType> conditional_expr assignment_expr expr maybe_expr maybe_second_or_third_expression_in_for

%type <ast_position> STRING_LITERAL '(' ',' ')' '{' '}' ';' compound_statement

/* *************************************************************** */
/* *************************************************************** */

%start yaccfile
%%

yaccfile
    : Start_file_scope {
            // initialize locals
            l_yaccUnion = NULL;
            l_currentType = NULL;
        }
        before_rules '%' '%' rules '%' '%' file
    ;

/* The %type declarations live for the whole file, so a frame has to stay
   open across it. It is not a nesting level, so it must not make everything
   the file declares look local. */
Start_file_scope:   { beginFileScopeBlock(); }
    ;

before_rules
    : before_rules_item
    | before_rules before_rules_item
    ;

before_rules_item
    :
/*
        anytoken_not_yacc

        NOTE: '$<typeModifiers>$' indicates an explict type for the symbol value,
        used here since it is in referring to embedded actions.
*/
        any_token
    |   '%' UNION {
            $<typeModifier>$ = createNewAnonymousStructOrUnion($2.data);
        }
        '{' struct_declaration_list '}' {
            specializeStructOrUnionDef($<typeModifier>3->typeSymbol, $5.data);
            l_yaccUnion = $<typeModifier>3->typeSymbol;
        }
    |   '%' IDENTIFIER token_seq_opt    {
        }
    |   '%' IDENTIFIER '<' IDENTIFIER '>' {
            Symbol   *res;
            int rr;
            l_currentType = NULL;
            if (l_yaccUnion!=NULL) {
                rr = findStructureMember(l_yaccUnion, $4.data->name, &res);
                if (rr == RESULT_OK) {
                    l_currentType = res;
                }
            }
        } symbol_to_type_seq
    |   '%' '{' file '%' '}'
    |   error
    ;

symbol_to_type_seq
    :
    |   symbol_to_type_seq IDENTIFIER   {
            Symbol *ss;

            ss = newSymbol($2.data->name, $2.data->position);
            ss->storage = StorageAuto;

            addYaccSymbolReference($2.data,UsageDeclared);
            if (l_currentType!=NULL) {
                addNewDeclaration(symbolTable, l_currentType, ss, NULL, StorageAuto);
            }
        }
    ;

token_seq_opt
    :
    |   token_seq
    ;

token_seq
    :   IDENTIFIER              {
            addYaccSymbolReference($1.data, UsageDeclared);
        }
    |   token_seq IDENTIFIER    {
            addYaccSymbolReference($2.data, UsageDeclared);
        }
    ;

rules
    :    Start_block IDENTIFIER ':'                          {
            addYaccSymbolReference($2.data, UsageDefined);
            addRuleLocalVariable($2.data, 0);
        }
        rule_bodies End_block ';'
    |   rules Start_block IDENTIFIER ':'                    {
            addYaccSymbolReference($3.data, UsageDefined);
            addRuleLocalVariable($3.data, 0);
        }
        rule_bodies End_block ';'
    | COMPLETE_YACC_LEXEM_NAME             { assert(0); /* token never used */ }
    | rules COMPLETE_YACC_LEXEM_NAME       { assert(0); /* token never used */ }
    ;

rule_bodies
    :   rule_body_opt
    |   rule_bodies '|' rule_body_opt
    |   error
    ;

rule_body_opt
    :
    |   Start_block rule_body End_block
    ;

rule_body
    : lexem                   {
            if ($1.data != NULL) {
                addYaccSymbolReference($1.data, UsageUsed);
                addRuleLocalVariable($1.data, 1);
            }
            $$.data = 2;
        }
    |   compound_statement      {
            $$.data = 2;
        }
    |   precedence              {
            $$.data = 1;
        }
    |   rule_body lexem         {
            if ($2.data != NULL) {
                addYaccSymbolReference($2.data, UsageUsed);
                addRuleLocalVariable($2.data, $1.data);
            }
            $$.data = $1.data + 1;
        }
    |   rule_body compound_statement        {
            $$.data = $1.data + 1;
        }
    |   rule_body precedence        {
            $$.data = $1.data;
        }
    ;

precedence : '%' IDENTIFIER lexem ;

lexem
    : IDENTIFIER              {
            $$.data = $1.data;
        }
    | CHAR_LITERAL            {
            $$.data = NULL;
        }
    | COMPLETE_YACC_LEXEM_NAME   { assert(0); /* token never used */ }
    ;

any_char_not_perc_par
    :   '!' | '"' | '#' | '$' | '&' | '\'' | '(' | ')' | '*'
    |   '+' | ',' | '-' | '.' | '/' | ':' | ';' | '<' | '=' | '>' | '?'
    |   '@' | '[' | '\\' | ']' | '^' | '`' | '|' | '~'
    ;

anytoken_not_yacc
    :   any_token_not_perc_par
    |   '{'
    |   '}'
    ;

any_token_not_perc_par
    :   any_char_not_perc_par
    |   TYPE_NAME
    |   FLOAT_CONSTANT | DOUBLE_CONSTANT
    |   IDENTIFIER | CONSTANT | LONG_CONSTANT
    |   STRING_LITERAL
    |   CHAR_LITERAL
    | INC_OP | DEC_OP | LEFT_OP | RIGHT_OP | LE_OP | GE_OP | EQ_OP | NE_OP
    | AND_OP | OR_OP | MUL_ASSIGN | DIV_ASSIGN | MOD_ASSIGN | ADD_ASSIGN
    | SUB_ASSIGN | LEFT_ASSIGN | RIGHT_ASSIGN | AND_ASSIGN
    | XOR_ASSIGN | OR_ASSIGN
    | PTR_OP | ELLIPSIS
    | STATIC | BREAK | CASE | CHAR | CONST | CONTINUE | DEFAULT | DO
    | DOUBLE | ELSE | FLOAT | FOR | GOTO | IF | INT | LONG | RETURN | SHORT
    | SWITCH | VOID | VOLATILE | WHILE
    | TYPEDEF | EXTERN | AUTO | REGISTER | SIGNED | UNSIGNED | STRUCT | UNION
    | ENUM | SIZEOF | TYPEOF
    | ANONYMOUS_MODIFIER | TOKEN
    | TRUE_LITERAL | FALSE_LITERAL | NULL_LITERAL
    | ASM_KEYWORD
    ;

any_token
    :   anytoken_not_yacc
    |   '%'
    ;


/* *************************************************************** */
/* *************************************************************** */
/* This is exactly the same as in c_parser.y. It is extracted from */
/* there and inserted here automatically to avoid duplication.     */
/* *************************************************************** */
/* *************************************************************** */
/* Next line is a marker line, don't touch */

/*               NOW FOLLOWS THE COMPLETE C GRAMMAR                */

primary_expr
    : IDENTIFIER            {
        Symbol *symbol = $1.data->symbol;
        if (symbol != NULL && symbol->type == TypeDefault) {
            assert(symbol->storage != StorageTypedef);
            $$.data.typeModifier = symbol->typeModifier;
            $$.data.reference = handleFoundSymbolReference(symbol, $1.data->position, UsageUsed, NO_FILE_NUMBER);
        } else {
            /* implicit function declaration */
            TypeModifier *modifier = newTypeModifier(TypeInt, NULL, NULL);
            $$.data.typeModifier = newFunctionTypeModifier(NULL, NULL, modifier);

            Symbol *newSymbol = newSymbolAsType($1.data->name, $1.data->name, $1.data->position,
                                                $$.data.typeModifier);
            newSymbol->storage = StorageExtern;

            Symbol *definitionSymbol = addNewSymbolDefinition(symbolTable, parsingConfig.fileName, newSymbol,
                                                              StorageExtern, UsageUsed);
            $$.data.reference = handleFoundSymbolReference(definitionSymbol, $1.data->position,
                                                           UsageUsed, NO_FILE_NUMBER);
        }
    }
    | CHAR_LITERAL          { $$.data.typeModifier = newSimpleTypeModifier(TypeInt); $$.data.reference = NULL;}
    | TRUE_LITERAL          { $$.data.typeModifier = newSimpleTypeModifier(TypeBool); $$.data.reference = NULL;}
    | FALSE_LITERAL         { $$.data.typeModifier = newSimpleTypeModifier(TypeBool); $$.data.reference = NULL;}
    | NULL_LITERAL          { $$.data.typeModifier = newSimpleTypeModifier(TypeNull); $$.data.reference = NULL;}
    | CONSTANT              { $$.data.typeModifier = newSimpleTypeModifier(TypeInt); $$.data.reference = NULL;}
    | LONG_CONSTANT         { $$.data.typeModifier = newSimpleTypeModifier(TypeLong); $$.data.reference = NULL;}
    | FLOAT_CONSTANT        { $$.data.typeModifier = newSimpleTypeModifier(TypeFloat); $$.data.reference = NULL;}
    | DOUBLE_CONSTANT       { $$.data.typeModifier = newSimpleTypeModifier(TypeDouble); $$.data.reference = NULL;}
    | string_literals       {
        TypeModifier *modifier;
        modifier = newSimpleTypeModifier(TypeChar);
        $$.data.typeModifier = newPointerTypeModifier(modifier);
        $$.data.reference = NULL;
    }
    | '(' expr ')'          {
        $$.data = $2.data;
    }
    | '(' compound_statement ')'            {       /* GNU's shit */
        $$.data.typeModifier = &errorModifier;
        $$.data.reference = NULL;
    }
    | COMPLETE_OTHER_NAME      { assert(0); /* token never used */ }
    ;

string_literals
    : STRING_LITERAL
    | STRING_LITERAL string_literals
    ;

postfix_expr
    : primary_expr                              {
        $$.data = $1.data;
        $$.data.precedence = PrecedencePostfix;
    }
    | postfix_expr '[' expr ']'                 {
        if ($1.data.typeModifier->type==TypePointer || $1.data.typeModifier->type==TypeArray) $$.data.typeModifier=$1.data.typeModifier->next;
        else if ($3.data.typeModifier->type==TypePointer || $3.data.typeModifier->type==TypeArray) $$.data.typeModifier=$3.data.typeModifier->next;
        else $$.data.typeModifier = &errorModifier;
        $$.data.reference = NULL;
        assert($$.data.typeModifier);
    }
/*
  Replaced by optional arguments in "postfix_expr '(' argument_expr_list_opt ')' ...
    | postfix_expr '(' ')'                      {
        if ($1.d.typeModifier->kind==TypeFunction) {
            $$.d.typeModifier=$1.d.typeModifier->next;
            handleInvocationParamPositions($1.d.reference, &$2.d, NULL, &$3.d, 0);
        } else {
            $$.d.typeModifier = &s_errorModifier;
        }
        $$.d.reference = NULL;
        assert($$.d.typeModifier);
    }
*/
    | postfix_expr
            {
                $<typeModifier>$ = upLevelFunctionCompletionType;
                upLevelFunctionCompletionType = $1.data.typeModifier;
            }
      '(' argument_expr_list_opt ')'    {
        upLevelFunctionCompletionType = $<typeModifier>2;
        parsedInfo.lastCallPosition = $3.data;
        if ($1.data.typeModifier->type==TypeFunction) {
            $$.data.typeModifier=$1.data.typeModifier->next;
            if ($4.data == NULL) {
                handleInvocationParameterPositions($1.data.reference, $3.data, NULL, $5.data, 0);
            } else {
                handleInvocationParameterPositions($1.data.reference, $3.data, $4.data->next, $5.data, 1);
            }
        } else {
            $$.data.typeModifier = &errorModifier;
        }
        $$.data.reference = NULL;
        assert($$.data.typeModifier);
    }
    | postfix_expr {setDirectStructureCompletionType($1.data.typeModifier);} '.' field_identifier        {
        Symbol *rec=NULL;
        $$.data.reference = findStructureFieldFromType($1.data.typeModifier, $4.data, &rec);
        assert(rec);
        $$.data.typeModifier = rec->typeModifier;
        assert($$.data.typeModifier);
    }
    | postfix_expr {setIndirectStructureCompletionType($1.data.typeModifier);} PTR_OP field_identifier   {
        Symbol *rec=NULL;
        $$.data.reference = NULL;
        if ($1.data.typeModifier->type==TypePointer || $1.data.typeModifier->type==TypeArray) {
            $$.data.reference = findStructureFieldFromType($1.data.typeModifier->next, $4.data, &rec);
            assert(rec);
            $$.data.typeModifier = rec->typeModifier;
        } else $$.data.typeModifier = &errorModifier;
        assert($$.data.typeModifier);
    }
    | postfix_expr INC_OP                       {
        $$.data.typeModifier = $1.data.typeModifier;
        setReferenceUsage($1.data.reference, UsageAddrUsed);
    }
    | postfix_expr DEC_OP                       {
        $$.data.typeModifier = $1.data.typeModifier;
        setReferenceUsage($1.data.reference, UsageAddrUsed);
    }
    | compound_literal                          {
        $$.data = $1.data;
        $$.data.precedence = PrecedencePostfix;
    }
    ;

compound_literal                /* Added in C99 */
    : '(' type_name ')' '{' initializer_list optional_comma '}'     {
        IdList *idList;
        for (idList = $5.data; idList != NULL; idList = idList->next) {
            Symbol *rec=NULL;
            (void) findStructureFieldFromType($2.data, &idList->id, &rec);
        }
        $$.data.typeModifier = $2.data;
        $$.data.reference = NULL;
    }
    /* GNU extension: empty compound literal */
    | '(' type_name ')' '{' '}'     {
        $$.data.typeModifier = $2.data;
        $$.data.reference = NULL;
    }
    ;

optional_comma
    :
    | ','
    ;

field_identifier
    : identifier                      { $$.data = $1.data; }
    | COMPLETE_STRUCT_MEMBER_NAME     { assert(0); /* token never used */ }
    ;

argument_expr_list_opt
    :                                           {
        $$.data = NULL;
    }
    |   argument_expr_list          {
            $$.data = newPositionList(NO_POSITION, $1.data);
        }
    ;

argument_expr_list
    : assignment_expr                           {
        $$.data = NULL;
    }
    | argument_expr_list ',' assignment_expr    {
        $$.data = $1.data;
        appendPositionToList(&$$.data, $2.data);
    }
    | COMPLETE_UP_FUN_PROFILE                          {/* never used */}
    | argument_expr_list ',' COMPLETE_UP_FUN_PROFILE   {/* never used */}
    ;

unary_expr
    : postfix_expr                  { $$.data = $1.data; }
    | INC_OP unary_expr             {
        $$.data.typeModifier = $2.data.typeModifier;
        setReferenceUsage($2.data.reference, UsageAddrUsed);
        $$.data.precedence = PrecedenceUnary;
    }
    | DEC_OP unary_expr             {
        $$.data.typeModifier = $2.data.typeModifier;
        setReferenceUsage($2.data.reference, UsageAddrUsed);
        $$.data.precedence = PrecedenceUnary;
    }
    | unary_operator cast_expr      {
        $$.data.typeModifier = $2.data.typeModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceUnary;
    }
    | '&' cast_expr                 {
        $$.data.typeModifier = newPointerTypeModifier($2.data.typeModifier);
        setReferenceUsage($2.data.reference, UsageAddrUsed);
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceUnary;
    }
    | '*' cast_expr                 {
        if ($2.data.typeModifier->type==TypePointer || $2.data.typeModifier->type==TypeArray) $$.data.typeModifier=$2.data.typeModifier->next;
        else $$.data.typeModifier = &errorModifier;
        assert($$.data.typeModifier);
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceUnary;
    }
    | SIZEOF unary_expr             {
        $$.data.typeModifier = newSimpleTypeModifier(TypeInt);
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceUnary;
    }
    | SIZEOF '(' type_name ')'      {
        $$.data.typeModifier = newSimpleTypeModifier(TypeInt);
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceUnary;
    }
    /* yet another GCC ext. */
    | AND_OP identifier     {
        labelReference($2.data, UsageLvalUsed);
        $$.data.precedence = PrecedenceUnary;
    }
    ;

unary_operator
    : '+'
    | '-'
    | '~'
    | '!'
    ;

cast_expr
    : unary_expr                        { $$.data = $1.data; }
    | '(' type_name ')' cast_expr       {
        $$.data.typeModifier = $2.data;
        $$.data.reference = $4.data.reference;
        $$.data.precedence = PrecedenceCast;
    }
    ;

multiplicative_expr
    : cast_expr                         { $$.data = $1.data; }
    | multiplicative_expr '*' cast_expr {
        $$.data.typeModifier = &defaultIntModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceMultiplicative;
    }
    | multiplicative_expr '/' cast_expr {
        $$.data.typeModifier = &defaultIntModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceMultiplicative;
    }
    | multiplicative_expr '%' cast_expr {
        $$.data.typeModifier = &defaultIntModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceMultiplicative;
    }
    ;

additive_expr
    : multiplicative_expr                       { $$.data = $1.data; }
    | additive_expr '+' multiplicative_expr     {
        if ($3.data.typeModifier->type==TypePointer || $3.data.typeModifier->type==TypeArray) $$.data.typeModifier = $3.data.typeModifier;
        else $$.data.typeModifier = $1.data.typeModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceAdditive;
    }
    | additive_expr '-' multiplicative_expr     {
        if ($3.data.typeModifier->type==TypePointer || $3.data.typeModifier->type==TypeArray) $$.data.typeModifier = $3.data.typeModifier;
        else $$.data.typeModifier = $1.data.typeModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceAdditive;
    }
    ;

shift_expr
    : additive_expr                             { $$.data = $1.data; }
    | shift_expr LEFT_OP additive_expr          {
        $$.data.typeModifier = &defaultIntModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceShift;
    }
    | shift_expr RIGHT_OP additive_expr         {
        $$.data.typeModifier = &defaultIntModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceShift;
    }
    ;

relational_expr
    : shift_expr                                { $$.data = $1.data; }
    | relational_expr '<' shift_expr            {
        $$.data.typeModifier = &defaultIntModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceRelational;
    }
    | relational_expr '>' shift_expr            {
        $$.data.typeModifier = &defaultIntModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceRelational;
    }
    | relational_expr LE_OP shift_expr          {
        $$.data.typeModifier = &defaultIntModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceRelational;
    }
    | relational_expr GE_OP shift_expr          {
        $$.data.typeModifier = &defaultIntModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceRelational;
    }
    ;

equality_expr
    : relational_expr                           { $$.data = $1.data; }
    | equality_expr EQ_OP relational_expr       {
        $$.data.typeModifier = &defaultIntModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceEquality;
    }
    | equality_expr NE_OP relational_expr       {
        $$.data.typeModifier = &defaultIntModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceEquality;
    }
    ;

and_expr
    : equality_expr                             { $$.data = $1.data; }
    | and_expr '&' equality_expr                {
        $$.data.typeModifier = &defaultIntModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceAnd;
    }
    ;

exclusive_or_expr
    : and_expr                                  { $$.data = $1.data; }
    | exclusive_or_expr '^' and_expr            {
        $$.data.typeModifier = &defaultIntModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceExclusiveOr;
    }
    ;

inclusive_or_expr
    : exclusive_or_expr                         { $$.data = $1.data; }
    | inclusive_or_expr '|' exclusive_or_expr   {
        $$.data.typeModifier = &defaultIntModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceInclusiveOr;
    }
    ;

logical_and_expr
    : inclusive_or_expr                         { $$.data = $1.data; }
    | logical_and_expr AND_OP inclusive_or_expr {
        $$.data.typeModifier = &defaultIntModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceLogicalAnd;
    }
    ;

logical_or_expr
    : logical_and_expr                          { $$.data = $1.data; }
    | logical_or_expr OR_OP logical_and_expr    {
        $$.data.typeModifier = &defaultIntModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceLogicalOr;
    }
    ;

conditional_expr
    : logical_or_expr                                           { $$.data = $1.data; }
    | logical_or_expr '?' logical_or_expr ':' conditional_expr  {
        $$.data.typeModifier = $3.data.typeModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceConditional;
    }
    /* GNU Conditional operator (a?:b meaning if a then a else b) */
    | logical_or_expr '?' ':' conditional_expr  {
        $$.data.typeModifier = $4.data.typeModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceConditional;
    }
    ;

assignment_expr
    : conditional_expr                                  { $$.data = $1.data; }
    | unary_expr assignment_operator assignment_expr    {
        if ($1.data.reference != NULL && parsingConfig.purpose == PARSE_TO_EXTRACT) {
            Reference *r = duplicateReferenceInCxMemory($1.data.reference);
            $1.data.reference->usage = UsageNone;
            if ($2.data == '=') {
                setReferenceUsage(r, UsageLvalUsed);
            } else {
                setReferenceUsage(r, UsageAddrUsed);
            }
        } else {
            if ($2.data == '=') {
                setReferenceUsage($1.data.reference, UsageLvalUsed);
            } else {
                setReferenceUsage($1.data.reference, UsageAddrUsed);
            }
        }
        $$.data = $1.data;    /* $$.d.r will be used for FOR completions ! */
        $$.data.precedence = PrecedenceAssignment;
    }
    ;

assignment_operator
    : '='                   {$$.data = '=';}
    | MUL_ASSIGN            {$$.data = MUL_ASSIGN;}
    | DIV_ASSIGN            {$$.data = DIV_ASSIGN;}
    | MOD_ASSIGN            {$$.data = MOD_ASSIGN;}
    | ADD_ASSIGN            {$$.data = ADD_ASSIGN;}
    | SUB_ASSIGN            {$$.data = SUB_ASSIGN;}
    | LEFT_ASSIGN           {$$.data = LEFT_ASSIGN;}
    | RIGHT_ASSIGN          {$$.data = RIGHT_ASSIGN;}
    | AND_ASSIGN            {$$.data = AND_ASSIGN;}
    | XOR_ASSIGN            {$$.data = XOR_ASSIGN;}
    | OR_ASSIGN             {$$.data = OR_ASSIGN;}
    ;

expr
    : assignment_expr                           { $$.data = $1.data; }
    | expr ',' assignment_expr                  {
        $$.data.typeModifier = $3.data.typeModifier;
        $$.data.reference = NULL;
        $$.data.precedence = PrecedenceComma;
    }
    ;

constant_expr
    : conditional_expr
    ;

declaration
    : declaration_specifiers ';'
    | init_declarations ';' {
        if (parsingConfig.purpose == PARSE_TO_GET_DECLARATION
            && positionIsBetween(parsingConfig.positionOfSelectedReference, $1.begin, $2.end)) {
            parsingResult.declaration = (DeclarationResult){
                .found = true,
                .begin = $1.begin,
                .end = $2.begin,
                .initializer = parsedInfo.initializerBegin,
                .declaratorCount = parsedInfo.declaratorCount,
                .initializerPrecedence = parsedInfo.initializerPrecedence,
                .initializerIsBraces = parsedInfo.initializerIsBraces,
                .initializerHasCall = positionIsBetween(parsedInfo.lastCallPosition,
                                                        parsedInfo.initializerBegin, $2.begin)
            };
        }
    }
    | static_assert_declaration ';'
    | error
        {
        }
    ;

static_assert_declaration
    : _STATIC_ASSERT '(' constant_expr ',' STRING_LITERAL ')'
    | _STATIC_ASSERT '(' constant_expr ')'
    ;

init_declarations
    : declaration_specifiers init_declarator eq_initializer_opt {
        $$.data = $1.data;
        addNewDeclaration(symbolTable, $1.data, $2.data, $3.data, StorageAuto);
        parsedInfo.declaratorCount = 1;
        parsedInfo.initializerBegin = $3.begin;
    }
    | init_declarations ',' init_declarator eq_initializer_opt  {
        $$.data = $1.data;
        addNewDeclaration(symbolTable, $1.data, $3.data, $4.data, StorageAuto);
        parsedInfo.declaratorCount++;
    }
    | error                                             {
        /* $$.d = &s_errorSymbol; */
        $$.data = typeSpecifier2(&errorModifier);
    }
    ;

declaration_specifiers
    : declaration_modality_specifiers
    | declaration_specifiers0
    ;

user_defined_type
    : TYPE_NAME                                             {
        int usage;
        $$.data = $1.data;
        assert($1.data);
        assert($1.data->symbol);
        if (nestingLevel() == 0)
            usage = USAGE_TOP_LEVEL_USED;
        else
            usage = UsageUsed;
        handleFoundSymbolReference($1.data->symbol, $1.data->position,usage,NO_FILE_NUMBER);
    }
    ;

declaration_specifiers0
    : user_defined_type                                     {
        assert($1.data);
        assert($1.data->symbol);
        $$.data = typeSpecifier2($1.data->symbol->typeModifier);
    }
    | type_specifier1                                       {
        $$.data  = typeSpecifier1($1.data);
    }
    | type_specifier2                                       {
        $$.data  = typeSpecifier2($1.data);
    }
    | declaration_modality_specifiers  user_defined_type    {
        assert($2.data);
        assert($2.data->symbol);
        $$.data = $1.data;
        declTypeSpecifier2($1.data,$2.data->symbol->typeModifier);
    }
    | declaration_modality_specifiers type_specifier1       {
        $$.data = $1.data;
        declTypeSpecifier1($1.data,$2.data);
    }
    | declaration_modality_specifiers type_specifier2       {
        $$.data = $1.data;
        declTypeSpecifier2($1.data,$2.data);
    }
    | declaration_specifiers0 type_modality_specifier       {
        $$.data = $1.data;
        $$.data->qualifiers |= $2.data;
    }
    | declaration_specifiers0 type_specifier1               {
        $$.data = $1.data;
        declTypeSpecifier1($1.data,$2.data);
    }
    | declaration_specifiers0 type_specifier2               {
        $$.data = $1.data;
        declTypeSpecifier2($1.data,$2.data);
    }
    | declaration_specifiers0 storage_class_specifier       {
        $$.data = $1.data;
        $$.data->storage = $2.data;
    }
    | declaration_specifiers0 function_specifier            {
        $$.data = $1.data;
    }
    | COMPLETE_TYPE_NAME                                       {
        assert(0);
    }
    | declaration_modality_specifiers COMPLETE_TYPE_NAME       {
        assert(0); /* token never used */
    }
    ;

declaration_modality_specifiers
    : storage_class_specifier                               {
        $$.data  = typeSpecifier1(TypeDefault);
        $$.data->storage = $1.data;
    }
    | declaration_modality_specifiers storage_class_specifier       {
        $$.data = $1.data;
        $$.data->storage = $2.data;
    }
    | type_modality_specifier                               {
        $$.data  = typeSpecifier1(TypeDefault);
        $$.data->qualifiers = $1.data;
    }
    | declaration_modality_specifiers type_modality_specifier       {
        $1.data->qualifiers |= $2.data;
    }
    | function_specifier                                    {
        $$.data = typeSpecifier1(TypeDefault);
    }
    | declaration_modality_specifiers function_specifier            {
        $$.data = $1.data;
    }
    ;


/* a gcc extension ? */
asm_opt
    :
    |   ASM_KEYWORD '(' string_literals ')'
    ;

eq_initializer_opt
    :                   {
        $$.data = NULL;
        $$.begin = NO_POSITION;
    }
    | '=' initializer   {
        $$.data = $2.data;
    }
    ;

init_declarator
    : declarator asm_opt                          { $$.data = $1.data; }
    ;

storage_class_specifier
    : TYPEDEF       { $$.data = StorageTypedef; }
    | EXTERN        { $$.data = StorageExtern; }
    | STATIC        { $$.data = StorageStatic; }
    | _THREADLOCAL  { $$.data = StorageThreadLocal; }
    | AUTO          { $$.data = StorageAuto; }
    | REGISTER      { $$.data = StorageAuto; }
    ;

type_modality_specifier
    : CONST         { $$.data = QualifierConst; }
    | RESTRICT      { $$.data = QualifierNone; }
    | VOLATILE      { $$.data = QualifierNone; }
    | _ATOMIC       { $$.data = QualifierNone; }
    | ANONYMOUS_MODIFIER   { $$.data = QualifierNone; }
    ;

type_modality_specifier_opt
    :
    | type_modality_specifier
    ;

type_specifier1
    : CHAR      { $$.data = TypeChar; }
    | SHORT     { $$.data = TmodShort; }
    | INT       { $$.data = TypeInt; }
    | LONG      { $$.data = TmodLong; }
    | SIGNED    { $$.data = TmodSigned; }
    | UNSIGNED  { $$.data = TmodUnsigned; }
    | FLOAT     { $$.data = TypeFloat; }
    | DOUBLE    { $$.data = TypeDouble; }
    | VOID      { $$.data = TypeVoid; }
    | _BOOL     { $$.data = TypeBool; }
    ;

type_specifier2
    : struct_or_union_specifier     { $$.data = $1.data; }
    | enum_specifier                { $$.data = $1.data; }
    | TYPEOF '(' expr ')'           { $$.data = $3.data.typeModifier; }
    | TYPEOF '(' type_name ')'      { $$.data = $3.data; }
    ;

function_specifier
    : INLINE
    | _NORETURN
    ;

struct_or_union_specifier
    : struct_or_union struct_identifier                             {
        int usage;
        if (nestingLevel() == 0)
            usage = USAGE_TOP_LEVEL_USED;
        else
            usage = UsageUsed;
        $$.data = simpleStructOrUnionSpecifier($1.data, $2.data, usage);
    }
    | struct_or_union_define_specifier '{' struct_declaration_list '}'{
        assert($1.data && $1.data->typeSymbol);
        $$.data = $1.data;
        specializeStructOrUnionDef($$.data->typeSymbol, $3.data);
    }
    | struct_or_union_define_specifier '{' '}'                      {
        $$.data = $1.data;
    }
    ;

struct_or_union_define_specifier
    : struct_or_union struct_identifier                             {
        $$.data = simpleStructOrUnionSpecifier($1.data, $2.data, UsageDefined);
    }
    | struct_or_union                                               {
        $$.data = createNewAnonymousStructOrUnion($1.data);
    }
    ;

struct_identifier
    : identifier               { $$.data = $1.data; }
    | COMPLETE_STRUCT_NAME     { assert(0); /* token never used */ }
    ;

struct_or_union
    : STRUCT        { $$.data = $1.data; }
    | UNION         { $$.data = $1.data; }
    ;

struct_declaration_list
    : struct_declaration                                { $$.data = $1.data; }
    | struct_declaration_list struct_declaration        {
        if ($1.data == &errorSymbol || $1.data->type==TypeError) {
            $$.data = $2.data;
        } else if ($2.data == &errorSymbol || $1.data->type==TypeError)  {
            $$.data = $1.data;
        } else {
            $$.data = $1.data;
            LIST_APPEND(Symbol, $$.data, $2.data);
        }
    }
    ;

struct_declaration
    : type_specifier_list struct_declarator_list ';'     {
        assert($1.data && $2.data);
        for (Symbol *symbol=$2.data; symbol!=NULL; symbol=symbol->next) {
            completeDeclarator($1.data, symbol);
        }
        $$.data = $2.data;
    }
    | static_assert_declaration ';'  {
        /* static_assert in struct - just ignore it */
        $$.data = NULL;
    }
    | error                                             {
        $$.data = newSymbolAsCopyOf(&errorSymbol);
    }
    ;

struct_declarator_list
    : struct_declarator                                 {
        $$.data = $1.data;
        assert($$.data->next == NULL);
    }
    | struct_declarator_list ',' struct_declarator      {
        $$.data = $1.data;
        assert($3.data->next == NULL);
        LIST_APPEND(Symbol, $$.data, $3.data);
    }
    ;

struct_declarator
    : /* gcc extension allow empty field */ {
        $$.data = createEmptyField();
    }
    | ':' constant_expr             {
        $$.data = createEmptyField();
    }
    | declarator                    { $$.data = $1.data; }
    | declarator ':' constant_expr  { $$.data = $1.data; }
    ;

enum_specifier
    : ENUM enum_identifier                                  {
        Usage usage;
        if (nestingLevel() == 0)
            usage = USAGE_TOP_LEVEL_USED;
        else
            usage = UsageUsed;
        $$.data = simpleEnumSpecifier($2.data, usage);
    }
    | enum_define_specifier '{' enumerator_list_comma '}'       {
        assert($1.data && $1.data->type == TypeEnum && $1.data->typeSymbol);
        $$.data = $1.data;
        if ($$.data->typeSymbol->enums==NULL) {
            $$.data->typeSymbol->enums = $3.data;
            addToFrame(setToNull, &($$.data->typeSymbol->enums));
        }
    }
    | ENUM '{' enumerator_list_comma '}'                        {
        $$.data = createNewAnonymousEnum($3.data);
    }
    ;

enum_define_specifier
    : ENUM enum_identifier                                  {
        $$.data = simpleEnumSpecifier($2.data, UsageDefined);
    }
    ;

enum_identifier
    : identifier            { $$.data = $1.data; }
    | COMPLETE_ENUM_NAME    { assert(0); /* token never used */ }
    ;

enumerator_list_comma
    : enumerator_list       { $$.data = $1.data; }
    | enumerator_list ','   { $$.data = $1.data; }
    ;

enumerator_list
    : enumerator                            {
        $$.data = createDefinitionList($1.data);
    }
    | enumerator_list ',' enumerator        {
        $$.data = $1.data;
        LIST_APPEND(SymbolList, $$.data, createDefinitionList($3.data));
    }
    ;

enumerator
    : identifier                            {
        $$.data = createSimpleDefinition(StorageConstant,TypeInt,$1.data);
        addNewSymbolDefinition(symbolTable, parsingConfig.fileName, $$.data, StorageConstant, UsageDefined);
    }
    | identifier '=' constant_expr          {
        $$.data = createSimpleDefinition(StorageConstant,TypeInt,$1.data);
        addNewSymbolDefinition(symbolTable, parsingConfig.fileName, $$.data, StorageConstant, UsageDefined);
    }
    | error                                 {
        $$.data = newSymbolAsCopyOf(&errorSymbol);
    }
    | COMPLETE_OTHER_NAME      { assert(0); /* token never used */ }
    ;

declarator
    : declarator2                                       { $$.data = $1.data; }
    | pointer declarator2                               {
        $$.data = $2.data;
        assert($$.data->npointers == 0);
        $$.data->npointers = $1.data;
    }
    ;

declarator2
    : identifier                                        {
        $$.data = newSymbol($1.data->name, $1.data->position);
    }
    | '(' declarator ')'                                {
        $$.data = $2.data;
        unpackPointers($$.data);
    }
    | declarator2 '[' ']'                               {
        assert($1.data);
        $$.data = $1.data;
        addComposedTypeToSymbol($$.data, TypeArray);
    }
    | declarator2 '[' constant_expr ']'                 {
        assert($1.data);
        $$.data = $1.data;
        addComposedTypeToSymbol($$.data, TypeArray);
    }
    | declarator2 '(' ')'                               {
        TypeModifier *modifier;
        assert($1.data);
        $$.data = $1.data;
        modifier = addComposedTypeToSymbol($$.data, TypeFunction);
        initFunctionTypeModifier(modifier, NULL);
        handleDeclaratorParamPositions($1.data, $2.data, NULL, $3.data, false, false);
    }
    | declarator2 '(' parameter_type_list ')'           {
        TypeModifier *modifier;
        assert($1.data);
        $$.data = $1.data;
        modifier = addComposedTypeToSymbol($$.data, TypeFunction);
        initFunctionTypeModifier(modifier, $3.data.symbol);
        bool isVoid = $3.data.symbol->typeModifier->type == TypeVoid;
        handleDeclaratorParamPositions($1.data, $2.data, $3.data.positionList, $4.data, true, isVoid);
    }
    | declarator2 '(' parameter_identifier_list ')'     {
        TypeModifier *modifier;
        assert($1.data);
        $$.data = $1.data;
        modifier = addComposedTypeToSymbol($$.data, TypeFunction);
        initFunctionTypeModifier(modifier, $3.data.symbol);
        handleDeclaratorParamPositions($1.data, $2.data, $3.data.positionList, $4.data, true, false);
    }
    | COMPLETE_OTHER_NAME      { assert(0); /* token never used */ }
    ;

pointer
    : '*'                                   {
        $$.data = 1;
    }
    | '*' type_mod_specifier_list               {
        $$.data = 1;
    }
    | '*' pointer                           {
        $$.data = $2.data+1;
    }
    | '*' type_mod_specifier_list pointer       {
        $$.data = $3.data+1;
    }
    ;

type_mod_specifier_list
    : type_modality_specifier                                   {
        $$.data  = typeSpecifier1(TypeDefault);
        $$.data->qualifiers = $1.data;
    }
    | type_mod_specifier_list type_modality_specifier           {
        $1.data->qualifiers |= $2.data;
    }
    ;

/*
type_specifier_list
    : type_specifier1                                   {
        $$.d  = typeSpecifier1($1.d);
    }
    | type_specifier2                                   {
        $$.d  = typeSpecifier2($1.d);
    }
    | type_specifier_list type_specifier1               {
        declTypeSpecifier1($1.d, $2.d);
    }
    | type_specifier_list type_specifier2               {
        declTypeSpecifier2($1.d, $2.d);
    }
    ;
*/

type_specifier_list
    : type_mod_specifier_list                       { $$.data = $1.data; }
    | type_specifier_list0                          { $$.data = $1.data; }
    ;

type_specifier_list0
    : user_defined_type                                     {
        assert($1.data);
        assert($1.data->symbol);
        assert($1.data->symbol);
        $$.data = typeSpecifier2($1.data->symbol->typeModifier);
    }
    | type_specifier1                                       {
        $$.data  = typeSpecifier1($1.data);
    }
    | type_specifier2                                       {
        $$.data  = typeSpecifier2($1.data);
    }
    | type_mod_specifier_list user_defined_type             {
        assert($2.data);
        assert($2.data->symbol);
        assert($2.data->symbol);
        $$.data = $1.data;
        declTypeSpecifier2($1.data,$2.data->symbol->typeModifier);
    }
    | type_mod_specifier_list type_specifier1       {
        $$.data = $1.data;
        declTypeSpecifier1($1.data,$2.data);
    }
    | type_mod_specifier_list type_specifier2       {
        $$.data = $1.data;
        declTypeSpecifier2($1.data,$2.data);
    }
    | type_specifier_list0 type_modality_specifier      {
        $$.data = $1.data;
        $$.data->qualifiers |= $2.data;
    }
    | type_specifier_list0 type_specifier1              {
        $$.data = $1.data;
        declTypeSpecifier1($1.data,$2.data);
    }
    | type_specifier_list0 type_specifier2              {
        $$.data = $1.data;
        declTypeSpecifier2($1.data,$2.data);
    }
    | COMPLETE_TYPE_NAME                                       {
        assert(0);
    }
    | type_mod_specifier_list COMPLETE_TYPE_NAME       {
        assert(0); /* token never used */
    }
    ;

parameter_identifier_list
    : identifier_list                            { $$.data = $1.data; }
    | identifier_list ',' ELLIPSIS               {
        Symbol *symbol = newSymbol("", NO_POSITION);
        symbol->type = TypeEllipsis;
        $$.data = $1.data;

        LIST_APPEND(Symbol, $$.data.symbol, symbol);
        appendPositionToList(&$$.data.positionList, $2.data);
    }
    ;

identifier_list
    : IDENTIFIER                                {
        $$.data.symbol = newSymbol($1.data->name, $1.data->position);
        $$.data.positionList = NULL;
    }
    | identifier_list ',' identifier            {
        Symbol *symbol = newSymbol($3.data->name, $3.data->position);
        $$.data = $1.data;
        LIST_APPEND(Symbol, $$.data.symbol, symbol);
        appendPositionToList(&$$.data.positionList, $2.data);
    }
    | COMPLETE_OTHER_NAME      { assert(0); /* token never used */ }
    ;

parameter_type_list
    : parameter_list                             { $$.data = $1.data; }
    | parameter_list ',' ELLIPSIS                {
        Symbol *symbol = newSymbol("", NO_POSITION);
        symbol->type = TypeEllipsis;
        $$.data = $1.data;

        LIST_APPEND(Symbol, $$.data.symbol, symbol);
        appendPositionToList(&$$.data.positionList, $2.data);
    }
    ;

parameter_list
    : parameter_declaration                         {
        $$.data.symbol = $1.data;
        $$.data.positionList = NULL;
    }
    | parameter_list ',' parameter_declaration      {
        $$.data = $1.data;
        LIST_APPEND(Symbol, $1.data.symbol, $3.data);
        appendPositionToList(&$$.data.positionList, $2.data);
    }
    ;


parameter_declaration
    : declaration_specifiers declarator         {
        completeDeclarator($1.data, $2.data);
        $$.data = $2.data;
    }
    | type_name                                 {
        $$.data = newSymbolAsType(NULL, NULL, NO_POSITION, $1.data);
    }
    | error                                     {
        $$.data = newSymbolAsCopyOf(&errorSymbol);
    }
    ;

type_name
    : declaration_specifiers                        {
        $$.data = $1.data->typeModifier;
    }
    | declaration_specifiers abstract_declarator    {
        $$.data = $2.data;
        LIST_APPEND(TypeModifier, $$.data, $1.data->typeModifier);
    }
    ;

abstract_declarator
    : pointer                               {
        $$.data = newPointerTypeModifier(NULL);
        for (int i=1; i<$1.data; i++) appendComposedType(&($$.data), TypePointer);
    }
    | abstract_declarator2                  {
        $$.data = $1.data;
    }
    | pointer abstract_declarator2          {
        $$.data = $2.data;
        for (int i=0; i<$1.data; i++) appendComposedType(&($$.data), TypePointer);
    }
    ;

abstract_declarator2
    : '(' abstract_declarator ')'           {
        $$.data = $2.data;
    }
    | '[' ']'                               {
        $$.data = newArrayTypeModifier();
    }
    | '[' constant_expr ']'                 {
        $$.data = newArrayTypeModifier();
    }
    | abstract_declarator2 '[' ']'          {
        $$.data = $1.data;
        appendComposedType(&($$.data), TypeArray);
    }
    | abstract_declarator2 '[' constant_expr ']'    {
        $$.data = $1.data;
        appendComposedType(&($$.data), TypeArray);
    }
    | '(' ')'                                       {
        $$.data = newFunctionTypeModifier(NULL, NULL, NULL);
    }
    | '(' parameter_type_list ')'                   {
        $$.data = newFunctionTypeModifier($2.data.symbol, NULL, NULL);
    }
    | abstract_declarator2 '(' ')'                  {
        TypeModifier *modifier;
        $$.data = $1.data;
        modifier = appendComposedType(&($$.data), TypeFunction);
        initFunctionTypeModifier(modifier, NULL);
    }
    | abstract_declarator2 '(' parameter_type_list ')'          {
        TypeModifier *modifier;
        $$.data = $1.data;
        modifier = appendComposedType(&($$.data), TypeFunction);
        initFunctionTypeModifier(modifier, NULL);
    }
    ;

initializer
    : assignment_expr       {
        $$.data = NULL;
        parsedInfo.initializerIsBraces = false;
        parsedInfo.initializerPrecedence = $1.data.precedence;
    }
      /* it is enclosed because on linux kernel it overflows memory */
    | '{' initializer_list '}'  {
        $$.data = $2.data;
        parsedInfo.initializerIsBraces = true;
    }
    | '{' initializer_list ',' '}'  {
        $$.data = $2.data;
        parsedInfo.initializerIsBraces = true;
    }
      /* GNU extension: empty initializer */
    | '{' '}'  {
        $$.data = NULL;
        parsedInfo.initializerIsBraces = true;
    }
    | error             {
        $$.data = NULL;
    }
    ;

initializer_list
    : designation_opt Start_block initializer End_block {
        $$.data = $1.data;
    }
    | initializer_list ',' designation_opt Start_block initializer End_block {
        LIST_APPEND(IdList, $1.data, $3.data);
    }
    ;

designation_opt
    :                           {
        $$.data = NULL;
    }
    | designator_list '='       {
        $$.data = stackMemoryAlloc(sizeof(IdList));
        *($$.data) = makeIdList(*$1.data, NULL);
    }
    ;

designator_list
    : designator                    {
        $$.data = $1.data;
    }
    | designator_list designator    {
        LIST_APPEND(Id, $1.data, $2.data);
    }
    ;

designator
    : '[' constant_expr ']'     {
        $$.data = stackMemoryAlloc(sizeof(Id));
        *($$.data) = makeId("", NULL, NO_POSITION);
    }
    | '.' field_identifier    {
        $$.data = stackMemoryAlloc(sizeof(Id));
        *($$.data) = *($2.data);
    }
    ;

statement
    : labeled_statement
    | compound_statement
    | expression_statement
    | selection_statement
    | iteration_statement
    | jump_statement
    | asm_statement
    | error
    ;

label
    :   label_def_name ':'
    |   CASE constant_expr ':' {
            generateSwitchCaseFork(false);
    }
    |   CASE constant_expr ELLIPSIS constant_expr ':' {
            generateSwitchCaseFork(false);
    }
    |   DEFAULT ':' {
            generateSwitchCaseFork(false);
    }
    ;

labeled_statement
    : label statement
    ;

label_def_name
    : identifier            {
        labelReference($1.data,UsageDefined);
    }
    | COMPLETE_LABEL_NAME      { assert(0); /* token never used */ }
    ;

label_name
    : identifier            {
        labelReference($1.data,UsageUsed);
    }
    | COMPLETE_LABEL_NAME      { assert(0); /* token never used */ }
    ;

compound_statement
    : '{' '}' { $$.begin = $1.data; $$.end = $2.data; }
    | '{' Start_block label_decls_opt statement_list End_block '}' { $$.begin = $1.data; $$.end = $6.data; }
/*&
    | '{' Start_block label_decls_opt declaration_list End_block '}'
    | '{' Start_block label_decls_opt declaration_list statement_list End_block '}'
&*/
    ;

label_decls_opt
    :
    |   label_decls
    ;

label_decls
    :   LABEL identifier {
        labelReference($2.data,UsageDeclared);
    }
    |   label_decls LABEL identifier {
        labelReference($3.data,UsageDeclared);
    }
    ;

/*&
declaration_list
    : declaration
    | declaration_list declaration
    ;
&*/

/* allowing declarations inside statements makes better error recovery.
   If an error occurs in one of early declarations, this worked only
   because of some strange recovering
 */

statement_list
    : statement
    | statement_list statement
    | declaration
    | statement_list declaration
    ;

maybe_expr
    :                   { $$.data.typeModifier = NULL; $$.data.reference = NULL; }
    | expr              { $$.data = $1.data; }
    ;

expression_statement
    : maybe_expr ';'
    ;


_ncounter_:  {$$.data = nextGeneratedLocalSymbol();}
    ;

_nlabel_:   {$$.data = nextGeneratedLabelSymbol();}
    ;

_ngoto_:    {$$.data = nextGeneratedGotoSymbol();}
    ;

_nfork_:    {$$.data = nextGeneratedForkSymbol();}
    ;

selection_statement
    : IF '(' expr ')' _nfork_ statement                     {
        generateInternalLabelReference($5.data, UsageDefined);
    }
    | IF '(' expr ')' _nfork_ statement ELSE _ngoto_ {
        generateInternalLabelReference($5.data, UsageDefined);
    }   statement                               {
        generateInternalLabelReference($8.data, UsageDefined);
    }
    | SWITCH '(' expr ')' /*5*/ _ncounter_  {/*6*/
        $<symbol>$ = addContinueBreakLabelSymbol(1000*$5.data, SWITCH_LABEL_NAME);
    } {/*7*/
        $<symbol>$ = addContinueBreakLabelSymbol($5.data, BREAK_LABEL_NAME);
        generateInternalLabelReference($5.data, UsageFork);
    } statement                 {
        generateSwitchCaseFork(true);
        deleteContinueBreakSymbol($<symbol>7);
        deleteContinueBreakSymbol($<symbol>6);
        generateInternalLabelReference($5.data, UsageDefined);
    }
    ;

maybe_first_expr_in_for
    : maybe_expr            {completionTypeForForStatement=$1.data;}
    ;

/* An error in the second or third part of a for is recovered there, not in the first */
maybe_second_or_third_expression_in_for
    : maybe_expr            { $$.data = $1.data; }
    | error                 { $$.data.typeModifier = NULL; $$.data.reference = NULL; }
    ;

optional_semicolon
    : ';'
    |
    ;

iteration_statement
    : WHILE _nlabel_ '(' expr ')' /*6*/ _nfork_
    {/*7*/
        $<symbol>$ = addContinueBreakLabelSymbol($2.data, CONTINUE_LABEL_NAME);
    } {/*8*/
        $<symbol>$ = addContinueBreakLabelSymbol($6.data, BREAK_LABEL_NAME);
    } statement                 {
        deleteContinueBreakSymbol($<symbol>8);
        deleteContinueBreakSymbol($<symbol>7);
        generateInternalLabelReference($2.data, UsageUsed);
        generateInternalLabelReference($6.data, UsageDefined);
    }

    | DO _nlabel_ _ncounter_ _ncounter_ { /*5*/
        $<symbol>$ = addContinueBreakLabelSymbol($3.data, CONTINUE_LABEL_NAME);
    } {/*6*/
        $<symbol>$ = addContinueBreakLabelSymbol($4.data, BREAK_LABEL_NAME);
    } statement WHILE {
        deleteContinueBreakSymbol($<symbol>6);
        deleteContinueBreakSymbol($<symbol>5);
        generateInternalLabelReference($3.data, UsageDefined);
    } '(' expr ')' optional_semicolon          {
        generateInternalLabelReference($2.data, UsageFork);
        generateInternalLabelReference($4.data, UsageDefined);
    }

    | FOR '(' maybe_first_expr_in_for ';'
            /*5*/ _nlabel_  maybe_second_or_third_expression_in_for ';'  /*8*/_ngoto_
            /*9*/ _nlabel_  maybe_second_or_third_expression_in_for ')' /*12*/ _nfork_
        { /*13*/
            generateInternalLabelReference($5.data, UsageUsed);
            generateInternalLabelReference($8.data, UsageDefined);
            $<symbol>$ = addContinueBreakLabelSymbol($9.data, CONTINUE_LABEL_NAME);
        }
        { /*14*/
            $<symbol>$ = addContinueBreakLabelSymbol($12.data, BREAK_LABEL_NAME);
        }
            statement
        {
            deleteContinueBreakSymbol($<symbol>14);
            deleteContinueBreakSymbol($<symbol>13);
            generateInternalLabelReference($9.data, UsageUsed);
            generateInternalLabelReference($12.data, UsageDefined);
        }

    | FOR '(' init_declarations ';'
            /*5*/ _nlabel_  maybe_second_or_third_expression_in_for ';'  /*8*/_ngoto_
            /*9*/ _nlabel_  maybe_second_or_third_expression_in_for ')' /*12*/ _nfork_
        { /*13*/
            generateInternalLabelReference($5.data, UsageUsed);
            generateInternalLabelReference($8.data, UsageDefined);
            $<symbol>$ = addContinueBreakLabelSymbol($9.data, CONTINUE_LABEL_NAME);
        }
        { /*14*/
            $<symbol>$ = addContinueBreakLabelSymbol($12.data, BREAK_LABEL_NAME);
        }
            statement
        {
            deleteContinueBreakSymbol($<symbol>14);
            deleteContinueBreakSymbol($<symbol>13);
            generateInternalLabelReference($9.data, UsageUsed);
            generateInternalLabelReference($12.data, UsageDefined);
        }

    | FOR '(' maybe_first_expr_in_for ';' COMPLETE_FOR_STATEMENT1
    | FOR '(' maybe_first_expr_in_for ';' _nlabel_  maybe_second_or_third_expression_in_for ';' COMPLETE_FOR_STATEMENT2
    | FOR '(' init_declarations ';' COMPLETE_FOR_STATEMENT1
    | FOR '(' init_declarations ';' _nlabel_  maybe_second_or_third_expression_in_for ';' COMPLETE_FOR_STATEMENT2
    ;

jump_statement
    : GOTO label_name ';'
    | CONTINUE ';'          {
        generateContinueBreakReference(CONTINUE_LABEL_NAME);
    }
    | BREAK ';'             {
        generateContinueBreakReference(BREAK_LABEL_NAME);
    }
    | RETURN ';'            {
        generateInternalLabelReference(-1, UsageUsed);
    }
    | RETURN expr ';'       {
        generateInternalLabelReference(-1, UsageUsed);
    }
    ;

_bef_:          {
        actionsBeforeAfterExternalDefinition();
    }
    ;

/* ****************** following is some gcc asm support ************ */
/* it is not exactly as in gcc, but I hope it is suf. general */

gcc_asm_symbolic_name_opt
    :
    |   '[' IDENTIFIER ']'
    ;

gcc_asm_item_opt
    :
    |   gcc_asm_symbolic_name_opt IDENTIFIER
    |   gcc_asm_symbolic_name_opt IDENTIFIER '(' expr ')'
    |   gcc_asm_symbolic_name_opt string_literals
    |   gcc_asm_symbolic_name_opt string_literals '(' expr ')'
    ;

gcc_asm_item_list
    :   gcc_asm_item_opt
    |   gcc_asm_item_list ',' gcc_asm_item_opt
    ;

gcc_asm_oper
    :   ':' gcc_asm_item_list
    |   gcc_asm_oper ':' gcc_asm_item_list
    ;

asm_statement
    :   ASM_KEYWORD type_modality_specifier_opt '(' expr ')' ';'
    |   ASM_KEYWORD type_modality_specifier_opt '(' expr gcc_asm_oper ')' ';'
    ;

/* *********************************************************************** */

file
    : _bef_
    | _bef_ cached_external_definition_list _bef_
    ;

cached_external_definition_list
    : external_definition
    | cached_external_definition_list _bef_ external_definition
    | error
    ;

external_definition
    : declaration_specifiers ';'
    | top_init_declarations ';' {
        /* Capture variable boundaries for move-function refactoring */
        if (parsingConfig.purpose == PARSE_TO_GET_FUNCTION_BOUNDS
            && parsedInfo.declaratorCount == 1
            && positionIsBetween(parsingConfig.positionOfSelectedReference, $1.begin, $2.end)) {
            parsingResult.variable = (DefinitionBoundariesResult){
                .found = true, .begin = $1.begin, .end = $2.end};
            parsingResult.variable.end.col++;  /* Move past the ';' */
        }
    }
    | function_definition_head {
        assert($1.data);
        // I think that due to the following line sometimes
        // storage was not extern, see 'addNewSymbolDef'
        // if ($1.data->storage == StorageDefault) $1.data->storage = StorageExtern;
        // TODO!!!, here you should check if there is previous declaration of
        // the function, if yes and is declared static, make it static!
        addNewSymbolDefinition(symbolTable, parsingConfig.fileName, $1.data, StorageExtern, UsageDefined);
        beginBlock();
        counters.localVar = 0;
        assert($1.data->typeModifier && $1.data->typeModifier->type == TypeFunction);
        parsedInfo.function = $1.data;
        parsedInfo.functionNameLine = $1.data->position.line;
        generateInternalLabelReference(-1, UsageDefined);

        int i = 1;
        for (Symbol *symbol=$1.data->typeModifier->args; symbol!=NULL; symbol=symbol->next) {
            if (symbol->type == TypeEllipsis)
                continue;
            if (symbol->typeModifier == NULL)
                symbol->typeModifier = &defaultIntModifier;
            addFunctionParameterToSymbolTable(symbolTable, $1.data, symbol, i);
            i++;
        }
    } compound_statement {
        /* Capture function boundaries for move-function refactoring */
        if (parsedInfo.function != NULL
            && parsedInfo.function->position.file != NO_FILE_NUMBER
            && parsingConfig.purpose == PARSE_TO_GET_FUNCTION_BOUNDS
            && positionIsBetween(parsingConfig.positionOfSelectedReference, $1.begin, $3.end)) {
            /* We just finished parsing a function that contains the cursor position,
             * actually the Reference the cursor is inside.  Record the function
             * boundaries using the positions from the grammar.  $1.begin is the start
             * of function_definition_head $3.end is the position OF the closing '}', so
             * we increment col to point AFTER it
             */
            parsingResult.function = (DefinitionBoundariesResult){
                .found = true, .begin = $1.begin, .end = $3.end};
            parsingResult.function.end.col++;  /* Move past the closing '}' */
        }
        endBlock();
        parsedInfo.function = NULL;
    }
    | static_assert_declaration ';'
    | EXTERN STRING_LITERAL  external_definition
    | EXTERN STRING_LITERAL  '{' cached_external_definition_list '}'
    | ASM_KEYWORD '(' expr ')' ';'
    | error compound_statement
    | error
    | ';' /* empty external definition */
    ;

top_init_declarations
    : declaration_specifiers init_declarator eq_initializer_opt {
        $$.data = $1.data;
        addNewDeclaration(symbolTable, $1.data, $2.data, $3.data, StorageExtern);
        parsedInfo.declaratorCount = 1;
    }
    | init_declarator eq_initializer_opt                        {
        $$.data = & defaultIntDefinition;
        addNewDeclaration(symbolTable, $$.data, $1.data, $2.data, StorageExtern);
        parsedInfo.declaratorCount = 1;
    }
    | top_init_declarations ',' init_declarator eq_initializer_opt          {
        $$.data = $1.data;
        addNewDeclaration(symbolTable, $1.data, $3.data, $4.data, StorageExtern);
        parsedInfo.declaratorCount++;
    }
    | error                                                     {
        /* $$.d = &s_errorSymbol; */
        $$.data = typeSpecifier2(&errorModifier);
        parsedInfo.declaratorCount = 0;
    }
    ;

function_definition_head
    : function_head_declaration                         { $$.data = $1.data; }
    | function_definition_head fun_arg_declaration      {
        assert($1.data->typeModifier && $1.data->typeModifier->type == TypeFunction);
        Result r = mergeArguments($1.data->typeModifier->args, $2.data);
        if (r == RESULT_ERR) YYERROR;
        $$.data = $1.data;
    }
    ;

fun_arg_declaration
    : declaration_specifiers ';'                                {
        $$.data = NULL;
    }
    | declaration_specifiers fun_arg_init_declarations ';'      {
        assert($1.data && $2.data);
        for (Symbol *symbol=$2.data; symbol!=NULL; symbol=symbol->next) {
            completeDeclarator($1.data, symbol);
        }
        $$.data = $2.data;
    }
    ;

fun_arg_init_declarations
    : init_declarator eq_initializer_opt            {
        $$.data = $1.data;
    }
    | fun_arg_init_declarations ',' init_declarator eq_initializer_opt              {
        $$.data = $1.data;
        LIST_APPEND(Symbol, $$.data, $3.data);
    }
    | fun_arg_init_declarations ',' error                       {
        $$.data = $1.data;
    }
    ;

function_head_declaration
    : declarator                            {
        completeDeclarator(&defaultIntDefinition, $1.data);
        assert($1.data && $1.data->typeModifier);
        if ($1.data->typeModifier->type != TypeFunction) YYERROR;
        $$.data = $1.data;
    }
    | declaration_specifiers declarator     {
        completeDeclarator($1.data, $2.data);
        assert($2.data && $2.data->typeModifier);
        if ($2.data->typeModifier->type != TypeFunction) YYERROR;
        $$.data = $2.data;
    }
    ;


Start_block:    { beginBlock(); }
    ;

End_block:     { endBlock(); }
    ;

identifier
    : IDENTIFIER    { $$.data = $1.data; }
    | TYPE_NAME     { $$.data = $1.data; }
    ;

%%

static void addYaccSymbolReference(Id *id, int usage) {
    Symbol symbol = makeSymbol(id->name, TypeYaccSymbol, id->position);
    handleFoundSymbolReference(&symbol, id->position, usage, NO_FILE_NUMBER);
}

/* The type of a semantic value comes from the %type declaration, which is
   StorageAuto, or from a grammar symbol the file has not typed, which is
   StorageDefault. A grammar symbol name can also resolve to a file-scope C
   symbol from the prologue; its storage is not the semantic value's, and
   completeDeclarator() would copy it over the StorageAuto set below, leaving
   the $N VisibilityGlobal. Fall back to int in that case. */
static Symbol *baseTypeForSemanticValue(Symbol *symbol) {
    if (symbol->storage == StorageAuto || symbol->storage == StorageDefault)
        return symbol;
    return &defaultIntDefinition;
}

static void addRuleLocalVariable(Id *name, int order) {
    Symbol *p,*ss;
    char    *nn;

    if (l_yaccUnion!=NULL) {
        p = name->symbol;
        if (p != NULL && p->type == TypeDefault) {
            nn = stackMemoryAlloc(10);
            assert(order>=0 && order < 10000);
            sprintf(nn,"$%d",order);
            if (order == 0) nn[1] = '$';

            ss = newSymbol(nn, name->position);
            ss->storage = StorageAuto;

            ss->position.col ++ ; // to avoid ambiguity of NonTerminal <-> $$.d
            addNewDeclaration(symbolTable, baseTypeForSemanticValue(p), ss, NULL, StorageAuto);
        }
    }
}

static CompletionFunctionsTable completionsTable[]  = {
    {COMPLETE_TYPE_NAME,          collectTypesCompletions},
    {COMPLETE_STRUCT_NAME,        collectStructsCompletions},
    {COMPLETE_STRUCT_MEMBER_NAME, collectStructMemberCompletions},
    {COMPLETE_ENUM_NAME,          collectEnumsCompletions},
    {COMPLETE_LABEL_NAME,         collectLabelsCompletions},
    {COMPLETE_OTHER_NAME,         collectOthersCompletions},
    {COMPLETE_YACC_LEXEM_NAME,    collectYaccLexemCompletions},
    {0,NULL}
};

/* This needs to reside inside parser because of macro transformation of yy-variables */
static bool validParserActionExistFor(int token) {
    int yyn1, yyn2;
    bool shift_action = (yyn1 = yysindex[lastyystate]) && (yyn1 += token) >= 0 &&
        yyn1 <= YYTABLESIZE && yycheck[yyn1] == token;
    bool reduce_action = (yyn2 = yyrindex[lastyystate]) && (yyn2 += token) >= 0 &&
        yyn2 <= YYTABLESIZE && yycheck[yyn2] == token;
    bool valid = shift_action || reduce_action;

    return valid;
}


static bool runCompletionsCollectorsIn(CompletionFunctionsTable *completionsTable) {
    int token;
    for (int i=0; (token=completionsTable[i].token) != 0; i++) {
        log_trace("trying token %d", tokenNamesTable[token]);
        if (validParserActionExistFor(token)) {
            log_trace("completing %d==%s in state %d", i, tokenNamesTable[token], lastyystate);
            (*completionsTable[i].fun)(&collectedCompletions);
            if (collectedCompletions.abortFurtherCompletions)
                return false;
        }
    }
    return true;
}


/* These are similar in the three parsers, except that we have macro
   replacement of YACC variables so that we can have multiple parsers
   linked together. Therefore it is not straight forward to refactor
   out commonalities. */
void makeYaccCompletions(char *string, int len, Position position) {
    CompletionLine completionLine;

    log_trace("completing \"%s\"", string);
    strncpy(collectedCompletions.idToProcess, string, MAX_FUNCTION_NAME_LENGTH);
    collectedCompletions.idToProcess[MAX_FUNCTION_NAME_LENGTH-1] = 0;
    initCompletions(&collectedCompletions, len, position);

    if (!runCompletionsCollectorsIn(completionsTable))
        return;

    /* basic language tokens */
    for (int token=0; token<LAST_TOKEN; token++) {
        if (token == IDENTIFIER)
            continue;
        if (validParserActionExistFor(token)) {
                if (tokenNamesTable[token] != NULL) {
                    if (isalpha(*tokenNamesTable[token]) || *tokenNamesTable[token]=='_') {
                        completionLine = makeCompletionLine(tokenNamesTable[token], NULL, TypeKeyword, 0, NULL);
                    } else {
                        completionLine = makeCompletionLine(tokenNamesTable[token], NULL, TypeToken, 0, NULL);
                    }
                    log_trace("completing %d==%s(%s) in state %d", token, tokenNamesTable[token], tokenNamesTable[token], lastyystate);
                    processName(tokenNamesTable[token], &completionLine, 0, &collectedCompletions);
                }
        }
    }
}
