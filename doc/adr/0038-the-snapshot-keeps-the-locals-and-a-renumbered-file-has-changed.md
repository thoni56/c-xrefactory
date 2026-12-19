# The snapshot keeps the locals, and a renumbered file has changed

Date: 2026-12-11

## Status

Accepted (2026-12-11)

Builds on [ADR-0032](0032-knowledge-is-rebuilt-like-make-rebuilds-targets.md) and
[ADR-0036](0036-a-change-is-a-difference-and-the-server-orders-what-it-saw.md)

## Deciders

Thomas Nilefalk (maintainer)

## Terms

Used beside those of ADR-0032 and ADR-0036.

- **Local**: an item with `VisibilityLocal`, e.g. a local variable, a parameter or a
  label. Its link name is its file number, line and column in hex, and its name, e.g.
  `2bde-93-16!z5`.
- **Renumbered** (of a file): its number in the file table is not the number the
  snapshot has for it.

## Where it fits

In the shape (`doc/docs/08-algorithms.adoc`, "The Shape It Converges To") this decides what
the knowledge of a current CU contains, for the *target* line, and adds one case to the
*changed* line.

## Problem Statement and Context

_In the context of_
- knowledge that is rebuilt like `make` rebuilds targets (ADR-0032). Freshness asks if the
  knowledge of a CU was made from the content its files have now. It does not ask what
  the knowledge contains,
- a Push that looks up the symbol at the cursor in the table, once the request CU is
  current (backlog `symbol-at-cursor-from-table`),

_facing the fact that_
- the snapshot does not write the locals (`writeReferenceableItem()`, `src/cxfile.c`),
  a rule as old as the code. It made sense when the `.cx` files were a cross-reference
  of the whole project for batch use. A local was of no use outside its CU,
- so a CU that the snapshot made current has less knowledge than a CU that a build made
  current. A lookup that fails in a current CU can mean "nothing there" or "a local after
  a restart", and the server parses the request CU to find out
  (`test_push_on_a_local_after_a_restart`, backlog `build-selects-at-cursor`),
- a local's link name has its file number in it, as text. A file number is the slot of the
  file's full path in the file table (`fileTableLookup()`, `src/filetable.c`). When two
  paths collide, the one that comes first takes the slot, and the other one gets a later
  slot. A deleted file keeps its slot to the end of the session, but the snapshot does
  not save it. The load adds the files in the order of their numbers. So a file that a
  deleted file pushed to a later slot gets its first slot in the next session. A file
  whose later slot wrapped to the start of the table does the same. The snapshot is loaded
  before any other file gets a number (`-openproject`, ADR-0030). The snapshot's mapping of
  numbers (`fileNumberMapping`, `src/cxfile.c`) does not reach the text of a link name,

_we propose to_
- write the locals to the snapshot,
- count a file as changed when the load gives it another number than the snapshot has,

_disregarding the fact that_
- the snapshot grows by about 1.8 times. On ffmpeg, the largest of the selected C
  projects, the load takes 0.4 s more and 51 MB more memory at each server start,

_because_
- then every current CU has the same knowledge, and freshness stays the only question,
- a lookup that fails in a current CU then means "nothing there", except for a macro use
  (backlog `macro-use-from-table`),
- a renumbered file is rare, and when it happens it is safest to rebuild what depends on
  it. The remove line and the build line do that already.

## Decision Outcome

The snapshot writes every item, the locals too. In the load, a file whose number is not
the one in the snapshot has changed. Its seen token is set to a token that no content
has, so the removal removes its references, as for any changed file (ADR-0036). The CUs
that reach it are then out of date, and a goal that contains them builds them.

The snapshot also records each item's visibility, local or global, from format 1.18.0.
Before, the load made every item global, which did no harm while the snapshot had no
locals. A local loaded as a global would be a second item beside the one a build adds,
since the table compares the visibility (Mac (Thomas-MBP-M1), 2026-12-17).

## Measured, 2026-12-10

The optimized build at `4267966ff` on the Mac (Thomas-MBP-M1), session `f5b5c93a`, with and
without the locals. A whole-tree parse of each project, then two loads of the snapshot it
wrote. A load is the same `-parse-all` again, which builds nothing.

| Project | Snapshot MB | Load, user s | RSS after load, MB |
|---|---|---|---|
| ffmpeg | 22.3 → 41.2 | 0.8 → 1.2 | 64 → 115 |
| git | 5.5 → 10.1 | 0.3 → 0.4 | 38 → 38 |
| redis | 5.0 → 8.0 | 0.2 → 0.3 | 38 → 38 |
| sqlite | 3.5 → 7.5 | 0.2 → 0.3 | 38 → 38 |
| curl | 3.7 → 5.7 | 0.2 → 0.2 | 38 → 38 |
| All 13 | 49.9 → 88.8 | | |

The parse time does not change, also with the saves every 100 CUs during the build
(`buildKnowledgeOfAll()`): ffmpeg 152.7 s and 157.2 s user, git 56.3 s and 54.3 s. Two runs
of one binary differ by up to 8% on ffmpeg. ffmpeg's snapshot has 220,830 locals.

## Consequences and Risks

**Benefits:**
- A CU that is current has the same knowledge, from a build or from the snapshot.
- After `macro-use-from-table`, the parse as a fallback for the lookup at the cursor can
  go, and with it the selection during a build (`build-selects-at-cursor`).
- A renumbered file cannot give a local a wrong link name.
- A move of the project, or of an extra source or `-I` directory, is a delete and a create
  of files, which the server handles already (ADR-0036).

**Costs:**
- About 1.8 times the snapshot, and on ffmpeg 0.4 s and 51 MB more at each start.
- A server that has loaded the snapshot holds the locals of every CU. A server that has
  built every CU holds them already.
- A file that a deleted file or a wrap pushed out of its slot is built again in the next
  session, also when nothing else changed.

**Risks:**
- A project an order of magnitude larger than ffmpeg, e.g. the Linux kernel, could have a
  snapshot of about 400 MB and a load of some seconds. Measure such a project before
  relying on this there.
- The snapshot is saved every 100 CUs during a build, before the answer. The save is
  larger, but the measurement includes it.

**Revisit if:**
- a project an order of magnitude larger than ffmpeg is to be supported,
- the snapshot is loaded per file, on demand. Then a CU's locals come with its knowledge,
  and the question goes away.

## Considered Options

- **The locals in the snapshot, and a renumbered file has changed** — chosen.
- **A fact for each CU, "its locals are in the table"**, which a build sets and a load
  does not. The lookup builds a current CU whose locals are not there. A smaller
  snapshot, but a second fact beside freshness, which every reader of the knowledge must
  know.
- **The locals in the snapshot, with the path in the link name**, as for a static
  (`setStaticFunctionLinkName()`, `src/semact.c`). No renumbering check is needed, but about
  4 MB more on ffmpeg, and outside the project root the path is only the simple file name,
  which two headers can share.
- **The snapshot is removed when the project root moves.** Does not cover a moved extra
  directory, or a renumbering without a move.
- **The snapshot is loaded before the request file gets its number.** Removes the most
  common cause of a renumbering, but not all of them. It can come beside the chosen option.
  `-openproject` does this: it loads the snapshot and adds no file to the file table
  (WSL, session `1b9c4a62`, 2026-12-19).

## Origin

Discussed on the Mac (Thomas-MBP-M1), session `f5b5c93a`, 2026-12-11, while writing what an
answer reads into chapter 8. That a lookup in a current CU can fail for a local showed that
the knowledge of a current CU is not always the same. Thomas asked whether freshness is
about the state of the knowledge and not its content, and chose the snapshot with locals
for the simpler concept. He found that a move of the project changes the file numbers, and
that a move is a delete and a create. He proposed that a renumbered file counts as changed,
whatever the cause.
