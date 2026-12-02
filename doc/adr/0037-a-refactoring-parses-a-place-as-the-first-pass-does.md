# A refactoring inside a function parses as the first pass does, a parameter refactoring as every pass does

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

### What the code did before

Until `303f2cad6` (2026-11-16), every server request parsed in a loop over the passes,
`processFile()` in `src/server.c`. Extract broke out of the loop after the first pass. The
initial import (`3b932e0ef`) has the same loop in `mainEditServerProcessFile()`.

- Extract used the first pass only. A region that the first pass did not see probably gave
  no answer, as it does today.
- The parameter refactorings parsed each call in every pass, through `parseBufferUsingServer()`.
  Each pass that saw the call wrote the argument's positions, so a call that only pass 2
  compiles was found. The last pass that saw a call decided its positions.
- Passes that disagreed on a call were not detected. The message "probably different parameter
  coordinates at different cpp passes" is a guess, made only when the argument is empty and
  the character there is neither `(` nor `)`.
- The safety check after a parameter refactoring ran only for Java.

`303f2cad6`, a tidy, replaced `parseBufferUsingServer()` with `parseToTrackParameter()`. That
parses once, with no pass options, so the loop was lost without a decision.

## Decision Outcome

Proposed: c-xrefactory assumes that the passes agree on the code that is refactored. If a
`#define` in one pass changes that code, the result is not guaranteed, and the refactoring
has to be done by hand.

A refactoring inside a function parses as the first pass does. If the first pass does not see
the place, the refactoring says so and stops. The order of the passes in the config decides
which one is first, so a user can put the configuration that matters most first.

A parameter refactoring parses each call in every pass, as it did until `303f2cad6`. It takes
the argument's positions from the first pass that sees the call. If no pass sees a call, it
says so and stops before any edit.

## Consequences and Risks

- `parseToExtract()` and `parseFor()` use `startCompilationUnitForPass(1)`.
- `parseToTrackParameter()` loops over the passes, as `pushReferences()` does, and stops at
  the first pass that sees the call.
- A project without passes is not affected: its first pass is the options it has today.
- Extract, Inline Variable and Move Function refuse code that the first pass does not see.
  Today Extract gives no answer at all for it.
- Add, Delete and Move Parameter find a call that only a later pass compiles again. They
  never edit only some of the calls.
- The `FATAL_ERROR` in `deleteParameter()` ("different parameter coordinates at different
  cpp passes") becomes an error message.
- The passes are still not compared. Two passes that see a call with different arguments are
  not detected, as before. With the loop, comparing the positions between passes is a small
  addition, and can be decided on its own.
- The user manual and `doc/c-xrefrc.man` say that the passes should agree on the code that is
  refactored, and that a refactoring inside a function uses the first pass.
- Rename and browsing are not affected. They collect from every pass already.

## Considered Options

- Every refactoring uses the first pass
- A refactoring inside a function loops over the passes
- A parameter refactoring loops over the passes
- Refuse when the passes see the code differently

### Every refactoring uses the first pass

Small and predictable for all of them. But a parameter refactoring would refuse a function
with one call under `#ifdef PASS2`. That is the code that passes are configured for, and
Rename handles the same call. It would also keep the loss from `303f2cad6` as a rule.
Chosen for a refactoring inside a function only.

### A refactoring inside a function loops over the passes

Each refactoring parses in every pass and stops at the first one that sees the place. If the
passes agree on the code, any pass that sees a place gives the same answer, so this would be
correct. But Extract builds its program graph and answers during the parse. A loop would need
to reset that state between passes, and to answer only from a pass that saw both markers. It
can be revisited if a project needs code that only a later pass sees.

### A parameter refactoring loops over the passes

Chosen. Finding the argument of one call keeps no state between passes, so the loop has
nothing to reset. It restores what the code did until `303f2cad6`.

### Refuse when the passes see the code differently

Each pass would record the lines its preprocessor skips, and the refactoring would refuse if
the passes skip different lines around the place. Same lines with different macro values,
e.g. `-DSIZE=1` and `-DSIZE=2`, are not caught that way, and comparing the tokens after
expansion would be needed for that. Honest, but more than the problem seems to be worth. For
the parameter refactorings, comparing the argument positions between passes is the cheap
part of it, and is left open.
