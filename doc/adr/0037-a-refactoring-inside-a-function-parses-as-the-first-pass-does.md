# A refactoring inside a function parses as the first pass does

Date: 2026-12-02

## Status

Proposed

## Deciders

Thomas Nilefalk

## Problem Statement and Context

A project can have several passes, e.g. `-pass1 -DPASS1` and `-pass2 -DPASS2`, so that code
under each `#ifdef` gets parsed. Navigation and Rename collect references from every pass,
as a set, and that is right for them.

The refactorings that work inside a function parse the request file once, with no pass
options at all. `parseToExtract()` in `src/refactory.c` and `parseFor()` in `src/parsing.c`
call `startCompilationUnit()`, not `startCompilationUnitForPass()`. So they see code that no
pass compiles. This covers Extract Function, Macro and Variable, Inline Variable, and the
bounds and target that Move Function asks for.

`tests/test_extract_function_in_a_region_only_pass2_sees` shows it. The region is inside
`#ifdef PASS2`. Extract parses without `PASS2`, sees only one of the region's two markers,
and answers nothing, not even an error.

## Decision Outcome

Proposed: a refactoring inside a function parses as the first pass does. If a preprocessor
definition changes the code it works on, the result is not guaranteed to be correct. This
is accepted and documented, rather than solved.

The order of the passes in the config decides which one is first, so a user can put the
configuration that matters most first.

## Consequences and Risks

- `parseToExtract()` and `parseFor()` use `startCompilationUnitForPass(1)`.
- A project without passes is not affected: its first pass is the options it has today.
- Code that the first pass does not see cannot be refactored this way. The refactoring
  must then say so. Today a region it does not see gives no answer at all, which is a
  defect of its own.
- The user manual says that in a project with passes, these refactorings use the first pass.
- Rename and browsing are not affected. They collect from every pass already.
- A refactoring that spans many functions, e.g. changing a function's parameters, is not
  decided here.

## Considered Options

- Every refactoring loops over the passes
- Refuse when the passes see the code differently
- Use the first pass, and accept the limitation

### Every refactoring loops over the passes

Each refactoring parses in every pass and stops at the first where it finds what it needs,
as `pushReferences()` loops over the passes. The loop would go into `parseFor()` once. But a
region that two passes see differently is a different program in each, so the first pass
that sees the region can still give a wrong result. It is more machinery for an answer that
is not complete either.

### Refuse when the passes see the code differently

For a refactoring inside a function, the code that matters is the function around the
cursor. Each pass would record the lines its preprocessor skips, and the refactoring would
refuse if the passes skip different lines in that function. Same lines with different macro
values, e.g. `-DSIZE=1` and `-DSIZE=2`, are not caught that way, and comparing the tokens
after expansion would be needed for that. Honest, but more than the problem seems to be
worth.

### Use the first pass, and accept the limitation

Small and predictable. One real configuration is what the refactoring sees, and the user
can choose which. The limitation is named in the user manual.
