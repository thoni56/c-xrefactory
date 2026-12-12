# Backlog

What to work on next, and in what order.

The *descriptions* live in the guidebook (`doc/docs/`), in the `.suspended` notes and in
the ADRs. This file carries only the **order** and the **dependencies**, which are
recorded nowhere else. Keep it thin: one line per item plus a pointer. If an item needs a
paragraph, the paragraph belongs in its chapter, not here.

A few items have no repo home yet — they came out of a session and were never written
down. Those lines say where to start instead of pointing, and should shrink to a pointer
once the work gets a chapter, a test or a `.suspended` note.

A planned feature gets an item only once it has a place in the order. Until then
`11-planned-features.adoc` is the list. A GitHub issue is a home too, and its item links to
it, e.g. [GitHub issue #78](https://github.com/thoni56/c-xrefactory/issues/78). An issue gets an item only once it has a
place in the order. Until then the issue list is the list. A suspected bug is an investigation, and its title
says so. A red test makes it a bug, and a disproved one is deleted.

Ordering principle: first the one item that gates the most rows, then the chains that unblock, then bugs and
features. Relative effort only — no dates (#noestimates).

An item is a `###` heading with its number, its title and its name in backticks, e.g.
`` ### (#22) Index-based sessions `index-based-sessions` ``. A part of an item is a `####`
heading with a letter instead of the number. A Foundation item is a bullet, also with its
name last. A `Waits for:` line names what an
item waits for. An `After:` line names the one item it should preferably come after, an
order that can be skipped, and these make the themes trees. An order may be invented,
e.g. for a group of small bugs. An item with neither stands alone in the graph.
The docs build draws the dependency graph on every push, `Waits for` thick and dark and
`After` dashed and grey, linked at the end of this file. `utils/backlog_graph --check`,
run with the tests, fails if a name is unknown.

## 1. The foundational one

### (#3) Partition `options` by lifetime, in this sequence `partition-options`

Session / Project / Request,
one owner each, and a pure `parseCommandLine()`. `doc/docs/19-major-codebase-improvements.adoc` §17.3.
The roadmap's Setup Ladder says it gates the rows below it.
Setup reads the config twice: once with messages, and once more, silenced and still
without a pass, for its operands (`src/startup.c`, before `getAndProcessProjectConfig()`).
With the options partitioned, one read should do.

#### c. A change of pass does not reload the config `config-without-pass`

Both reads in
`loadProjectSettings()` are already without a pass, and a pass's options come through
`applyOptionSet()`, so the full reload on a change of pass (`initializeFileProcessing()`)
has nothing left to reload. Only the first load needs it. Takes
`test_cold_start_interrogates_compiler_once` off suspension. A first attempt also changed
three move function tests, for a reason not understood. §17.3 step 2.b.

#### d. `-D` is applied when a parse starts `defines-at-parse-start`

From `definitionStrings`, which takes
the config's defines out of the memory checkpoint. §17.3 step 2.c.

After: config-without-pass

#### e. Opening the output file and initialising file processing move into the dispatcher `side-effects-to-dispatcher`

The last side effects of option parsing. §17.3 step 2.d.

After: defines-at-parse-start

#### f. A rebuild keeps the request's options `rebuild-keeps-request-options`

Today the fast path of
`initializeFileProcessing()` copies `savedOptions` over `options`, and `parseFileWithFullInit()`
keeps only `cursorOffset`, `serverOperation` and, as stopgaps, `dumpSelection`
(`test_dump_after_a_rebuild`) and `index` (`test_completion_select_after_a_rebuild`). The
other way round, the `-getproject` lock copies all of `options` into `savedOptions`
(`src/cxref.c:1829`), so a request with no operation gets a `-getproject` answer (WSL, session
`d25255b8`, 2026-10-14). Solved once `savedOptions` holds only Session and Project.

After: side-effects-to-dispatcher

#### g. `ProjectConfig` grows, and gets `makeProjectConfig()` `project-config-constructor`

§17.3 step 1, one
field at a time. When it stops being a file-static singleton (`src/startup.c:42`), the
constructor returns `{.sourceDirs = NULL, .optionSets = makeOptionSets()}`, since both
are emptied today by code that frees first and is safe only because static storage is zeroed.

#### h. A typed `Request` for one operation `typed-request-pilot`

`OP_SEARCH` or `OP_ABOUT`, parsed and
dispatched end to end. §17.3 step 3. `inputFileName`'s request half goes here.

After: side-effects-to-dispatcher

#### i. Refactoring owns a `RefactoringRequest` `refactoring-request`

`refactoringOptions`,
`deepCopyOptionsFromTo(&options, &refactoringOptions)` and `beInteractive`'s
`localSavedOptions` go together. §17.3 step 4.

After: typed-request-pilot

### (#4) The Setup Ladder, in this sequence `setup-ladder`

Each small once the partition lands
(`doc/docs/10-roadmap.adoc`, Convergence: The Setup Ladder → Remaining):

#### b. The client stops sending `-p` on every request `client-stops-p`

ADR-0029: this is not tidying,
it is what re-enables `PPC_PROJECT_MISMATCH`, since `handleProject()`
(`src/cxref.c:1805`) returns on its first line when `options.project` is set and
never looks at the request's file
(`c-xref-send-data-to-process-and-dispatch`, `editors/emacs/c-xref.el:1922` — the
roadmap says 1925). Since `4717f231` a tripwire in `answerEditorAction()` warns
(log and bottom-warning) whenever `-p` would change the answer; in the server tests
it fired only where `-p` stood in for `-getproject`, and those now send
`-getproject`. What it still has to show is the client in daily use, which needs
the tripwire on `stable` or Emacs pointed at the repo's build. Goes with ADR-0030's split: `-openproject` parses nothing, and the
membership query may reparse a changed preload of a file in the project, but not
of one outside it. Once `-p` stops, membership is answered for real, and today's rule (the root as a prefix, or under `-I`) is
wrong both ways, so it waits for the project's extent;
With `-p` gone, `initializeFileProcessing()` (`src/startup.c`) can drop its "or a
different project" condition and its discovery branch, keeping only the locked one.
The lock already makes the config names the same, so today they guard only a request
with `-p` and no `-getproject` (WSL, session `d25255b8`, 2026-11-18).
`previousProjectConfigurationFile` is then nothing previous, only the project's config
file, set at `-getproject` and read by the config's change check and reload. It can
move into `ProjectConfig` (`project-config-constructor`) as a field, beside what
`lockedProject` says about the same project, where its name does not clash with the
locals called `projectConfigFileName`.

Waits for: adr-0029, project-extent

#### c. Project setup moves into the future `-openproject` `setup-into-openproject`

Discovery, config read, compiler
interrogation, snapshot load;
Then `initializeFileProcessing()` discovers nothing. Today it must skip the config
search once locked, since the search sets `autoDetectedProjectRoot` (`src/options.c`)
and so `cxFileLocation`. `initializeProjectContext()` has a copy of that discovery.
With the setup in the open, `projectWasOpen` in `callServer()` is true for every operation,
so `collectGoal()` adds the held CUs also on the first request after the open. Decide
first why they are in the goal (`held-cus-on-first-request`).
The base options stay in the project baseline, and a pass's options go on top from
`set[pass]`, as ADR-0037 relies on. If the base options leave the baseline, e.g. for
`set[0]`, which is collected but never applied today, then both `startCompilationUnit()`
and `startCompilationUnitForPass()` must apply `set[0]`.

Waits for: side-effects-to-dispatcher, adr-0030

After: held-cus-on-first-request

#### d. The assert that nothing before the future `-openproject` reads a project-scoped option `openproject-tripwire`

The
tripwire, as the disk-read assert was for Memory as Truth;

Waits for: setup-into-openproject

#### e. What a project consists of `project-extent`

ADR-0031 (accepted 2026-10-02). One definition of
*own* for scan and membership, *visible* through the include graph, *outside* saying
whether a project was found.
Pinned by three suspended tests: `test_server_refuse_project_switch`,
`test_getproject_listed_dir_outside_root`, `test_getproject_pruned_file`. The
membership query must stop registering its file first, which also unsuspends
`test_getproject_unknown_cu_under_include_path`.

The membership is answered by a new query request, and `-getproject` is left to bind
(ADR-0030). *Own* goes first, it is what discovery walks. Open: which *visible*.
ADR-0031 says included by an own file; ADR-0030 and the natural reading of `-I` say
every file under an `-I` directory, borrowed into the project. It depends on whether
switching stays an offer on *outside*, or becomes explicit, e.g. a Project → Switch that
asks for the root and sends `-openproject`. Only
`test_getproject_unknown_cu_under_include_path` depends on it (WSL, 2026-12-11).

`-get-membership` answers *own* and *outside*, nested configs included. ADR-0031 lets an
*outside* answer say whether discovery finds another project, so that the client can offer a
switch. That is left out until the switching is decided. Other tools do not switch, from
memory and not checked:
- clangd searches upward from each file for `compile_commands.json` and serves several
  databases at once. A file in none of them gets fallback flags.
- LSP leaves the roots to the client (`workspaceFolders`, `didChangeWorkspaceFolders`).
- Eglot starts one server per project, found by `project.el`, without a prompt.
- lsp-mode asks once to import a new root, remembers the answer, and adds the root to the
  same session.
One server per root, as in Eglot, needs no hint from the server: the client finds the root
by the same upward search. An explicit switch, as in lsp-mode, needs none either
(WSL, 2026-12-12).

Waits for: adr-0031

## 2. After XrefMode

### (#23) The diagnostics buffer reports unresolved includes, with a suggested `-I` `indexing-log-buffer`

`doc/docs/11-planned-features.adoc` (Diagnostics Buffer). What did not parse reaches
`*c-xref-diagnostics*` with its position, grouped by unit, and `next-error` visits it.
Left: the report of unresolved includes.

After: project-config-constructor

### (#68) An `LspMode`, and a sink for the messages `lsp-mode`

*no repo home yet.*
LSP sets `ServerMode` (`src/parsing.c:140`), a stop-gap for the `assert(options.mode)`
that are gone now, and nothing reads the mode any more. `Mode` becomes `ServerMode`
or `LspMode`, set once from argv (`startup-command-line`), and it replaces `cxrefProtocol`. A
check of the mode deep in the code is where packing is mixed into collecting. `src/commons.c` then sends messages to a sink
chosen at startup: `<log>` and `<analysing>` for `-server`,
`textDocument/publishDiagnostics` for `-lsp`, which replaces a document's diagnostics
as a reparse replaces a unit's group. The first case of what #25 needs.

### (#7) Decide, and enforce, what the startup command line may carry `startup-command-line`

*no repo home yet.*
Bigger than `c-xref file.c`, and it needs code, not just a decision. Once XrefMode is
gone the server takes no file at startup: every request names its own, and the same
parser serves both phases, so the question becomes which options are process-scoped at
all. The Setup Ladder's step 1 answers it in principle; this makes it concrete.
- Genuinely startup, on the evidence of what the client sends and what `main()` reads
  before anything else: the mode; the transport (`-o <answerfile>` —
  `editors/emacs/c-xref.el:1615`); logging
  (`-log=`, `-debug`, `-trace`, `-info`, `-errors`, `-warnings`, `-infos`, scanned in
  `main()` before the mode is even known); and `-statistics`. `-errors` means two
  things: the client wants parse messages (`src/commons.c`), and `main()` makes it the
  console log level. One of them should get a name of its own.
- Everything project-scoped — `-p`, `-I`, `-D`, `-optinclude` — belongs to
  the config and binds at the future `-openproject`, not here.
- **`-exactpositionresolve` goes, and each kind of symbol gets one rule.** The option
  changes link names (`src/semact.c`) and goes into the snapshot's check number
  (`src/cxfile.c`). A Rename decides which identity is right, and Off is right for some
  kinds, On for others:
  - A static in a header: Off, one symbol for all the CUs that include it. On gives one
    per CU, so a Rename changes the shared definition but the uses in one CU only. This
    settles the question in #14.
  - An `extern` in a block: Off, the link name is the bare name, i.e. the global. On
    makes it a symbol of its own, which a Rename of the global misses.
  - Struct, union and enum tags, and macros (`setGlobalFileDepNames()`): On, one symbol
    for each definition. Off joins unrelated definitions with the same name, e.g. two
    `struct node`, so a Rename of one renames both. On puts the line and column of the
    definition in the link name, so the name probably changes when lines are added
    above it. The rule needs an identity that does not.
  The best fit for a macro (`cxref.c:347`) exists only because Off joins the
  definitions, so it goes with that rule (`symbol-at-cursor-from-table`).
- **The mode is chosen from argv alone.** `main()` picks `-help`, `-lsp`, `-server` or
  `-about` by scanning argv, before any option is processed, so only `-server` runs the
  initialisations. That scan is where the check belongs: `-lsp`, `-about` and `-help`
  take nothing else, and `-server` takes the startup options above.
- Done: `c-xref -server file.c` is refused, `main()` reports the operand and exits
  (`tests/test_server_refuses_startup_file`), as `c-xref file.c` answers "No mode
  given" (`tests/test_options_mode_required`).
- **File arguments: none at startup, exactly one per request.** A request's only bare
  argument is the current buffer's file (`c-xref-server-call-on-current-buffer`,
  `editors/emacs/c-xref.el`), which may not exist on disk yet; other buffers travel as
  `-preload`. The server only enters it in the file table: the structure scan and the
  snapshot know the rest of the project, and goal and reach (ADR-0032) decide what to
  parse. Nothing walks a file argument any more: a request enters its file directly
  (`addRequestFileToFileTable()`), and the walk, with its backquoted commands and
  `dirInputFile()`, is gone, and an `-I` is one directory. Left: two
  operands in a request are not reported, which the operands `processOptions()`
  hands back make easy.
- `.c-xrefrc` also lists source directories, as its operands
  (`loadProjectSettings()`). Do not assume that list is legacy. What dies with `-p` is the
  *registry*: several `[project]` sections, each covering directories, one selected by
  name. Saying "these directories are also part of my project" is a different need and
  it survives — a project using a library you have the source for, which you want to
  navigate into, is not covered by `-I`, which only tells the preprocessor where to
  look. Auto-discovery gives you the tree under the config; anything outside it still
  has to be named. Likely home: the config, or the machine-specific sibling, since an
  external source tree is usually a local path.

### (#78) Each option carries its scope, and `processOptions` refuses one outside it `options-carry-scope`

*no repo home yet.*
Every source goes through the same `processOptions()` and every option is accepted
from all of them. The sources are three contexts: startup (`mainTaskEntryInitialisations()`),
project (the config read in `getAndProcessProjectConfig()`, `applyOptionSet()`, and an
`-optinclude`, which takes the context it appears in) and request (`initServer()`). These are #3's lifetimes, which `options.h`
already marks per field as SESSION, PROJECT and REQUEST.
`processOptions()` takes the context, and an option's entry states where it is allowed, e.g. a `-server` in
`.c-xrefrc` is reported with its position, as an unterminated quote is. #7 decides the
startup column. The replays in `loadProjectSettings()` and
`initializeFileProcessing()` are not a context, they go with #3.
Test first: an `options_tests.c` case where a request-only option in the project
context is refused (WSL, session `d25255b8`, 2026-10-25).

After: indexing-log-buffer

### (#62) Audit the docs, chapter by chapter `docs-audit`

Much of `doc/docs/` was
written while the batch modes and the disk database were the truth. Each chapter is
read against the code as it is and against the shape, "The Shape It Converges To" in
`08-algorithms`, and what is stale is fixed or becomes a line here.
`06-principles` first, e.g. the snapshot paragraph in "Reference Database and Parsing".
`16-code`'s server request flow, the dispatch tree with its line numbers, the Pass
1/2/3 entry refresh and `firstPass`, describes code that is gone.
`13-components`' Content Buffers, "Staleness Detection", compares `lastParsedMtime`
with the buffer's modification time; that field is gone, and a change is found by
its content token since ADR-0035/0036.
`bringHeldFilesUpToDate()` is named in `08-algorithms` ("Buffer-driven refresh" and the
call tree below it) and in `11-planned-features`' LSP Implementation Path, step 3; it
went in `86d9e9851`, when held CUs and siblings became one build list.

After: freshness-docs

## 3. Correctness, by (quiet × cheap)

### (#10) What a refactoring refuses, spelled out and tested `refactoring-refusals`

*no repo home yet.* Under ADR-0035 ghosts remain from the Variant-B gap
(`variant-b`). Missing references are
known, through out-of-date CUs, and a refactoring asks about them. Today rename and the parameter refactorings compare only
the name at each stored position (`precheckThatSymbolRefsCorresponds`,
`validateReferencePointsToFunction`, `src/refactory.c`). A ghost whose position still
reads the name passes: a declaration in a branch no longer taken, or the same name
belonging to another symbol after a change on disk, which rename then edits. Rename
of an included file has no precheck, and a marker not on an `#include` is skipped
silently. Only rename and delete parameter have refusal tests
(`test_rename_aborts_on_name_mismatch`, `test_parameter_delete_aborts_on_name_mismatch`),
and both fake the ghost by editing the snapshot; add and move parameter have none.
Write the contract down in the docs — per refactoring, what is refused, what is
asked, what is edited anyway — and pin it with tests that make their ghosts for real,
by changing a shared header on disk. The message "try re-saving the file" no longer fits. Found by
reading the code (Mac, session `05984816`, 2026-10-06), not tested.

Waits for: adr-0035

### (#111) Files that appear or vanish between requests are not seen `files-appear-vanish`

An accepted gap, `doc/docs/13-components.adoc` ("Design boundary"), to be looked at
again. Files are found only by the walk on the first request and on a config change,
by a request naming one, and by an include a scan or parse resolves. So a new CU that
nothing includes and no request names is missing until a restart, also from an
operation on a name, and nothing says so. Deletion is seen for CUs only:
`markMissingFilesAsDeleted()` at the walk, or when a CU is about to be built. A
deleted header loses its references (ADR-0036), but is not marked
deleted, so it stays in the file table and is saved in the snapshot, a file that does
not exist and has no references. Its includers' scan edges to it stay. Once setup moves into
`-openproject` the request loop sees only changes to files it knows, so "until a
restart" becomes "until the next open". One way to see both: a directory's
modification time moves when an entry is added, removed or renamed, so stamp the
directories the walk visits and list again those whose time moved; a vanished file is
a change. `06-principles` (New files and deleted files) and `08-algorithms` (Deletion
Detection) describe more than the code does (Mac, session `4839a129`, 2026-11-06).

### (#94) Investigate: which refactorings insert text copied from the server's buffer `inserted-text-loses-non-ascii`

*no repo home yet.* A loaded buffer has each multibyte character replaced by a space
(`convertUtf8()`, `src/encoding.c`), so that byte offsets are character offsets. Text the
server copies from its buffer into an insertion loses its non-ASCII characters. Move
Function's `extern` declaration is one, a block it moves is not (the client moves that).
Extract Function is not checked. Seen in a Move Function's comment (WSL, session
`d25255b8`, 2026-10-28).

### (#13) Token pasting trio `token-pasting-trio`

In this order — the later two assume the first
(`doc/docs/20-known-bugs.adoc`): `tests/test_token_pasting_numbers` (changes the
passing `test_collate_const_suffix_pasting`) → `tests/test_token_pasting_float` →
`tests/test_collate_hex_prefix_pasting` (touches how every number is lexed).

After: files-appear-vanish

### (#14) Header static: prototype and definition get different link names `header-static-link-names`

`setStaticFunctionLinkName` (`src/semact.c`); renames break the build today.
Every usage is named after the file it is written in, as `startup-command-line` decides
for a static in a header (`tests/test_static_declared_and_defined_in_header/.suspended`).

After: startup-command-line

### (#15) The other correctness bugs `correctness-by-cost`

Their order is not
known. Each has a `.suspended` note or a `20-known-bugs.adoc` entry,
or says it has no repo home yet:

#### b. A relative `-I` in `.c-xrefrc` resolves against the working directory of the server process `relative-include-path`

*no repo home yet* (`doc/c-xrefrc.man`), while a directory line resolves against
the config's directory and `-prune` against the root. With the config in
`tests/test_ffmpeg/ffmpeg`, `-Iffmpeg` found nothing and the absolute path did (WSL,
session `d25255b8`, 2026-10-09). Probably the config's general path rule that
ADR-0031 proposes for `-prune` should cover `-I` too. The same config had
`-prune ffmpeg/compat/atomics`, which with `ffmpeg/` as root names a directory that
does not exist, silently.
The cause is that the global `cwd` has two meanings in one request: `initCwd()` sets
it to the process's working directory, and only after `processOptions()` does
`reInitCwd()` (`src/startup.c`) make it the config's directory. The `-I` is
resolved in between. If `getcwd()` fails, `cwd` is `/` in that window, so relative
names resolve under the root. Resolving the config's relative paths against the
config's directory, not `cwd`, fixes both (Mac, session `05984816`, 2026-10-14).

After: adr-0031

#### g. GlobalUnused gives a false positive for statics in `.y` files `unused-yacc-statics`

`20-known-bugs.adoc`.

After: token-pasting-trio

#### h. Push by name when a name has several bindings `push-by-name`

`tests/test_browsing_push_by_name`. Needs the behaviour decided first.

After: unused-yacc-statics

#### j. The LSP server counts columns in bytes in opened documents and in code points in files from disk `lsp-position-encoding`

*no repo home yet* (`src/lsp_handler.c`, `src/editor.c`). A file read from disk
goes through `performEncodingAdjustments()`, which makes every UTF-8 sequence one
space, so its columns are code points. A `didOpen` text goes through
`loadTextIntoEditorBuffer()`, which copies it without that collapse, so its columns
are bytes (and CR LF stays). Observed: `/*å*/ int myFunction…` in a `didOpen` gives
the definition at character 11, which is bytes; code points would be 10 (Mac,
session `f5b5c93a`, 2026-11-19). The disk half cannot be observed yet, since a
definition is not found outside the opened document.
So the announced "utf-8" (columns in bytes, `243477d33`, which meant the file's
encoding) is true for every answer today, but it is not negotiated, and it turns
false once an answer comes from a file on disk. The announcement used to be outside
`capabilities`, where no client read it; fixed in `3cd114c26`.
Fix: `didOpen` collapses as a file read does, so every column is a code point; then
announce "utf-32" when the client offers it in `general.positionEncodings`, and
nothing otherwise, which means "utf-16" and agrees outside the astral planes.

After: lsp-mode

#### l. A UTF-8 identifier is split into pieces `utf8-identifiers`

*no repo home yet* (`src/encoding.c`). The encoding collapse makes each UTF-8
sequence one space, which keeps columns equal to the editor's character columns, but
in an identifier it ends the identifier: `int på;` is lexed as `p` and nothing, so a
wrong symbol `p` gets the references. gcc and clang accept UTF-8 identifiers. Inside
strings and comments the collapse is harmless. A fix needs a placeholder that the
lexer reads as an identifier character, still one byte per character, and a symbol
name that is not the placeholder for every non-ASCII letter. From reading the code
(Mac, session `f5b5c93a`, 2026-11-19), not tested.

After: lsp-position-encoding

### (#58) Investigate: the client asks for search result number 0 `search-result-line-zero`

Typing a search string gave `-search-goto=0` at once, twice, each time
after the question "N of M files need analysing" (WSL, 2026-10-13, the client on
`ac3f52e2`). After a push had analysed the files, the same search asked nothing and
listed one line. `c-xref-call-task-on-line` (`editors/emacs/c-xref.el`) sends the
line number from `count-lines`, which is 0 only in an empty buffer. Suspects: the
answer to the question dispatches the symbol list nested inside the first answer
(`c-xref-server-dispatch-wait-confirmation`), and the dialog's Enter or space is also
"go to" in the search results. The ERT harness (`check-elisp`) can drive it. The
server now answers 0 with an error naming the number
(`test_search_result_number_zero_is_answered`).
Needs designing first: the client has met questions only as answers, never in the
middle of a request it is still dispatching.

After: inserted-text-loses-non-ascii

### (#60) `#include MACRO` where the macro is `<...>` `include-bracket-from-macro`

The
header is not opened, so everything it declares is missing, e.g. FreeType's
`#include FT_FREETYPE_H`. The lexer makes one `STRING_LITERAL` of a `<...>` only right
after `#include` (`putIncludeString()`, `src/lexembuffer.c`); a macro body is ordinary
tokens. Join the tokens up to `>` into a header name (C11 6.10.2p4 leaves how to the
implementation; gcc joins their spellings). The tokens after `<` are not cut either,
as the `"..."` branch does, so they reach the parser as syntax errors
(`processIncludeDirective()`, `src/yylex.c`). `test_parsing_include_using_macro` pins
both; its two syntax errors go when this is fixed.

After: push-by-name

### (#69) Unconfirmed: Latin-1 that looks like UTF-8 is read as one character `latin-1-lookalikes`

*no repo home yet.*
`convertUtf8()` (`src/encoding.c`) takes a lead byte with its continuation bytes as
one character, so `å°` and one more byte in 0x80–0xBF, in Latin-1, become one space
and every position after it on the line is two characters early. Read a sequence that
would be an overlong or invalid code point as single bytes. A file that is not UTF-8
is not reported, it parses.

After: search-result-line-zero

### (#70) Investigate: selecting a completion says "selection out of range" `completion-select-out-of-range`

*no repo home yet.*
In `yylex.c`, half-way through an Add Parameter, `pre` and F8 listed 8 completions
over 16 lines. Enter on the last one, `previousLexemP`, sent `-completion-select=16`, which
is the right line. The answer was `selection out of range.`
`getMatchOnNthLine()` (`src/match.c`) counts wrapped lines and returns NULL only for an
empty list, so the session entry `selectCompletion()` found probably had no matches.
The completion request also got a syntax error at the cursor (858:45).

After: latin-1-lookalikes

### (#105) Investigate: a `.c` file that another file includes `included-c-file`

*no repo home yet.*
`isCompilationUnit()` decides by the file name, so an included `.c` is a CU. Building it
on its own removes the references its includer put there
(`removeReferenceableItemsForFile()` in `buildKnowledgeOfCU()`, `src/rebuild.c`). Find
out what the scan, the freshness check and a rebuild do with one, and pin it in a test.

After: completion-select-out-of-range

### (#71) A `'\n'` lexem has the next line's number `newline-position`

*no repo home yet.*
`handleNewline()` (`src/lexer.c`) puts the `'\n'` after the newline, and the blanks and
comments after it, have been read. Its column is where the line ended, its line is that
of the next lexem. A message at the end of a line lands on the line below, e.g.
`#if __has_include(` with nothing after it.

After: include-bracket-from-macro

### (#72) A malformed `#if` is reported twice `if-syntax-error-twice`

*no repo home yet.*
When `handleHasIncludeOperator()` (`src/yylex.c`) has reported what is wrong and
returns 0, `cppexp_yyparse()` adds "Syntax error on: `__has_include`"
through `styyerror()` (`src/semact.c`). The second message says nothing more.

After: newline-position

### (#122) A server waiting for a confirmation after the client failed `server-waits-after-client-error`

*no repo home yet.*
`ppcWaitConfirmation()` (`src/ppc.c`) reads stdin until it gets `-continue` or `-cancel`.
If the client signals an error while it shows the question, nothing answers, and the
next request's options arrive where the server expects the answer. Find out what the
server does then, and pin it in a test. Found on WSL, session `d25255b8`, when the
question could open beside the minibuffer (fixed in the client).
A case: `test_multipass` sends `-continue` after a search that asks nothing, so it
arrives as a request ("unknown option -continue"). It passes today, but with `OP_SEARCH`
out of `requiresProcessingInputFile()` the server stops on `log_fatal` in
`answerEditorAction()` for `OP_NONE`. Probably the request inherited `OP_SEARCH` before
(WSL, session `d25255b8`, 2026-11-22).

After: if-syntax-error-twice

### (#150) An `#ifdef` of an undefined macro is no reference `ifdef-undefined-macro-reference`

Rename Macro and Next miss an `#ifdef`, `#ifndef`, `defined()` or `#undef` that reads the
macro while it is undefined, e.g. a configuration macro that only some builds define.
An include guard's `#ifndef` gets its reference since b018e3d37.
`tests/test_rename_macro_in_ifdef_where_undefined/.suspended`.

### (#152) Investigate why the knowledge depends on where the project is `knowledge-depends-on-order`

A whole-tree parse of ffmpeg in two copies gave different references in 6145 items, with
the same c-xref. Examples are in `aacsbr_template.c`, a CU that `aacsbr.c` and
`aacsbr_fixed.c` also include. A file number is the slot of its full path in the file
table, so the copies build the CUs in different orders. Probably, the template's own build
removes the references that its includers added, when it comes after them. Not checked
(thoni64 (WSL), session `1b9c4a62`, 2026-12-09).

After: ifdef-undefined-macro-reference

### (#154) A `$` in a C identifier, as GCC allows `gcc-dollar-in-identifiers`

GCC takes `x$y` as one identifier. The lexer ends an identifier at a `$` outside a yacc
file (`isIdentifierCharacter()`, `src/id.c`), so `x$y` gives references to `x` and `y`.
GCC's `-fno-dollars-in-identifiers` turns it off, so it may need to be an option.

After: knowledge-depends-on-order

## 4. Performance, in strict dependency order

Roadmap → Optimization has the measurements: the cold-start PUSH and the whole-tree parse
of ffmpeg, the parse of each selected C project, and profiles of ffmpeg's parse
(2026-12-08 and 2026-12-09).

### (#16) Header-filtered sibling parsing `header-filtered-siblings`

A Push builds the request CU, and then only the CUs that reach a file declaring the
symbol at the cursor (`buildTheReachOfTheSymbolAtTheCursor()`). A cold-start Push on
ffmpeg went from 193 seconds to about 1 (10-roadmap → Optimization → Measured,
2026-12-10). The other operations on a symbol still build the siblings of the request
file. Each follows once `symbol-at-cursor-from-table` gives it the lookup.
`index-based-sessions` does the same for Next, Previous and Pop. A CU that includes the
declaring file only with `<...>` is missed, also when another header brings it in
(`scan-angle-includes`).
A cold Push shows two progress runs, one for the request CU and one for the reach
(`test_analysing_ends_with_done`). One run whose total grows when the reach is known is
probably the better look, like the time left for an install. That is still to decide.

After: symbol-at-cursor-from-table

### (#17) Extend the lightweight scan to `<...>` includes `scan-angle-includes`

Blocked on header-filtered
sibling parsing, or ubiquitous system headers drag in nearly every CU. Also removes
the cold-start double progress bar.
Measured on WSL, session `d25255b8`, 2026-11-06: in `tests/test_systemd`, 29 of about
7000 include lines name the project's own headers with `<...>`, 20 of them
`<libudev.h>`. `tests/test_ffmpeg` includes its own headers quoted, except `doc/examples`,
which includes `<libavcodec/avcodec.h>`: 16 references to `avcodec_open2` are missed there
(WSL, session `d25255b8`, 2026-11-22). cgreen's own
sources are the large case, `<cgreen/...>` throughout. Resolving `<...>` against the
`-I` directories only, not the compiler's, might leave the system headers out and
lift the block. Which headers are the project's own is `project-extent`'s question.

Waits for: header-filtered-siblings

### (#18) Lexing cache re-introduction `lexing-cache`

Cache each file's lexems, not the parser's state. Profile first, then one decoder and
whole files lexed. 19-major-codebase-improvements → One Lexem Interface, and Whole Files Lexed.

Waits for: scan-angle-includes

### (#19) Parallel parsing `parallel-parsing`

Last, and only if the three above leave `avcodec.h` (614 CUs) or
`internal.h` (1171 CUs) unacceptable. Global mutable parser state, a single CX arena
and a shared file table are the obstacles.

Waits for: lexing-cache

## 5. Features, by readiness

### (#85) Move Function asks about a `static` shared with what stays `move-shared-static`

Make it extern where it is, or move it and make it extern from the target.
11-planned-features → Move Function → A `static` shared with what stays.

### (#87) Move Function to New Module `move-to-new-module`

Create the target `.c` and the includes
the function needs, then make the ordinary move, which creates the header, so the refusal and the helpers come with it. Adding the module to the build, and a mock, may be the user's.
11-planned-features → Move Function → Next steps.

After: move-includes

### (#86) Extract Function passes an array declared in the region and used after it `extract-array-used-after`

Today it refuses (`refuseToReturnAnArray()`, `src/extract.c`), since a function can't return
an array. Move the declaration out of the region, before the call, and pass the array, as
when it is declared before the region (`char message[]` as a parameter). The refusal goes.
Test: `tests/test_extract_array_declared_in_region_used_after`.

### (#95) Extract gets its types right, in this sequence `extract-typing-ladder`

*no repo home yet.*
Each step starts from a red test.
1. Put Extract Variable's declaration before the statement: see "Extract Variable puts
   the declaration in the wrong place for some statements" in `20-known-bugs.adoc`.
2. Keep `volatile`, `restrict` and `_Atomic`, and the qualifiers on a pointer (`char *const`).
   The grammar maps them to QualifierNone (`src/c_parser.y`).
3. Extract Predicate, a `bool`, a case of step 5. It needs a marker for an expression, since
   `putRegionMarker()` (`src/lexer.c`) wraps the region in braces and a marked
   expression no longer parses.
   A region of statements that assigns a `bool` used after it already gives a `bool`
   function, e.g. `okToAnalyse()` in `src/server.c` (WSL session d25255b8, 2026-11-22).
   Until then, a region that is part of an expression should be refused with a message
   that says so. Today the parser recovers from the syntax error, and the result depends on
   what follows. In `referenceableItemsAt()`, Extract on the first two operands of
   `a && b && count < max` gave "jump to unknown label 'referenceableItemsAt.count'", since
   `&& count` after the end marker parses as GCC's `&&label` (thoni64 (WSL), session
   `1b9c4a62`, 2026-12-09).
4. Deduce the type of the expression. `prettyPrintType()` (`src/misc.c`) can print it.
5. Extract an Expression as a Function. Today that gives a void function and a
   statement call, and `isInExpression` (`src/extract.c`) is read but never set.
   [GitHub issue #28](https://github.com/thoni56/c-xrefactory/issues/28).

After: extract-array-used-after

### (#96) Extract Function declares the locals it returns through out parameters `extract-out-locals-declared`

When the region declares two or more locals used after it, the call site passes them by
address but no longer declares them. [GitHub issue #79](https://github.com/thoni56/c-xrefactory/issues/79).
Test: `tests/test_extract_locals_declared_in_region_used_after` (suspended).

To declare them at the call site is not enough when the region takes the address of one
of them. The function then copies the local out by value, and a pointer to it, or to
another local of the region, points into the function's stack frame after the call. Seen
when a test helper was extracted from `referenceableitemtable_tests.c` (WSL, session
`1b9c4a62`, 2026-12-08): `will_return(&first.next)` and `first.next = &second`, with
`first` and `item` copied out. Declare such a local before the call and pass it instead, as
#86 does for an array, or refuse. A new test needs a `&local.field` stored in another local
of the region.

After: extract-typing-ladder

### (#157) Extract Function offers to replace the other copies of the region `extract-replaces-duplicates`

The other copies of an extracted region are left as they were. In one session the second
copy was replaced by hand twice, for `itemsAt()` and `lookupFailed()` in `src/server.c`
(thoni64 (WSL), session `1b9c4a62`, 2026-12-10). [GitHub issue #78](https://github.com/thoni56/c-xrefactory/issues/78).

After: extract-out-locals-declared

### (#118) Inline Output Parameter `inline-output-parameter`

Removes the copies Extract Function
makes of a local it changes, `size_t length = *_length;` and `*_length = length;`, and uses the
pointer instead. 11-planned-features → Inline Output Parameter.
A real case: `readFileContent()` in `src/projectstructure.c`, done by hand (WSL session d25255b8).

After: extract-out-locals-declared

### (#119) Turn an output parameter into the return value `output-parameter-to-return`

For a function
with a single output parameter and no return value. 11-planned-features → Inline Output Parameter,
last paragraph.

After: inline-output-parameter

### (#121) Extract Function lets a region out by `return <constant>;` `extract-guard-return`

The first
case in 11-planned-features → Extract Function with Jumps out of the Region: a region that
is only left by `return <constant>;`, or `return;`, and has no result of its own. The new
function returns a `bool` and the call site does the `return`. A real case:
`editorbuffer.c:128`, the else-branch of `findOrCreateAndLoadEditorBufferForFile()`,
which `loadAllOpenedEditorBuffers()` (`editor.c:290`) duplicates (WSL session d25255b8).
The same holds for a single `break` or `continue`, as long as it is the only kind of
jump: the call site does that jump instead. A real case: the empty check in
`case OP_BROWSE_NEXT` (`cxref.c:1755`), which ends with a `break`.
And for a `goto` to a label outside the region. A real case: `setUpProjectIfNew()`
in `src/server.c`, extracted from `callServer()`, whose failure did `goto done`
(WSL, session `d25255b8`, 2026-11-22).

After: output-parameter-to-return

### (#140) Extract runs after the parse, as a query `extract-after-parse`

`actionsBeforeAfterExternalDefinition()` in `src/extract.c` calls `makeExtraction()` in the
middle of the parse, and its own comment says "all this extraction should be after
parsing". The parse would record the region and the function around it, and a
`parseForExtraction()` in `src/parsing.c` would hand that back, as the other queries do.
To find out first: are the references between the `cxMemory` indexes still there after the
parse? (WSL, session `a5892822`, 2026-12-01)

After: extract-guard-return

### (#144) The parameter refactorings and Inline Variable refuse a conditional in their region, in a project with passes `refactoring-guard`

Extract has the guard (`mayExtractDifferentlyInPasses()` in `src/refactory.c`,
`containsCppConditional()` in `src/cpp_conditionals.c`). Left: Inline Variable and the
parameter refactorings, with the regions in ADR-0037 (WSL, session `a5892822`, 2026-12-03).

After: extract-after-parse

### (#145) The guard refuses only on a macro that a pass sets `interim-pass-macros-only`

On the selected C projects the guard would refuse Extract in 6.4% of the functions, 16.5% of
the function lines, and up to 52% in jq. Counting only conditionals on platform macros, which
passes typically vary, gives about 1%. So the guard looks only at conditionals that name a
macro set by a `-D` in a pass section. Do it if the refusals annoy in practice. ADR-0037 has
the table (Mac, 2026-12-03).

After: refactoring-guard

### (#141) Extract compares what every pass would extract `refactoring-pass`

Extract, Inline Variable and the `parseFor...()` queries parse with no pass options. By
ADR-0037, Extract parses in every pass that sees the region, collects the edit each pass
generates, and refuses if they differ. That lifts the guard from #144 for Extract. The edit
is generated during the parse today, so `extract-after-parse` makes it easier. Inline
Variable and Move Function then go the same way (WSL, session `a5892822`, 2026-12-02).

After: refactoring-guard

### (#142) Parameter refactorings parse each place with no pass options `parameter-pass`

Add, Delete and Move Parameter find the definition and every call in all passes. Then
`getParameterPosition()` parses each place with no pass options, to find the argument. A call
that only pass 2 compiles is probably not seen, and the refactoring stops with "Can't get end
of parameter.". No test shows it yet, so write that first. Until `303f2cad6` (2026-11-16)
the parse ran in every pass and found such a call; that tidy lost the loop. By ADR-0037
`parseToTrackParameter()` loops over every pass that sees the call and compares the
argument's positions. If they differ, or no pass sees the call, it refuses before any edit.
ADR-0037 has an example, `func`, where parameter 1 is the same in both passes and parameter 2
is not. The `FATAL_ERROR` in `deleteParameter()` becomes that refusal's message (WSL, session
`a5892822`, 2026-12-02; history traced on the Mac, 2026-12-02).

After: refactoring-pass

### (#143) Rename edits a place that another pass sees as another symbol `rename-pass-agreement`

If `S` is a typedef for `struct A` in pass 1 and for `struct B` in pass 2, `p->x` is `A.x` in
one pass and `B.x` in the other. Renaming `A.x` probably edits `p->x`, and pass 2 no longer
compiles. Write the test first. Starting at `p->x` may select both symbols and be right, so
start from `A`'s definition. By ADR-0037 rule 2, Rename refuses when a place it edits also
has a reference to a symbol it does not rename. The references hold both, so no parse is
needed (WSL, session `a5892822`, 2026-12-02).

After: parameter-pass

### (#123) Inline Variable `inline-variable`

A declaration with an initializer, on a line of its own, is inlined, and Emacs offers it on
a local. It refuses a variable that is assigned again or whose address is taken, and puts
parentheses around an initializer with an operator or a cast. Left: a cursor on a use,
and a declaration that shares its line. Perhaps parentheses only where a use needs them,
e.g. not where the use is the whole condition of an `if`: `if (looksUp)` became
`if ((hasInputFile && looksUpTheSymbolAtTheCursor(...)))` in `callServer()` (thoni64 (WSL),
session `1b9c4a62`, 2026-12-10). 11-planned-features → Inline Variable.

After: extract-guard-return

### (#158) Move Parameter keeps the separators where they are `move-parameter-keeps-separators`

Move Parameter deletes the parameter and inserts it at its new place
(`moveParameter()`, `src/refactory.c`). Deleting the last parameter takes the separator
before it, so a wrapped list becomes one line, e.g. 124 characters for
`collectCUsReachingItems()` in `src/server.c` (thoni64 (WSL), session `1b9c4a62`,
2026-12-10). The arguments should move and the separators stay, so a comma and newline
after the 3rd stays after the 3rd. A pure function that rearranges the arguments from their
boundaries can be unit tested. The boundaries have to come from the parser, since a comma
can be inside parentheses or a macro. Today a parse gives the boundaries of one argument,
and a move parses three times at each site. The parser could record every argument's
boundaries in one parse, for Add and Delete Parameter too. Then each site gets one
replacement, the old list for the new.

After: inline-variable
### (#97) Rename in code that does not parse leaves occurrences behind `rename-partial-in-broken-code`

With the cursor on a declaration the parser still saw, only that occurrence is renamed,
with no warning. On a use it refuses, see `tests/test_rename_in_code_that_does_not_parse`,
whose `source.c` also shows this with the cursor on offset 66 (WSL session d25255b8).

### (#20) Take the client's "Remove References and Restart Server" back out `remove-references-stopgap`

It landed
2026-09-24 as a deliberate stopgap (`c-xref-project-remove-references-and-restart`,
`editors/emacs/c-xref.el`), because discarding the database is the standing remedy for
two unrelated symptoms: shadow occurrences after behind-the-back disk changes, and a
stale snapshot outliving a visibility fix (both in `doc/docs/20-known-bugs.adoc`). The
real work is making the database not need discarding — behind-the-back detection and
entry refresh are probably most of it,
and `index-based-sessions` dissolves another part. Remove the entry when they land, and check the
symptoms are gone rather than assuming it. One ghost stays under ADR-0035: that of
the Variant-B gap (`variant-b`).
1.10.0 announces the entry in `CHANGES.md`, so its removal needs a line there too.

Waits for: adr-0035

### (#22) Index-based sessions `index-based-sessions`

Dissolves stale-POP *and* lets an answer grow while you work. Roadmap → Memory as
Truth → Remaining. The design and its steps are in 11-planned-features → Index-based
Sessions, today's stack in 15-datastructures → Browser Stack. Step 1 is
`session-symbol-reach`, done for Next and Previous. Steps 2 to 4 are left. Before the request chain
(`symbol-at-cursor-from-table`, `header-filtered-siblings`),
since it decides what a push sees once those change what is built. It removes
`needsBrowsingStackRefresh`, which is set in only some of the places that change the
table and is cleared by the first session that reads it (stale-POP). With `session-symbol-reach` it answers
`held-cus-on-first-request` for Next, Previous, Pop and Re-push.

After: session-symbol-reach

### (#133) Selecting several symbols in the browser menu is hard to discover `browser-menu-selection`

The browser menu lists the symbols under the cursor and every other symbol with the same
name. Toggling more of them on makes Next walk them all. A user who does not know this
does not use it, and closes the menu when it appears. The rename's conflict dialog uses
the same browser, so this goes with the format of the conflicts in
`refactoring-own-stack` (WSL, session `d25255b8`, 2026-11-24).

After: refactoring-own-stack

### (#130) Other refactorings may leave sessions on the browsing stack `refactorings-leave-sessions`

The `OP_REFACTORY` case in `src/cxref.c` deletes the session of the request parse for every
refactoring. A rename deletes the sessions of its safety check in `makeSafetyCheckAndUndo()`.
The other refactorings push sessions too, with `pushReferences()` and `pushEmptySession()`.
Nobody has checked that a Pop after them goes back to the push. A test like
`test_pop_after_a_rename_returns_to_the_push` for each refactoring would show it
(WSL, session `d25255b8`, 2026-11-24).

After: rename-partial-in-broken-code

### (#117) After a refused or undone refactoring, a later one edited the wrong places `refused-rename-references`

Seen in daily use: a rename of `popReferenceOnly()` to the existing `popSession`, refused or
undone, then an Add Parameter on the wrong function, undone too. A later Add Parameter on
`popSession()` then edited the calls of `popReferenceOnly()`, 11 characters in, the length
of `popSession(`. So the table had references to `popSession` at those calls. One of the
edited files was a `.mock` (WSL, session `d25255b8`, 2026-11-23).
The safety check builds the edited CUs into the table before it undoes the edits, which
is the suspect. But three paths do not show it: a refused rename
(`test_refused_rename_keeps_the_references`), a rename undone and saved
(`test_undone_rename_keeps_the_references`), and a rename and an Add Parameter undone
without saving, followed by another Add Parameter
(`test_undone_refactorings_keep_the_references`). Not tried: a `.mock` among the edited
files, and the request between the undo and the Add Parameter that found no symbol.
The order of the steps is not known, so the next case needs a record of the requests.

After: rename-partial-in-broken-code

### (#128) A refactoring edits a buffer whose file changed on disk `refactoring-stale-buffer`

The client preloads only modified buffers, so for an unmodified open file the server
reads the disk and computes the edits for the disk's text. The client applies them to
the buffer. If the file changed on disk, the buffer is stale, and two things guard it
by accident. The precheck (`c-xref-server-dispatch-precheck`) fails if the offsets have
moved. Otherwise Emacs asks "changed on disk; really edit the buffer?" at the first
replacement. There `r` is right, `n` stops the refactoring halfway, and `y` edits the
stale text, so a save loses the change on disk. The client should check every buffer a
refactoring will edit before the request (`verify-visited-file-modtime`), and revert it
or refuse (WSL, session `d25255b8`, 2026-11-23).

After: refused-rename-references

### (#129) A request trace for daily use `daily-request-trace`

After a refactoring went wrong in daily use, the order of the requests was not known, so
it could not be reproduced (`refused-rename-references`). `-commandlog=<file>` writes each
request's arguments, and `-info` the builds and an "answered" line per request. Two
things are missing. The "answered" line could say what the answer did: the edits per
file, and the question if one was asked. And what only the client sees, an Undo, a save
or a No to a question, has to be logged by the client, with a time, so that it can be
read beside the server's log (WSL, session `d25255b8`, 2026-11-23).

After: refactoring-stale-buffer

### (#24) Retry the request that created the project `retry-creating-request`

Small, and it becomes first contact
with every new project once auto-discovery is the only way in.

### (#120) LSP follows an edited document, and answers across files `lsp-implementation-path`

11-planned-features → LSP Integration → Implementation Path, steps 2–4: the project
set up on `initialize`, `didChange`, `didSave` and `didClose`, and `definition` from
every file. Today only `didOpen` is handled, so an edited document is answered from
its opened text, and a definition outside it is not found.

After: lsp-mode

### (#25) LSP tiers 1–2 `lsp-tiers`

Code actions and `workspace/executeCommand` for extract, move
function and the parameter refactorings. Stubs exist: `handle_code_action`,
`handle_execute_command`, with `codeActionProvider` commented out in
`src/lsp_handler.c`. Keep tier 3 (custom methods + per-editor extension code) small.
First, the refactorings have to return their edits, so that a protocol can write
them. Today they write native protocol records as they go (`ppc…()` calls in
`refactory.c`, `extract.c` and `cxref.c`). The `assert(options.cxrefProtocol)` lines
roughly map where an operation depends on the native protocol, so keep them until then.

After: lsp-implementation-path

### (#26) Move Function next steps `move-function-next`

Smarter header placement and a preview.
11-planned-features → Move Function → Next steps.

After: move-shared-static

### (#99) Move Function removes the forward declaration in the source `move-removes-forward-declaration`

A `static` one left behind breaks the build. 11-planned-features → Move Function → Next steps.

After: move-function-next

### (#100) Move Function adds the includes the moved function needs to the target `move-includes`

Moving `waitForUserConfirmation()` into `src/ppc.c` needed `log.h` added by hand (2026-10-27).
11-planned-features → Move Function → Include management.

### (#101) Move Function declares the function for every caller, and only for them `move-header-for-callers`

A header is created also when the only caller is in the target, and only the source file
gets the include, not other files that call a function that wasn't static.

After: move-includes

### (#102) Move Function removes the extern from the source's header `move-removes-extern`

When the function was not static. 11-planned-features → Move Function → Remove extern declaration.

After: move-removes-forward-declaration

### (#103) Move Function takes a type that only moved code uses `move-takes-types`

A static
table moves along, but its `typedef` does not (`initTypeModifications()` into `src/type.c`).

After: move-removes-extern

### (#104) Where an API comment goes when a function moves `move-api-comment`

Today the comment goes
with the definition, and the extern in the header gets none. Open whether it belongs in the header.

After: move-takes-types

### (#147) Investigate whether a refactoring misses a symbol with another definition in an included file `refactoring-misses-other-definition`

A Delete Parameter on `saveReferencesToStore` left `src/cxfile.mock` behind, and the unit
build did not compile (Mac, session `3af59d00`, 2026-09-25). The mock is a second
definition of the function in an included file, and that is the suspect, not the mock
itself. It has not been seen since. It may have been transient, from before a request
parsed everything it needs to be up to date. Start with a test: `f.c` and `f.mock` define
`f()`, `f_tests.c` includes `f.mock`, delete a parameter of `f`. `safety-check-goal`
starts from almost the same test.

After: safety-check-goal

### (#134) Make Static `make-static`

Makes a function `static` when nothing outside its file refers to it, and removes its
declaration from the header. 11-planned-features → Make Static. It needs a full parse
first, since a refactoring can miss references today, e.g. from a `.mock`.

After: refactoring-misses-other-definition

### (#92) The refactoring dialog's help describes what the dialog offers `refactoring-help`

*no repo home yet.*
`c-xref-refactoring-documentation` (`editors/emacs/c-xrefdoc.el`) has no Rename Module or
Organize Includes, describes a Make Static Function Extern the dialog does not offer, and
Extract Function's example is Java. A test that every dialog entry (`c-xref.el`, the
`PPC_AVR_` list) has a help entry, and every help entry a dialog entry, finds the next one.

After: retry-creating-request

### (#82) The browser's Symbol Pane says which symbol each line is `browser-for-c`

A line is
`+  1/1  LIMIT`, so a macro `LIMIT` and a `static int LIMIT` in another file look the
same (`tests/test_menu_filter_levels`). In the Java version the pane was a class tree
and the class name told them apart (`c-xref-server-dispatch-classh-lines` in
`3b932e0e`). For C, give each line its kind and where it is defined, e.g.
`macro LIMIT a.h:1` and `static variable LIMIT c.c:1`. The server already sends
`type=`, the client drops it. The file of the definition is a new attribute.
Then the user manual's "where they're defined" is true.
Ideas for making the rest fit C:
- A macro defined in two headers is one entry with `drefn=2`, so the line could list
  both places, or the entry could be split by definition.
- Filter 1 differs from 2 only for an `#include`, so two levels, the symbol and every
  symbol with the name, are probably enough.
- Unused Symbols uses the browser as a plain list. A buffer like
  `*c-xref-diagnostics*`, with `M-g n`, is what it wants.
- It need not take the whole frame without a tree to show.
- Two passes can give two symbols at one position, e.g. `a.x` and `b.x`
  (`tests/test_push_where_two_passes_see_two_fields_shows_both`). The place of each
  definition tells them apart, and points to its `#ifdef` branch. Why there are two,
  i.e. which pass, is not kept: a reference has no pass, and the cursor parse that knows
  it goes with `symbol-at-cursor-from-table`.

After: refactoring-help

### (#27) Local config fragments: the config names, the fragment binds `local-config-fragments`

ADR-0034, proposed. Decide it, with where the fragment lives and the syntax of a
default. Then: expand defaults, report an unbound name, read the fragment before the
environment, and ignore the personal options in a config, with a warning.

After: project-extent

### (#28) Chapter 19 hygiene, opportunistically `chapter-19-hygiene`

Incremental `cxfile.c` cleanup,
hashtab → hashlist, split the editor module. Also "tags" in the elisp, the last of
the old wording: two docstrings in `c-xref.el` say the search "inspects the tags".

After: refactoring-misses-other-definition

### (#76) Extract the macro expansion module from `src/yylex.c` `macro-expansion-module`

§17.2.
`yylex.c` is 2794 lines. The macro stack, the macro arguments memory and the
expansions of the last lexem (`lastLexemExpansions`, `noteMacroExpansionsOfLastLexem()`)
now sit together at its top, under section comments. The plan in §17.2 is older than
that, and says 2353 lines, so check it against the code first (WSL, session
`d25255b8`, 2026-10-22).

After: chapter-19-hygiene

### (#29) Dump Reference Database `dump-reference-database`

`-dump=knowledge` answers from the
in-memory table (`src/dump.c`), one record per fact. The selection names which facts,
so a new kind of fact never changes the answer for an old one. Left are selections for
references and includes. With those, the about 45 tests that throw the protocol away
and read the snapshot written at exit with `cxref_reader`, mostly parsing and token
pasting, can compare the answer like the others, and a parser test stops also testing
the snapshot writer and a clean exit. Several selections in one request
(`-dump=knowledge,references`) when a test asks for two. A client command, so the
answer can be read in `*Messages*` without stopping the server. What it does not solve
is realising you need the dump before the state is gone. A rename missed
`clearPreloadedThisRequestFlags` in `src/editor.mock` (WSL, 2026-09-25), and the dump
taken afterwards had the reference, so it could not say whether the server knew it at
the time of the rename.

After: macro-expansion-module

### (#30) Read `-I` and `-D` from `compile_commands.json` `compile-commands`

*no repo home yet.* Nothing reads it today. CMake and Meson write one, and `bear`
makes one for Make. It decides whether a stranger's first project works without
learning `.c-xrefrc` (section 8). It also lists the CUs, so it could answer part of
`project-extent`.

After: local-config-fragments

### (#131) Unify Parameter Names `unify-parameter-names`

Gives a parameter one name in every declaration and definition of its function: the
header, a forward declaration, the definition and a mock. Today each is a symbol of its
own, and Rename changes only one. 11-planned-features → Unify Parameter Names.

After: move-parameter-keeps-separators

### (#138) Unused in Project finds a field of a struct defined in a header `unused-fields`

Four fields of `parsedInfo` in `src/proto.h` were unused, and Unused in Project did not
list them. `mapAddGlobalUnusedSymbolsToHkSelection()` in `src/cxref.c` needs a definition
in a compilation unit, and a field is defined where its struct is, usually a header. To
decide first: relax the rule for fields only, or for typedefs and enumerators too. Start
with a test: one used and one unused field in a header. (WSL session a5892822, 2026-12-01)

After: make-static

## 6. Developer tooling

### (#61) The `-yydebug` parse trace goes to the log `yydebug-to-log`

Byacc's skeleton
writes it with `printf` (`byacc-1.9/skeleton.c`), and in a server stdout is the sync
stream, so a client stops with `SYNCHRO PROBLEM`. It works only with the server driver
or from a shell. The trace gives states, not rule names; byacc's `-v` listing maps them.

After: dump-reference-database

## 7. Freshness as make (ADR-0032, ADR-0035, ADR-0036)

The `Waits for:` and `After:` lines give the order, also across the sections, and the
dependency graph draws it. "The Shape It Converges To" in `08-algorithms` has the shape the
request converges to.

Performance, from reading the code (Mac, session `05984816`, 2026-10-08): at equal
correctness the design costs the same or less. Parsing dominates, and what is parsed
follows the request rather than triggers: an edited header no longer parses up to the cap's
worth of includers at once, only the goal's. More is parsed only where the old answer was
incomplete (deeper reach, disk changes). The bookkeeping added — a `stat` per prerequisite, a
walk of the table per changed file — is small beside what goes. The risks are in the
implementation, and are noted in `cu-prerequisites`, `out-of-date`, `time-budget` and
`removal-cost`.

### (#115) Every parse of a CU parses it once for each pass `every-parse-all-passes`

A CU is started by whoever parses it, before `startParsingBuffer()`, from the project
baseline and that pass's options (`startCompilationUnitForPass()`). The refresh, the
request's own parse and `pushReferences()` loop over the passes. Extract, the
parameters, the bounds and the move target parse once, without a pass. Each needs a
test where its answer depends on a pass first, and with the second loop, "parse this
buffer in every pass" can become one function (WSL, session `d25255b8`, 2026-11-17).

After: index-based-sessions

### (#136) A macro is one symbol for each `#define` `macro-per-definition`

The rule for macros that `startup-command-line` decides for `-exactpositionresolve`.
Today a macro's link name is its name, so every `#define LIMIT` is one symbol, and a push
needs the best fit (`cxref.c:347`) to land on the `#define` the use expanded. With one
symbol for each `#define`, the use refers to it in the table, and the best fit goes. The
option's link name has the line and column, which change when lines are added above the
`#define`, so the identity has to be designed first. Tags take the same rule through
`setGlobalFileDepNames()`. A rename still changes every `#define` of the name, as it changes
a function and its mock, so Rename has to collect the symbols again.

After: every-parse-all-passes

### (#113) The symbol at the cursor is looked up in the table, not parsed for `symbol-at-cursor-from-table`

A Push looks up the symbol at the cursor in the table (`selectTheSymbolAtTheCursor()`,
`referenceableItemsAt()`). The other operations with a cursor still parse the request file to
find it, e.g. Push Only, Push and Call Macro, Available Refactorings and the refactorings.
They can use the same lookup, when the request CU is current.
The lookup alone does not serve Available Refactorings. It needs to know whether the
symbol is a function (`symbol->typeModifier` in `setAvailableRefactorings()`), and the
table does not keep that. Either the table gets it, or Available Refactorings keeps the
parse of the request CU, as Completion and Extract do. That is to decide.
A new refactoring that is offered only for some symbols adds to this. It needs a fact
about the symbol, and the table must keep it, or the parse stays.
Today the lexer finds the cursor during the parse (`lexer.c:448`), so these operations
parse the request file also when its knowledge is current, as ADR-0032 says they should not.
A refactoring parses the request file into the session `parseForTheAnswer()` pushes for
`OP_REFACTORY`, which a rename does not read; it parses the buffer again in
`pushReferences()` (WSL, session `d25255b8`, 2026-11-23).
A parse that needs only a point, e.g. the bounds, also selects the symbol at the
cursor, into the refactoring's browsing entry, since `needsReferenceAtCursor()`
decides both.

After: every-parse-all-passes

### (#153) A macro use gets its `#define` from the table `macro-use-from-table`

With one symbol for each `#define`, a lookup at a macro use finds the `#define` it
expanded. The request CU is then not parsed for a macro use, and the best fit
(`cxref.c:347`) goes. Until then the reach of a macro use is the CUs that reach any
`#define` of the name, which is more than needed but safe.

Waits for: macro-per-definition

### (#163) The snapshot keeps the locals `snapshot-keeps-locals`

ADR-0038, in two steps:
1. Done: in the load, a file whose number is not the one in the snapshot has changed. Its
   seen token is `unknownContentToken()`, which no content has
   (`test_a_file_with_another_number_after_a_restart_is_built_again`).
2. `writeReferenceableItem()` writes the locals too. Then
   `test_push_on_a_local_after_a_restart` should find the local in the table, without a
   parse.
Beside it, not needed: the snapshot loaded before the request file gets its number, which
removes the most common cause of a renumbering (Mac (Thomas-MBP-M1), session `f5b5c93a`,
2026-12-11).

### (#160) The selection at the cursor is a side effect of the build `build-selects-at-cursor`

The operations that find a symbol at the cursor parse the request CU with the cursor set,
and a Push does so when its lookup finds nothing. That parse is a
`PARSE_TO_CREATE_REFERENCES`, i.e. a build, and `handleFoundSymbolReference()` selects the
symbol at the cursor during it. The aim is that a build never answers: the target line is
always the lookup in the table, and a parse only builds. 08-algorithms → What an Answer
Reads.
Two cases make the lookup fail in a current CU:
- A local after a restart. The snapshot does not keep locals, so the knowledge is missing.
  ADR-0038 decides that the snapshot keeps them (`snapshot-keeps-locals`).
- A macro use, whose `#define` the table does not know. That is `macro-use-from-table`.
When both are done, the cursor branch in `handleFoundSymbolReference()` and
`stripRequestCU()` can go (Mac (Thomas-MBP-M1), session `f5b5c93a`, 2026-12-11).

Waits for: snapshot-keeps-locals, macro-use-from-table
After: symbol-at-cursor-from-table

### (#161) A directed parse is the request CU's build `directed-parse-writes-table`

`handleFoundSymbolReference()` adds the references of every parse to the table, also of a
directed parse, e.g. `PARSE_TO_GET_FUNCTION_BOUNDS`. Only `PARSE_TO_EXTRACT` skips the
files other than the buffer it parses.

For an operation that parses its request file and does not look up the symbol at the
cursor (`stripsItsRequestCU()`, `src/server.c`), that write is the build of the request
CU. `collectRequestCUForStripping()` (`src/rebuild.c`) marks the request CU as built and
removes its references, and the operation's own parse writes them again. So a directed
parse that stops early, or reads only a part of the buffer, leaves a CU that is current
with a part of its references. Extract and Move Function are such operations, and most
refactorings probably too.

In the shape the goal builds the request CU for every operation, as it does for Push
(`buildsItsRequestCU()`). Then a directed parse only adds what is there, and it need not
write at all. So the first step is to build the request CU in the goal for these
operations, one operation at a time, as #16 did for Push. When none strips,
`stripsItsRequestCU()` and `collectRequestCUForStripping()` go, and a directed parse stops
writing to the table. Extract (`spliceShadowCallback()`) and Move Function
(`findStaticsUsed()`) read the table after their directed parse, so check that they get
what they read from the build. 08-algorithms → What an Answer Reads (Mac
(Thomas-MBP-M1), session `f5b5c93a`, 2026-12-11).

After: symbol-at-cursor-from-table

### (#162) Investigate: a header deleted while no server runs keeps its references `deleted-header-keeps-references`

`markMissingFilesAsDeleted()` (`src/projectstructure.c`) marks only a CU that discovery did
not find. 08-algorithms → Deletion Detection gives the reason: a header can be absent
because it is generated, or outside the project tree. ADR-0036 covers the header anyway: a
file that vanished has changed, since `contentTokenOf()` gives the missing token, which is
not the seen token. `test_a_deleted_header_leaves_no_references` shows it within a session.
Left: a header deleted, or an extra `-I` or source directory moved, while no server runs.
The seen token comes from the snapshot, so the same rule should hold. A test across a
restart first. When it passes, a move of the project or of an extra directory heals by
itself, as a delete and a create (ADR-0038) (Mac (Thomas-MBP-M1), session `f5b5c93a`,
2026-12-11).

### (#164) Tests read file names from the snapshot without their length `snapshot-name-length`

A file record ends with `<strlen+1>:<name>` and no separator. In a single-file `.c-xref/db`
the first symbol record follows the last file record, so that line ends `source.cs`. c-xref
reads the name by its length. `utils/cxref_db.py` (`file_name_in()`) and `cxref_extract` do
too, since `31efa231`. 86 test Makefiles grep `.c-xref/db` instead, e.g.
`test_options_prune` filters with `\.c($|[^-])`, and `test_scan_skips_nested_config` trims
after `.c`. Options: a reader in `utils/` that lists the file names, for the tests to use; or
the writer ends a file record with a newline (a format change). Which test greps depend on
the `s` is not known (WSL, 2026-12-12).

After: project-extent

### (#165) Investigate: completion does not offer a static function `completion-misses-static`

Completing `hasCo` in `src/projectstructure.c` offered nothing, where `hasConfigFile()` is a
static function in the same file. It was new, and only in the edited buffer. Not known yet:
whether completion misses statics, or a symbol the table does not have yet. A test first: a
static function in a file, and completion of its prefix in the same file (WSL, 2026-12-12).

After: snapshot-name-length

### (#137) Investigate why Unused in Project parses the request file `unused-in-project-parses`

Unused in Project answers from the whole table (`answerPushGlobalUnusedSymbolsAction()`),
but it parses the request file in every pass (`processFile()`). It probably gets the parse
by accident: it opens a browsing session to show the symbols, and every operation that
does parses the request file. Nothing in its answer is known to need the parse: it skips
locals, and the request CU is current after the build. If nothing needs it, it joins
Search and Push by Name in `operationParsesRequestFile()`. A probe first: does any test
change without the parse? 08-algorithms → The Shape It Converges To → Answer (WSL,
session `a5892822`, 2026-11-30).

After: symbol-at-cursor-from-table

### (#139) Investigate why a rename flags the mock as a conflict `safety-check-goal`

Renaming `getDeclaration()` and two more in `src/parsing.c` renamed `src/parsing.mock` too,
but flagged the mock's references as conflicts, every time. Hypothesis: `safetyCheck()` in
`src/refactory.c` drops the references of changed files, then rebuilds only the held CUs.
The mock is no CU, and the `*_tests.c` that include it are not held, so its references do
not come back. The answer reads the mock, but the goal lacks its CUs. Start with a test:
`f.c` and `f.mock` define `f()`, `f_tests.c` includes only `f.mock`, rename `f`. 08-algorithms
→ The Shape It Converges To → Goal (WSL, session `a5892822`, 2026-12-01).
It does not happen every time. Renaming `isAnOwnListedDirectory()` in
`src/projectstructure.c` flagged `src/projectstructure.mock` once, where earlier renames in
the same file did not. `server_tests.c` and `cxref_tests.c` include the mock. Which of them
the server held is not known (WSL, 2026-12-12).

After: unused-in-project-parses

### (#116) The refactorings' push operations are session kinds `refactoring-session-kinds`

`OP_INTERNAL_PUSH_FOR_RENAME`, `_ARGUMENT_MANIPULATION`, `_USAGE_CHECK` and
`OP_INTERNAL_SAFETY_CHECK` are no longer requests. `pushReferences()` stores them as the
session's operation, and they decide the selection menu (`showSelectionMenu()`,
`isRenameMenuSelection()`). Rename and argument manipulation behave the same everywhere
and can be one. The `OP_INTERNAL_` prefix, and their place in `ServerOperation`, say
something else.

After: symbol-at-cursor-from-table

### (#135) A refactoring gets a stack of its own `refactoring-own-stack`

The browsing stack then holds only the user's pushes, so F11 and a refactoring no longer
free the popped sessions, and a refactoring cannot leave sessions on it
(`refactorings-leave-sessions`). The steps, and the open format of a rename's conflicts,
are in 11-planned-features → Index-based Sessions → A refactoring's own stack.

After: refactoring-session-kinds

### (#107) The macro path parses CUs that are current `cap-is-a-question`

For a cursor in a macro body, the parse of the request file goes on to parse up to
`MAX_CUS_TO_REPARSE` of the CUs that can expand the macro
(`collectCompilationUnitsExpandingTheMacro()`), also when they are current. A Push no
longer gets there, since it finds the items at the cursor in the table:
`test_every_cu_expanding_a_macro_is_parsed` has no macro parse in either push (thoni64
(WSL), session `1b9c4a62`, 2026-12-10). The operations that still parse at the cursor
still do (`symbol-at-cursor-from-table`). Skipping the loop for current CUs is probably
enough for them.

After: symbol-at-cursor-from-table

### (#35) A CU's prerequisites `cu-prerequisites`

The CU, its include closure and the project
config, put together where `out-of-date` uses them, the CU first. `Prerequisites`
(`src/freshness.c`) holds them for one request: the include graph and each file's
change time, asked for once. Left: the config's change time (`out-of-date`).

### (#36) The config as an input of `knowledgeIsOutOfDate()` `out-of-date`

It
replaces `markAllCompilationUnitsStale()`, and the zero sentinel goes. A config change
already removes every reference, and it is found by its content token, also across a
restart. The config is the
`.c-xrefrc` and its local fragment (ADR-0034, `local-config-fragments`), and its change time is the later of the
two.
Left until real use shows the cost (see `removal-cost`): `MAX_INCLUDE_CLOSURE` (1000)
has no measured reason, and evaluating change first, i.e. `stat` each known file once
and walk the reverse include graph to the CUs whose knowledge is older, costs in
proportion to what changed.

After: cu-prerequisites

### (#37) A request's target is found before its goal `request-target`

The target line of the shape: what a request is about decides its goal, reach(target).
An operation on a name has the whole project, which is done. A symbol at the cursor is
looked up in the request CU (`symbol-at-cursor-from-table`), and its reach is the goal
of a Push (`header-filtered-siblings`). The parts below are the other two targets. Done
when the parts and those two are. The `<...>` includes are `scan-angle-includes`.
08-algorithms → The Shape It Converges To.

#### a. Next, Previous, Pop and Re-push build the reach of the session's symbols `session-symbol-reach`

The target is the session's selected symbols, from the session on top or the one a Pop
goes to. Their reach is the CUs that include a file declaring them: the files from the
session's references, since a changed header loses its declarations in the table
(ADR-0035), and `collectCUsReaching()`. Next and Previous do this since `cfca3cb61`,
the request CU and the held CUs added (`held-cus-on-first-request`). Pop and Re-push
do not refresh yet. 11-planned-features → Index-based Sessions → Steps, step 1.

#### b. Completion, F11 and Extract build only the request CU `request-cu-target`

They answer about the place of the cursor, so the request CU is their target. Today
they get the reach of the request file, the siblings included.

After: session-symbol-reach

### (#124) The held CUs in the goal are there for the sessions `held-cus-on-first-request`

`collectGoal()` collects the out-of-date held CUs for every operation, but only if
`projectWasOpen`. What reads them outside the request's reach is the refresh of the
session on top of the browsing stack, since a session walks a copy of its references.
A first request has no session, so there is nothing to keep fresh, and no test fails
on the guard. Once a session reads the table, the held CUs either belong to a goal
for the sessions, or go, and `projectWasOpen` with them (WSL, session `d25255b8`,
2026-11-22).

Waits for: index-based-sessions

### (#125) An operation on a name asks about its whole goal `whole-project-goal`

The goal is on two lists. `buildList` is built without a question,
and has the held CUs that are out of date. `wholeProject` has the other
CUs that are out of date (`collectOutOfDateCUsNotIn()`), and the question counts only those.
With one list, the question counts the held CUs too, and a "no" leaves
them unbuilt. Which is right depends on why the held CUs are built (WSL, session
`d25255b8`, 2026-11-22).
A search from a file builds its request CU on the second list, since `OP_SEARCH`
is in `requiresProcessingInputFile()` (`processFile()` opens it, but does not parse it).
Taken out, the request is built with the reach instead, before the question: `test_a_search_from_a_file_asks_before_analysing_its_siblings`
asks about 130 of 131, `test_a_config_change_is_reloaded_once` shows two progress runs.
`time-budget` changes what the question counts.

Waits for: held-cus-on-first-request

### (#127) Modules follow the lines of the shape `modules-follow-the-shape`

`callServer()` calls one function for each line ("A Request, Step by Step" in
`08-algorithms`), and what each of them calls shows the modules it uses. `rebuild.c`
holds three lines, the removal, the goal and the build. `projectstructure.c` is discover and
scan, and `freshness.c` the prerequisites that the rest read. Look at it once the goal
is one step (WSL, session `d25255b8`, 2026-11-22).

After: whole-project-goal

### (#54) A request in a header is parsed through its includers `request-through-includers`

Never on its own (ADR-0032, amended 2026-10-11), as for a macro body. No includer
gives a message saying that no compilation unit includes the file. Includers that
are current are parsed only for the cursor, and need a bound.
`test_push_in_header_no_cu_includes` comes off suspension. Its header keeps the references
of the CU that no longer includes it, e.g. `header.h:1` in a reference list, which is
`variant-b` (thoni64 (WSL), session `1b9c4a62`, 2026-12-10).

After: header-filtered-siblings

### (#159) Investigate: more items at the cursor than `MAX_ITEMS_AT_THE_CURSOR` `items-at-cursor-cap`

`itemsAt()` (`src/server.c`) gets at most 100 items at a position. In
`test_every_cu_expanding_a_macro_is_parsed` 130 CUs each have their own `next` at one
position in a macro body, and the reach counts 100 ("Reach: 0 to build, 100 skipped").
The menu still shows 130, since the answer fills it by name. So the selection and the
reach probably miss 30, and a changed CU among them would not be built by a Push. Not
seen as a wrong answer yet: a test first (thoni64 (WSL), session `1b9c4a62`, 2026-12-10).
In the selected C projects, more than 100 items at one position in a project's own files
come only from macros that paste together function names. Each generated function has its
reference at the pasted token in the macro body. ffmpeg has 16 such positions, up to 866
items in `libavcodec/bit_depth_template.c`, and redis 2, up to 248 in jemalloc's `ctl.c`.
The other 11 have at most 66, e.g. tmux's `KEYC_` constants. Collation items are not
counted, since `itemsAt()` skips them. The system headers have up to 444, e.g. `math.h`'s
`__MATHCALL` (snapshots of a whole-tree parse with c-xref at `e5144d420`, same session).
A list that grows, or a count before the array, would remove the cap.

After: request-through-includers

### (#40) A time budget instead of the count `time-budget`

The count where
`needsConfirmationToAnalyse()` asks becomes a time budget, and the question gets an estimate. Browsing remembers a "no" for the session, an operation that edits
or works on a name is cancelled by it. Touches the client's question. Open: does a remembered "no" stop parsing, or only the asking, so
that each request still parses a budget's worth? Under ADR-0035 partial work adds up,
so the second is safe.
The estimate needs how many CUs are out of date in the whole project. That can be
found change first (`out-of-date`): `stat` every known file once and walk the reverse
include graph to the CUs. Then project-wide goals use that and the rest ask
`knowledgeIsOutOfDate()` per CU, with a test that the two agree for every CU.
The ask-or-not decision (`needsConfirmationToAnalyse()`) takes the budget and is
unit-tested on both sides of it. The budget is a user setting, so system tests use 0
(always asks) and unlimited (never asks), and none sit near the boundary.

After: out-of-date

### (#108) A CU that stops emitting into an unchanged header leaves its references there `variant-b`

What a CU emits into a header is the union over its passes, and it shrinks when the
preprocessor state on the way in changes: the CU itself, or a header included before
it but not by it, e.g. one that stops defining `FEATURE` (ADR-0035). Nothing about the header
changed, so nothing removes them. In `src/` what differs between includers is mostly
macro expansions (`doc/freshness-after-adr-0035.md`). Generations are one
option, and would need an ADR. `test_preprocess_edit_removes_ifdef_define` stays
suspended. A CU that stops including a header leaves its references there the same way,
which is what `request-through-includers` finds after its message (thoni64 (WSL), session
`1b9c4a62`, 2026-12-10). Measure how often it happens on the selected C projects first.

Waits for: adr-0035

### (#45) What removal costs `removal-cost`

`removeReferenceableItemsForFile()`
walks the whole table for a file that has references, before its build and once when it
changes. A file without references returns at once, which is every CU in a first parse.
So a request that sees many files change at once, e.g. after a `git checkout`, walks it
many times: 128 CUs on ffmpeg is 128 walks over 1.24 million references. One walk
for a set of files would do. A removed reference is also only unlinked, never freed
(`cxAlloc`), so every build leaves its CU's old references behind as dead memory.
For information: the table only answers exact identity, so other lookups walk all
of it. By file, the strip above. By kind, `buildIncludeGraph()` looking for the
include items, about 38 ms on a fully parsed ffmpeg, once per request. By name
only, `navigation.c` once per menu item. Per request on ffmpeg, 1376 `stat`s took
about 5 ms and 2434 include closures about 50 ms (WSL, session `d25255b8`,
2026-10-11).

Waits for: adr-0035

### (#41) The docs follow `freshness-docs`

*Out of date* replaces *Staleness* in
`06-principles`, and `08-algorithms` loses "Dual Semantics". In `06-principles`, the
part on why reparsing only a subset is safe also describes strip-then-reparse.
`08-algorithms` still describes the entry refresh as Pass 1, 2 and 3; "Freshness Is
Make, for the Goal" in `08-algorithms` is a start for its rewrite.
ADR-0036 (accepted 2026-11-11): in `06-principles` *Change time* goes, and *Saving /
persisting* says what the snapshot keeps of a held file (WSL, session `d25255b8`,
2026-11-10).
The include graph that a request takes now answers both directions, from the scan's
edges and the parse's include references. That makes
`22-insights` ("The include edges are inputs, not knowledge"), Pass 2's
Discovery in `08-algorithms` and `13-components.adoc:129` stale, since they describe a walk over `TypeCppInclude`
references in the table.

Waits for: adr-0035

## 8. Real users: installing and being found

Prepare the installation side whenever it suits; it depends on nothing above. Hold the
announcement until branch switching is safe, since a wrong rename after a `git checkout`
loses a first user. *No repo home yet* for any of these — discussed on WSL and on the
Mac (session `05984816`), 2026-10-07.

### (#46) A lean release build `release-build`

No coverage, no unit tests, only
`c-xref`. The generated parsers are committed, so `cc` and `make` are enough.

### (#47) The client and the server check a protocol version `protocol-handshake`

Once the elisp and the binary are installed apart they drift (MELPA builds HEAD, the
binary is whatever was built). On a mismatch the client offers to rebuild, rather
than failing in some later request. Until this is in, every upgrade path (el-get,
`load.el`) replaces the client and the server together, and the only user is the
maintainer, so a protocol or option change is made in one step: no transition, no
deprecation, an option the client stops sending is simply unknown afterwards.

### (#48) `M-x c-xref-install-server` `install-server`

Builds from source by
default, since every user of a C tool has a compiler; downloads a release binary as
the shortcut. The pattern of `pdf-tools-install` and `irony-install-server`. A binary
fetched by Emacs with `curl` is not quarantined by macOS Gatekeeper.

Waits for: release-build, protocol-handshake

### (#49) Tagged releases `releases`

Semver tags from `stable`, GitHub Releases
with binaries, and through the tags MELPA Stable. A Homebrew tap and an AUR package
are cheap once releases exist.

Waits for: release-build

### (#50) The elisp on MELPA `melpa`

The package without binaries, which MELPA
forbids; the server comes from `install-server`. `el-get` and `load.el` stay. This is
where the client and the server start to be installed apart.

Waits for: install-server, releases, protocol-handshake

### (#51) The README sells on its first screen `readme-first-screen`

A GIF or
asciinema of a parameter move across files; the Java section goes.

### (#81) The customizable options get names of today `customize-names`

Customize shows
"C Xref ..." and "C Xrefactory ...", since it makes its labels from the symbol names
(`c-xref-...` in `editors/emacs/c-xrefactory.el`). A group can get a `:tag`, but an
option is relabelled only by a rename, with `define-obsolete-variable-alias` so that
old settings still work. MELPA's `package-lint` probably wants one prefix, the
package's name, so the two go together (`melpa`).

### (#52) Announce `announce`

Positioned beside clangd, not against it: the
refactorings clangd does not have (parameters, move function, macros, Yacc). LSP
tier 2 (`lsp-tiers`) is the shape of that, with clangd as the main server; lsp-mode takes add-on
servers, eglot needs a look. EmacsConf, Sacha Chua's Emacs News, Show HN. A stranger's
first project working without configuration matters here, see `compile-commands` and
`retry-creating-request`.

Waits for: refactoring-refusals, install-server, readme-first-screen

### (#53) A Windows build `windows-build`

Most of the code is plain C. About 28
`__WIN32__` remnants from the original Xrefactory are there, unmaintained and untested
(`misc.c`, `commons.c`, `options.c`). The work is probably: file names (drive letters,
backslashes, case-insensitive names, i.e. `normalizeFileName()` and file identity, the
risky part), modification times with nanoseconds (`st_mtim` in `fileio.c`), the
compiler interrogation (`popen`, and MSVC's `cl` does not answer `-v -E`), and the
tests, which need make, bash and sed, and a CI job. A MinGW build under MSYS2 is
probably the shortest route. From reading the code (WSL, session `d25255b8`,
2026-10-11). Until then WSL works, but on files under `/mnt/c` each `stat` goes
through 9P to the Windows side, at about a millisecond each.

After: refactoring-catalogue

### (#73) Every known refactoring, with its status `refactoring-catalogue`

The catalogue is `doc/docs/12-refactoring-catalogue.adoc`. What is left: a link from each
Planned row to its section, which needs anchors in `11-planned-features.adoc` and
`21-refactoring-recipes.adoc`. And perhaps a count of what c-xrefactory can do in the
user manual or the README.

After: customize-names

## 9. Cgreen support

### (#132) Completion inside Cgreen's `when(` offers the parameters of the mocked function `cgreen-when-completion`

`expect(helper, when(count, ...))` is now a reference to `helper()`, so the server knows
the function. `when()` must name a parameter of the mock, and by convention the mock and
the real function have the same parameter names. Unify Parameter Names makes that
convention hold. The same knowledge lets a parameter rename also edit `when()` and
`mock()`. 11-planned-features → Names in stringized macro arguments.

After: unify-parameter-names

### (#148) Move Function adds a mock when a moved function becomes extern `move-adds-mock`

Moving a `static` function to another module makes it extern. In a project with Cgreen
mocks it then needs a mock in the target's `.mock`, and today the user writes it, e.g.
`popSession()` (WSL, session `d25255b8`, 2026-11-23).

After: cgreen-when-completion

### (#149) Unused in Project ignores Cgreen test functions `unused-ignores-cgreen-tests`

The runner calls a test function through `dlsym`, so nothing in the source uses it.
11-planned-features → Unused Detection: Exclude Patterns.

After: move-adds-mock

## Foundation

What the open items rest on, so that a `Waits for:` can name it. Not a record of what
was done.

- **ADR-0029: the project's identity is its root path** `adr-0029`
- **ADR-0030: opening a project and asking about a file are separate** `adr-0030`
- **ADR-0031: what files a project consists of** `adr-0031`
- **ADR-0035: a file's references are removed when its content changes** `adr-0035`
## Open questions that would reorder this

* **Who establishes the project — the client, every request, or the request's own file?**
  *ADR-0029 settles the identity half: the server binds to a root path, the `[section]`
  name stops being an identity, and `-p` goes so `handleProject()` reaches the
  comparison. What stays open is the gate below — which of the three hatches survives,
  and at what severity. Ties to item 7, which puts `-p` in the config rather than on the
  command line.* `callServer` (`src/server.c`) already derives everything from the
  request's input file — `initializeProjectContext`, snapshot load, scan, sibling parse —
  and only then does `answerEditorAction` (`src/cxref.c:1887`) refuse with
  `FATAL_ERROR` unless one of `options.xrefrc`, `lockedProject` or `options.project` is
  set. The gate sits downstream of all the work it might have saved: observed parsing 79
  sibling CUs and then failing. It is also inconsistent — measured on an isolated copy of
  `src/`, fresh server each time (Mac, session `7c731c79`, 2026-09-24):

  | | with `-p` | without `-p` |
  |---|---|---|
  | `-browse-push` | ok | FATAL |
  | `-browse-next` | FATAL | FATAL |

  The client sends `-p` on every request, so the third hatch should always hold; for
  `-browse-next` `options.project` is gone by dispatch time, and where it is lost was not
  traced. Three ways out: the client precedes every request with `-getproject` (ceremony,
  ~91ms warm); the client sends it once per server (fragile — the client restarts servers
  silently on crash and on Remove References, and cannot tell that it did); or the server
  locks implicitly from the first request's file and `-getproject` becomes only the
  "which project is this / switch project" query, with `PPC_PROJECT_MISMATCH`
  (`src/cxref.c:1824`) still enforcing one project per server. Removing `-p` (item 7)
  deletes one of the three hatches, so this has to be settled first or alongside.
  Separately: `FATAL_ERROR` is the wrong severity — a missing `-getproject` is a client
  protocol mistake, not a broken invariant, and killing the server turns it into a
  restart loop. `errorMessage` is what the convention asks for.

  What ADR-0029 adds: the third hatch does not merely "always hold", it *suppresses* the
  check. `handleProject()` returns on `options.project != NULL` before comparing
  anything, so `PPC_PROJECT_MISMATCH` and the client's "Switch to this file's project?
  (Server will restart)" prompt (`editors/emacs/c-xref.el:2366`) have been unreachable
  for as long as the client has sent `-p`.

* **ADR-0027 stays `Accepted`, not `Implemented`:** rename does not yet refuse from inside
  a macro body, and the menu is complete only up to the collection caps.
* **Outside this repo:** the external regression scripts still lack the orphan-test-dir
  filter that `utils/failing` got in `db064a2a` — a `tests/test_*/` with an `output` but
  no `Makefile` reads as a failure.

[Open the dependency graph](https://thoni56.github.io/c-xrefactory/backlog-graph.html),
drawn from the `Waits for:` lines above when a push reaches the docs site.
For changes not pushed yet, `make -C doc dist/backlog-graph.html` draws it locally.
