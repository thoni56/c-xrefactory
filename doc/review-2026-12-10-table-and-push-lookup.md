# Review: the table speedups and the Push lookup at the cursor

Mac (Thomas-MBP-M1), session `f5b5c93a`, 2026-12-10. A review of the 33 commits from
`ed51eb756` to `a19b7f465`, with corpus measurements before and after them. It keeps the
possible future actions. Updated on 2026-12-11 for the commits up to `5b2b0253a`.

## The measurements

The optimized build (`make prod` in a worktree), the selected C projects, user seconds.
User time changes less with load than wall time. Two runs of the older binaries, in two
jobs on the same afternoon.

| project | b51d08424, run 1 / 2 | b018e3d37, run 1 / 2 | 4267966ff |
|---|---:|---:|---:|
| ffmpeg | 561 / 605 | 489 / 531 | **145** |
| git | 128 / 127 | 70 / 72 | **53** |
| curl | 33.1 / 32.6 | 17.9 / 18.4 | **14.6** |
| libuv | 36.6 / 37.7 | 16.8 / 17.3 | 16.1 |
| nginx | 17.2 / 17.7 | 9.7 / 9.9 | 9.1 |
| sqlite | 15.0 / 15.2 | 9.7 / 10.1 | 7.6 |
| redis | 14.0 / 14.1 | 9.0 / 9.2 | 6.7 |
| tmux | 10.6 / 11.0 | 5.6 / 5.7 | 5.0 |
| all 13, run 2 | 876 | 681 | 265 |
| all except ffmpeg | 271 | 151 | 120 |

- b51d08424 is before the speedups of 2026-12-08.
- b018e3d37 has `log_log` and the include guard skip. They take about half from every
  project except ffmpeg.
- 4267966ff has the table changes (#151). They take ffmpeg from 531 s to 145 s. It is
  `a19b7f465` with one local commit, which a later rebase made `868ed0020`.
- ffmpeg's memory grew from about 195 MB to 230 MB. Probably `placeOfLastAdd`, 8 bytes in
  each item. Not checked.
- Two runs of one binary differ by up to 8% on ffmpeg and 2% on the others.
- The load went to 29 during the 4267966ff run, from something outside the job. Its wall
  times are high for that reason, e.g. libuv 26.8 s wall and 16.1 s user.
- git with `-DNO_OPENSSL` takes 67 s user instead of 151 s (development build). OpenSSL's
  headers are more than half of git's time.
- The header line of a result file names the checkout's HEAD, not the binary that ran.
  `utils/measure-corpus-parse` takes it from the checkout.

The result files are in `~/Utveckling/c-corpus/.tools/` on the Mac: `measure-*.txt`,
`measure2-prod-*.txt`, `tonight3.log` and `tonight4.log`.

## Quality

Good. Each behaviour has a test first, and the test names say what happens, e.g.
`test_a_push_on_a_current_cu_does_not_parse_it`. The commits are small, and a refactoring
is a commit of its own. Chapter 8 and the backlog change in the same commits.
`stripsItsRequestCU()` and `buildsItsRequestCU()` give the policy in `collectGoal()` names.

## Against the shape

The Push follows the target line. The request CU is made current first. Then the symbol is
looked up in the table. A parse happens only when the lookup finds nothing or a macro. That
is the cursor parse "only where it is needed". Chapter 8 says that the other operations
still strip and parse the request CU. The #151 changes are inside the build and remove
lines, and change no step. Nothing moves away from the shape.

## Possible actions

The first two are the ones to act on.

1. **`referenceableItemsAt()` walks every reference in the table.** Since `f025dd101` a
   Push calls it twice, through `itemsAt()`: once for the reach and once for the
   selection. On ffmpeg that is the whole table, twice. It is not measured. Measure a Push
   on ffmpeg first. A compare of the item's name before its references are walked would
   skip most of the walk. The identifier is at the cursor. The table's hash key is
   `linkName` and `includeFileNumber`, so a direct lookup by name is not possible. One
   lookup for both callers would also halve the cost.
2. **`placeOfLastAdd` points into the item's list.** It is safe while each unlink clears
   it. Today `removeReferencesInFile()` and `removeAllReferencesExceptIncludes()` do that.
   No other code unlinks from a table item. A menu copy (`menu->referenceable`) gets the
   pointer with the struct copy. It is not used there, but it is a trap for code that later
   adds to a copy. Index-based menus (`index-based-sessions`) would remove the copy, and
   with it this risk.
3. **`fileMayHaveReferences[position.file]` has no bounds check.** A reference with
   `NO_FILE_NUMBER` would write outside the array. No caller does that today, but an
   `assert` is free. `removeReferencesForFileExceptIncludes()` does not use the flag, as
   `removeReferencesForFile()` does. That is harmless.
4. **`referenceableItemsAt()` adds an item once for each visible reference at the
   position.** Only Extract allows two references at one position, so a Push does not get
   duplicates today. A `break` after the first match is simpler and faster. The cap of 100
   items is backlog #159 since `255b42ee9`.
5. **`positionOfTheCursor()` gives `NO_POSITION` for `cursorOffset == 0`.** A Push on an
   identifier at the start of a file parses instead. The answer is right, only slower.
6. **The comment "hack added for EncapsulateField" became an explanation of the best
   fit**, in `selectReferenceableAtCursor()`. EncapsulateField is gone, so the new text is
   better. That the best fit is the real reason is not checked with `git log -S`.
