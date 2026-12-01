#ifndef PRECEDENCE_H_INCLUDED
#define PRECEDENCE_H_INCLUDED

/* Lowest first. A primary expression is at the postfix level. */
typedef enum {
    PrecedenceComma,
    PrecedenceAssignment,
    PrecedenceConditional,
    PrecedenceLogicalOr,
    PrecedenceLogicalAnd,
    PrecedenceInclusiveOr,
    PrecedenceExclusiveOr,
    PrecedenceAnd,
    PrecedenceEquality,
    PrecedenceRelational,
    PrecedenceShift,
    PrecedenceAdditive,
    PrecedenceMultiplicative,
    PrecedenceCast,
    PrecedenceUnary,
    PrecedencePostfix
} Precedence;

#endif
