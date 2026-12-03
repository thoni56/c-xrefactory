# Every pass must agree on a refactoring's edit

Date: 2026-12-02

## Status

Accepted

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
`#ifdef PASS2`. Or the same code means different things in different passes, e.g.

```c
void func(int a,
#ifdef PASS2
          int b,
#endif
          int c) {}
```

Deleting parameter 1 is the same change in both passes. What deleting parameter 2 means is
unknowable: it is `c` in pass 1 and `b` in pass 2.

### What the code did before

Until `303f2cad6` (2026-11-16), every server request parsed in a loop over the passes,
`processFile()` in `src/server.c`. Extract broke out of the loop after the first pass. The
initial import (`3b932e0ef`) has the same loop in `mainEditServerProcessFile()`.

- Extract used the first pass only. A region that the first pass did not see probably gave
  no answer, as it does today.
- The parameter refactorings found the argument of each call in every pass, through
  `parseBufferUsingServer()`. A call that only pass 2 compiles was found. The last pass
  that saw a call decided its positions. The check that a parameter is unused parsed once,
  without the loop.
- Passes that disagreed were not detected. The message "probably different parameter
  coordinates at different cpp passes" is a guess, made only when the argument is empty and
  the character there is neither `(` nor `)`.

`303f2cad6`, a tidy, replaced `parseBufferUsingServer()` with `parseToTrackParameter()`. That
parses once, with no pass options, so the loop was lost without a decision.

## Decision Outcome

A refactoring is a set of text edits. The text is shared by the passes, but each
pass derives the edits from what it sees. Two rules follow.

1. The places a refactoring changes are collected from every pass. Each place is edited, or
   none is.
2. Every pass that sees a place must derive the same edit for it. If they differ, the
   refactoring says so and stops before any edit.

A place that no pass sees is refused too.

### Until a refactoring compares the passes

Each refactoring gets there in its own step. Until then, it works as if there were no
passes, and refuses where that could go wrong. In a project with passes, a refactoring
refuses if the region of its edit contains a conditional, i.e. a line with `#if`, `#ifdef`,
`#ifndef`, `#elif`, `#else` or `#endif`.

- Extract: the function around the region, since the declarations before the region decide
  the new function's parameters.
- Add, Delete and Move Parameter: the definition's parameter list and the argument list of
  every call.
- Inline Variable: the declaration and every use.

This is a heuristic. A conditional in the region does not always change the edit, so some
refusals are not needed. And a meaning that changes from outside the region is not caught,
e.g. a macro or a typedef that is defined differently in each pass. So Rename gets nothing
from it, and the `p->x` case below is still open. A project without passes is not affected.

The heuristic is a cruder form of an option this ADR rejects, "Refuse when the passes skip
different lines". It refuses more often, e.g. deleting parameter 1 of `func` below, and it
misses the same macro values. It is kept because a needless refusal is safe, and it needs no
parse in each pass.

How often it refuses was measured on the selected C projects (`utils/c-corpus.list`), with
`utils/count-conditionals-in-functions`, on the Mac, 2026-12-03. It counts what would be
refused if each project used passes:

| Project | Functions | Extract refused | By lines | Platform only | Parameter list |
|---|---:|---:|---:|---:|---:|
| lua | 1177 | 0.7% | 7.6% | 0.1% | 0.0% |
| cgreen | 1310 | 1.1% | 5.4% | 0.8% | 0.0% |
| git | 10640 | 1.3% | 3.6% | 0.1% | 0.0% |
| tmux | 2100 | 2.2% | 3.8% | 0.8% | 0.0% |
| alan | 2518 | 2.5% | 4.6% | 1.0% | 0.0% |
| redis | 8490 | 2.8% | 7.3% | 0.8% | 0.0% |
| ffmpeg | 27771 | 5.0% | 10.1% | 1.7% | 0.0% |
| sqlite | 9668 | 10.6% | 30.7% | 0.4% | 0.0% |
| libuv | 3032 | 11.8% | 24.4% | 5.0% | 0.0% |
| zlib | 475 | 14.9% | 31.7% | 0.6% | 0.0% |
| curl | 4348 | 15.7% | 38.1% | 1.7% | 0.3% |
| jq | 844 | 16.1% | 52.0% | 1.2% | 0.0% |
| nginx | 3055 | 22.4% | 40.0% | 0.1% | 0.1% |
| All | 75428 | 6.4% | 16.5% | 1.2% | 0.0% |

- "By lines" is the share of all function lines. The large functions have the conditionals,
  so Extract is refused more often than the share of functions says.
- Most conditionals are feature switches, e.g. `SQLITE_OMIT_*`, `CURL_DISABLE_*` and
  `NGX_HAVE_*`. Leaving out `DEBUG` and `NDEBUG` removes only 0.3 points.
- "Platform only" counts functions whose conditionals name only platform macros, e.g.
  `_WIN32`, `__linux__`, `HAVE_*` and `ARCH_*`. Passes typically vary those, so refusing only
  on a macro that a pass sets would refuse about 1% (`interim-pass-macros-only`).
- A conditional in a parameter list is almost never seen. The argument lists of calls were not
  measured.
- It is a scan, not a parse. Only the first branch of a conditional counts for braces, K&R
  definitions are missed, and functions in `.h` files are left out.

## Consequences and Risks

- The edit is compared, not what the parse built. Two passes can build the same program
  graph for an extracted region and still generate different parameter declarations,
  because the types are printed from the type model, e.g. `int` in one pass and `long` in
  the other.
- Rename gets rule 1 from the references, which are collected from every pass. Rule 2 is
  not checked. Two passes can see one place as different symbols, e.g. `p->x` as `A.x` in
  pass 1 and as `B.x` in pass 2, when `S` is a typedef for `struct A` or `struct B`.
  Renaming `A.x` then edits `p->x`, and pass 2 no longer compiles. The references hold both
  symbols at that position, so Rename can refuse without a parse.
- `parseToTrackParameter()` loops over every pass that sees the call, as `pushReferences()`
  loops over the passes, and compares the argument's positions. Deleting parameter 2 of
  `func` above is refused. Deleting parameter 1 is done.
- The `FATAL_ERROR` in `deleteParameter()` ("different parameter coordinates at different
  cpp passes") becomes the message for rule 2.
- Extract generates its edit during the parse, with `ppcGenRecord()`. A loop needs to collect
  each pass's output, reset the `Extraction` state between passes, and then emit once or
  refuse. Until that is done, Extract, Inline Variable and Move Function parse with no pass
  options (`startCompilationUnit()`). Extract and Inline Variable refuse a conditional in
  their region, as in "Until a refactoring compares the passes". Move Function has no region
  in that list yet. Their result is not guaranteed if a macro or a typedef outside the region
  differs between the passes.
- A project without passes is not affected: its only pass is the options it has today.
- The user manual and `doc/c-xrefrc.man` say that a refactoring refuses when the passes
  disagree on the change.

## Considered Options

- Use the first pass for every refactoring
- Assume that the passes agree, and do not check
- Refuse when the passes skip different lines
- Every pass must agree on the edit

### Use the first pass for every refactoring

Small and predictable. But a parameter refactoring would refuse a function with one call
under `#ifdef PASS2`, the code that passes are configured for. And deleting parameter 2 of
`func` would delete `c` without a word.

### Assume that the passes agree, and do not check

The user is told to do the refactoring by hand where the passes disagree. But c-xrefactory
knows when they disagree, at least for the parameters, and a wrong edit is worse than a
refusal.

### Refuse when the passes skip different lines

Each pass would record the lines its preprocessor skips around the place. It refuses too
often, e.g. deleting parameter 1 of `func`. And it misses the same lines with different
macro values, e.g. `-DSIZE=1` and `-DSIZE=2`.

### Every pass must agree on the edit

Chosen. It refuses exactly when the meaning is unknowable, and the comparison is of text,
which every refactoring produces anyway.
