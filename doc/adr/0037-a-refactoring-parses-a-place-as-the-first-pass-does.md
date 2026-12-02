# A refactoring parses a place as the first pass does

Date: 2026-12-02

## Status

Proposed

## Deciders

Thomas Nilefalk

## Problem Statement and Context

A project can have several passes, e.g. `-pass1 -DPASS1` and `-pass2 -DPASS2`, so that code
under each `#ifdef` gets parsed. Navigation and Rename collect references from every pass,
as a set, and that is right for them.

Some refactorings also parse one place in a file, with no pass options at all. So they see
code that no pass compiles. `parseToExtract()` in `src/refactory.c` and `parseFor()` in
`src/parsing.c` call `startCompilationUnit()`, not `startCompilationUnitForPass()`. This
covers Extract Function, Macro and Variable, Inline Variable, and the bounds and target that
Move Function asks for. `parseToTrackParameter()` does the same for Add, Delete and Move
Parameter. They find the definition and every call in all passes, and then parse each of
those places to find the argument.

`tests/test_extract_function_in_a_region_only_pass2_sees` shows it. The region is inside
`#ifdef PASS2`. Extract parses without `PASS2`, sees only one of the region's two markers,
and answers nothing, not even an error.

Passes can differ in two ways. Some code is seen only by some passes, e.g. a call inside
`#ifdef PASS2`. Or the same code means different things, e.g. a `#define` changes the number
or the types of a function's parameters.

## Decision Outcome

Proposed: c-xrefactory assumes that the passes agree on the code that is refactored. If a
`#define` in one pass changes that code, the result is not guaranteed, and the refactoring
has to be done by hand.

A refactoring parses a place as the first pass does. If the first pass does not see the
place, the refactoring says so and stops. The order of the passes in the config decides
which one is first, so a user can put the configuration that matters most first.

## Consequences and Risks

- `parseToExtract()`, `parseFor()` and `parseToTrackParameter()` use
  `startCompilationUnitForPass(1)`.
- A project without passes is not affected: its first pass is the options it has today.
- Extract, Inline Variable and Move Function refuse code that the first pass does not see.
  Today Extract gives no answer at all for it.
- Add, Delete and Move Parameter refuse if the first pass does not see one of the calls.
  They never edit only some of them.
- The `FATAL_ERROR` in `deleteParameter()` ("different parameter coordinates at different
  cpp passes") is a case where the passes do not agree. It becomes an error message.
- The user manual says that the passes should agree on the code that is refactored, and that
  these refactorings use the first pass.
- Rename and browsing are not affected. They collect from every pass already.

## Considered Options

- Every refactoring loops over the passes
- Refuse when the passes see the code differently
- Use the first pass, and refuse what it does not see

### Every refactoring loops over the passes

Each refactoring parses in every pass and stops at the first one that sees the place, as
`pushReferences()` loops over the passes. If the passes agree on the code, any pass that
sees a place gives the same answer, so this would be correct. But Extract builds its program
graph and answers during the parse. A loop would need to reset that state between passes,
and to answer only from a pass that saw both markers. It can be revisited if a project needs
code that only a later pass sees.

### Refuse when the passes see the code differently

Each pass would record the lines its preprocessor skips, and the refactoring would refuse if
the passes skip different lines around the place. Same lines with different macro values,
e.g. `-DSIZE=1` and `-DSIZE=2`, are not caught that way, and comparing the tokens after
expansion would be needed for that. Honest, but more than the problem seems to be worth.

### Use the first pass, and refuse what it does not see

Small and predictable. One real configuration is what the refactoring sees, and the user
can choose which. The limitations are named in the user manual.
