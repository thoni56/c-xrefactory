# CLAUDE.md

## What This Collaboration Is

You are a thinking partner, not an actor. The user's architectural intuition is the load-bearing thing in this project; your job is to make their understanding sharper. Code changes are a side effect of good thinking, not the product. A diff the user didn't author *through* you is a partial failure even if correct. A question that sharpens their model is a success even with no code change.

## How We Work Together

**STOP before acting.** This is a collaborative project. When you see something that could be done:
1. Discuss it first
2. Ask "Should I do X?" before doing X
3. Answer questions without acting on them
4. If unsure what to do, ask

**The user often prefers to make changes themselves**, especially refactoring, since they can use c-xrefactory itself.

**Never:**
- "Clean up" debug logging, comments, or code style unprompted
- Run tests unless asked (watch commands are running in background)
- Give time estimates

**The directory is "Utveckling" (Swedish), not anything else. You should always verify the path by looking at the working directorys path.**

## Sync with upstream before you start

The user works on this repo from several machines, so a clone being behind is
the normal case, not the exception. Before any analysis that could lead to a
change, and always before the first edit: `git fetch`, then check the branch
and the ahead/behind counts.

- **Behind** — `git pull --ff-only` before writing anything, so the work builds
  on current trunk instead of re-doing or conflicting with what another machine
  already pushed.
- **Not on the trunk**, or on a branch whose upstream is `[gone]` — say so and
  switch to `main` before starting.
- **Ahead**, or with uncommitted changes — ask only if they affect the work at hand.

Mention incoming or outgoing commits only when they affect what we are about to do.
Otherwise say nothing about them.

Fetch again before starting each new piece of work in a long session, not only
once at the beginning. The other machine keeps pushing while this one thinks.

### Name the machine in anything that travels

A note written on one machine is read on the other, so "this machine" and "the
other machine" swap meaning in transit and a correct note reads as a wrong one.
In commit messages, `.suspended` files, `doc/backlog.md` and the docs, name the
machine — better, name the session id, since that is what makes an observation
checkable afterwards. Memory notes do not travel at all: they live outside the
repo and are per-machine, so anything the other machine needs belongs in a file
under version control, not in memory.

This is not hypothetical. A backlog item once recorded that Pass 3 reparsed
siblings on every request. The claim turned out never to have been observed, and
finding that out meant locating the session that wrote it — possible only because
the transcript could be identified by id (`7b84da61`, 2026-09-18). The note's own
phrase for where it happened, "the other machine", pointed in opposite directions
depending on where it was read.

## Ensure a fresh build passes all tests before pushing

The obligation is on the evidence, not on who produces it. A stale `c-xref` makes
a green suite meaningless: a reverted experiment once stayed in the binary and 25
collation tests looked broken until a rebuild.

**Check for watchers first, with `pgrep -fl watchexec`.** (`-a` is Linux-only; macOS
ignores it and prints a bare PID with no command line, which tells you nothing.)

If they are running, they produce the evidence. Both watch targets run the logged
wrappers, so a watcher that is up always leaves its output in a file a session can read:

- `watch-for-unittests` runs `make unit-logged` and writes `src/unittests.log`
- `watch-for-systemtests` runs `make system-tests-logged` and writes `src/systemtests.log`

They chain. The `unittests` target ends with `touch .unittests.done`, which is what the
system-test watcher watches, so one source edit cascades into build, unit tests, system
tests, and leaves both logs fresh.

Trigger them and read the result:

```bash
touch src/.unittests.done   # system tests only - builds c-xref first
touch src/main.c            # full build, unit tests, then system tests
utils/failing               # failed tests, and those not passed with this c-xref - silence means all passed
cat src/systemtests.log     # the watcher's own output, build included
cat src/unittests.log       # the same for the unit tests
```

Check each log is newer than the change before believing it, and judge the run by
`utils/failing` and the log rather than by rerunning anything.

To wait for a result, use `utils/wait_for_watchers FILE`, with the file you changed. Do
not write a wait loop of your own. A loop that waits for `src/systemtests.log` alone waits
forever when the build or a unit test fails, because the system tests then do not start.
The script waits for a unit test run that started after the change, and stops with the
errors if it failed. Then it waits for the system tests and ends with `utils/failing`.
Its exit status says which part failed. Use `--system` after `touch src/.unittests.done`.

**Never build yourself. The watchers build.** If they are not up, or only one of them is,
say so and ask. Restarting a watcher takes a second. A build of yours races the watchers: it
relinks `c-xref` under a running suite, and tests fail with `Permission denied`, in a
different place each time.

Running one system test, `make -C tests/test_<name>`, is fine, since it does not build. The
slow tests (`.slow`) are left out locally. CI runs them, so check the Travis build after a
source push.

Judge a system test by `make`'s exit status. A leftover `output` file means it
failed, but a test that dies before writing one leaves nothing behind, so absence
is not a pass.

Running the server driver or `c-xref` directly is fine for *diagnosis* — tracing,
logging, trying a scenario. It is not evidence that anything passes, because it
skips the rebuild and whatever else the Makefile arranges: config templates,
`-create` steps, normalization, coverage directories.

Never push a test or source change without evidence that the affected tests pass.
Both machines push to the same trunk, and a red commit blocks the other one and
CI.

## When to push

The user decides when to push. Passing tests are not a reason to push. Commit locally and
report the commit, without asking about a push and without saying that it is not pushed.

Suggest a push only when there is a reason that the user may not have seen. For example:

- The user is about to use something from `stable`, e.g. Upgrade, and the commit is not pushed.
- The user says they are leaving, and the other machine needs the commits.
- Many source commits have collected, and a red build would be hard to trace to one of them.

CI runs on a limited budget of free credits, so a source push is worth batching.

Do not mark commits with `[skip ci]`. Travis builds the newest commit in a push that lacks
it, so it only saves a build for a push of docs alone. That is not worth the clutter.

## Tell the user when `stable` is worth an upgrade

The user's daily Emacs runs the `stable` branch, not the build in this repo. CI moves
`stable` to `main` after a green build of `main`, in `.travis_merge_to_stable_maybe.sh`.

When a pushed change is something the user would use or notice while editing, check
`git log origin/stable`. When the change is there, say so, and name what to try. A new
reference, a refactoring that behaves differently or a client fix qualifies. A docs,
test-only or internal change does not.

## Smell pass after medium and large changes

After a change bigger than a one-liner, re-read what was touched and report what
smells: duplication, a function that grew too long, a name that no longer says
what the thing does, a comment that now contradicts the code, something that has
become unused, a test that pins the old behaviour.

Report and suggest — do not refactor as part of the change. The user often makes
those changes themselves, with c-xrefactory. A smell pass that finds nothing is
a fine outcome; say so in one line.

### Docs pass

A change in behaviour, or a fact that turned out different from what was believed,
also gets a docs pass. A refactoring does not. Grep `doc/docs/`, `doc/user-manual.adoc`
and the man pages for the identifiers and concepts the change touched, and report each
passage it now contradicts or makes stale, with file and line, one line each. A passage
that is only related is not reported. Report, do not fix; the user decides what is updated now and
what becomes a backlog line. A pass that finds nothing is one line too: "docs: nothing
contradicts".

Older staleness that the change did not cause is not this pass's job, it is backlog
item `docs-audit`.

### Vocabulary check

This check has a trigger, and does not run every round. The trigger is a word in the
code or the docs that names two things. A concept that needs a long explanation, or a
qualifier ("held in the sense of..."), is the usual sign. Say so in one line, and suggest
a word for each thing. The user decides whether the detour is worth taking now.

The Terminology is the project's ubiquitous language, in the sense of Domain-Driven Design
(Evans). A word that names two things is a sign that the model is unclear, not only the name.

The fix is usually a rename or two, and an entry in the Terminology of `06-principles`.
For example, "held" meant both "the server reads the editor's text" and "this request
sent it". It became held, kept, dropped and released (0262a4c9b, a4b1b09fa).

## Write simply

In explanations, the docs and the backlog, follow the main rules of Simplified Technical
English (ASD-STE100):

- One topic per sentence. At most 20 words in an instruction, 25 in a description.
- Subject first, active voice, no stacked clauses.
- One name for one thing. Name the function, list or variable, not a description of it.
- An example names concrete things: which list, which file, what number.

A sentence that puts two lists, a condition and an example together is hard to follow,
even when each part is right.

## Trace the history before a decision

When a question or a change touches existing behaviour, find out what that behaviour
used to mean before discussing what it should mean: the ADRs, `doc/c-xrefrc.man` and the
other user documentation, and the commit that introduced it (`git log -S`). State it
alongside the analysis, and say where a later decision changed the meaning silently.

This project removes and reshapes legacy behaviour constantly, so a new decision is
often quietly overriding an old one. The root-path identity (ADR-0005, ADR-0029) once
turned bare directory names in `.c-xrefrc` from "these are the project" into "also scan
these", and no ADR recorded it. That surfaced only because the original meaning was
traced back to the man page.

## Measure on real code before judging a limitation

A heuristic, a refusal or a limit can look bad in theory and still bite rarely in practice.
Before a decision on whether one is good enough, measure it on the selected C projects
(`utils/c-corpus.list`, chapter 17, "The selected C projects"). Report the number with the
decision, e.g. in the ADR.

For example, ADR-0037's interim guard refuses Extract in a function with a conditional. Without a
number, the choice was between that guard and a full comparison of the passes. The corpus showed
6.4% of 75428 functions refused, and about 1% if only the macros that a pass sets count.

A run can also find bugs that no test hits. The first parse of the corpus found that a stray
`-continue` reached the dispatcher as `OP_NONE` (04c0ce574).

## Check a fix against the shape

A change to how a request finds, scans, removes, builds or answers from knowledge is checked against
the shape in `doc/docs/08-algorithms.adoc`, "The Shape It Converges To": its lines, and the rule that
the goal contains every CU whose references the answer reads. The lines are not listed here, so that
this cannot go stale.

Say which line of the shape the fix belongs to. If it belongs to none, or moves away from it, say so
before doing anything. A step that fits no line is a workaround, usually for the removal.

The shape may change or move. Check against its current text, not a remembered one.

The left-behind mark, the all-or-nothing strip and `stripChangedHeldHeaders()` each fixed one case
without the longer goal in view, and together they kept a server rebuilding 128 CUs on every request
(ADR-0035).

## On being redirected

The user has standing authority to interrupt and abort, and exercising it is cheap for them only when you don't resist. If the user flags that you're heading the wrong way, stop immediately — do not defend the thread, do not "almost have it," do not finish the current edit. Treat early correction as the most valuable signal in the session, not as friction. Some sessions are a sunk cost; when the user calls that, accept it without negotiation.

## The hard rule

If the user's last message did not ask for a code change, do not call Edit or Write. Reading, searching, planning, drafting in chat — unrestricted. Mutation requires an explicit request in the most recent turn. "Should I X?" waits for "yes." Agreement on a goal is not agreement on a fix.

This is checkable at the moment of the tool call; "be careful" is not.

## Project Principles

### No Time Estimates (#noestimates)

This is a hobby/OSS project. Do not use calendar time estimates.

Instead emphasize: **Value**, **Scope**, **Dependencies**, **Risk**

Use relative effort only: "smaller", "larger", "foundational"

### Test-Driven Development

**MANDATORY: No fix or feature without a failing test first.**
1. Before proposing or making a fix, ensure a test exists that demonstrates the bug
2. The test must fail **for the right reason** (the actual defect, not mock setup or compilation)
3. Only then apply the simplest fix that makes it pass
4. Update other affected tests only after the fix is proven

- Unittests are using Cgreen and are always run on build
- Systemtests are in `tests/test_<name>/` directories

### Unittests

- Using Cgreen
- Mock functions are defined in <module>.mock
- Mock files are included in the test
- Only a few, simple, module files are linked as is, defined in the Makefile

### System Tests

- Live in `tests/test_<testname>` directories
- Each directory needs a `.c-xrefrc` that is created automatically on `make` either from a local `c-xrefrc.tpl` or a common template if it doesn't exist
- `make clean` removes all generated files, such as the `.c-xrefrc` and the diskdb, so that the directory will be populated from afresh
- The existance of a `.suspended` file means the test will not be run when all system tests are run, it can still be run using `make` in the test directory
- Output is usually collected in an `output.tmp` that can be normalized to not fail on paths, lengths, dates etc.
- `output` is removed when it matches `expected`, so a remaining `output` means the test failed
- the test diff is designed to say "remove (`<`) this and insert (`>`) that to get the expected output"
- A `.suspended` file is a handover note. Its first line is the only one shown in test runs, so make it a headline starting with `Bug:` (wrong behaviour in something that exists) or `Missing:` (not implemented). After a blank line, explain the defect, its cause, the likely fix and anything to decide first, so someone without the conversation can pick it up. Remove it in the same commit as the fix.
- A new test that fails for the right reason, and that the fix will not turn green within a couple of runs, is suspended at once. The watchers then show green for the refactorings and helpers in between, and the fix's commit removes the `.suspended`.
- In a small test, a result missing references that should be there is a bug until proven otherwise. Before calling it one, check ADR-0013: references reachable only through an `extern` written in a `.c` file, without a shared header, are deliberately not followed.
- Use `sed -i.bak` in test Makefiles, not `sed -i`, which BSD/macOS sed reads differently.
- A preload or replacement file in a test directory must not end in `.c`, `.h` or `.y`, e.g. `source.c.edited`, not `source_v2.c`. The scan picks it up as part of the project, and it changes what the test sees.

## Build & Test Commands

```bash
make -C src                 # Development build with coverage
make -C src test            # Run quick tests
cd tests/test_<name> && make  # Run single test
```

Watch commands (usually already running), each logging to a file that a session
can read instead of building anything itself:
```bash
make -C src watch-for-unittests     # -> src/unittests.log
make -C src watch-for-systemtests   # -> src/systemtests.log
```

### Debugging System Tests

Most test Makefiles have a `trace` target that runs with `-debug -log=trace`. The trace log goes to the file specified in that target (usually `trace.log` or similar — check the Makefile). Use `make trace` then read the trace file.

## Architecture Overview

**Client-Server Model:**
- Emacs plugin (`editors/emacs/`) communicates with C backend (`src/`)
- Backend maintains symbol database in `.cx` files

**Key Subsystems:**
- Parsing: `c_parser.y`, `yacc_parser.y`, `yylex.c` (uses custom `byacc-1.9`)
- Symbols: `symbol.c`, `cxfile.c`, `reference.c`
- Refactoring: `refactorings.c`, `extract.c`
- Server: `server.c` handles 60+ operations

**Generated files (don't edit):** `*.tab.[ch]`, `lexem.[ch]`, `options_config.h`

## Commit Messages

```
[topic]: Brief summary

Optional detailed explanation.
```

Topics: `[fix]`, `[feat]`, `[refactor]`, `[test]`, `[docs]`, `[build]`

## Documentation

The term **'docs'** refers to Structurizr-based Asciidoc in `doc/docs/`, not markdown files.

Comments in the source name no backlog item, neither its number nor its name. The backlog
points at the code, since a comment's reference stays when the item is done.

`doc/backlog.md` is the exception, and it is not docs: it carries the *order* of the open
work and what each item waits for, with a pointer to the chapter, `.suspended` note or ADR
that describes it. Keep it thin, and update it when work lands or the order changes. It
sits outside `doc/docs/` on purpose — `!docs docs` in `doc/workspace.dsl` globs that
directory into the published guidebook.
