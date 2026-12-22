#include "projectstructure.h"

/* Unittests */

#include <cgreen/cgreen.h>
#include <cgreen/constraint_syntax_helpers.h>

#include "log.h"

#include "commons.mock"
#include "contenttoken.mock"
#include "editor.mock"
#include "editorbuffer.mock"
#include "fileio.mock"
#include "filetable.mock"
#include "globals.mock"
#include "misc.mock"
#include "yylex.mock"


static void given_project_files(StringList *files) {
    expect(listFilesInDirectory, will_return(files));
    /* the walker classifies each entry; given_project_files entries are all
     * plain files (a subtree test uses given_directory instead) */
    for (StringList *f = files; f != NULL; f = f->next)
        expect(isDirectory, when(fullPath, is_equal_to_string(f->string)), will_return(false));
}

/* Single-level lister contract (Option A): describe one directory level.
 * Ordered expects - cgreen matches each mocked function's calls FIFO - so the
 * given_directory / given_is_directory calls in a test must be declared in the
 * order the walker visits (depth-first, listing order, prune-check first). A
 * pruned dir is expressed by simply NOT declaring it: any descent into it then
 * surfaces as an unexpected listFilesInDirectory call. Pure filesystem - knows
 * nothing about prune policy; that arrives via the prunePaths argument. */
static void given_directory(char *dir, StringList *entries) {
    expect(listFilesInDirectory, when(dirPath, is_equal_to_string(dir)),
           will_return(entries));
}
static void given_is_directory(char *path, bool isDir) {
    expect(isDirectory, when(fullPath, is_equal_to_string(path)),
           will_return(isDir));
}

static void given_no_buffer_held_for(char *path) {
    expect(getOpenedAndLoadedEditorBuffer, when(name, is_equal_to_string(path)),
           will_return(NULL));
}

static void given_cu_with_content(char *path, int fileNum, char *content) {
    expect(isCompilationUnit, will_return(true));
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string(path)),
           will_return(fileNum));
    given_no_buffer_held_for(path);
    expect(openFile, when(fileName, is_equal_to_string(path)),
           will_return((FILE *)1));
    expect(startScanOf, when(fileNumber, is_equal_to(fileNum)));
    expect(readFile, will_set_contents_of_parameter(buffer, content, strlen(content)),
           will_return(strlen(content)));
    expect(readFile, will_return(0));
    expect(closeFile);
}

static void given_cu_without_includes(char *path) {
    expect(isCompilationUnit, will_return(true));
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string(path)));
    given_no_buffer_held_for(path);
    expect(openFile, will_return((FILE *)1));
    expect(startScanOf);
    expect(readFile, will_return(0));
    expect(closeFile);
}

static void given_include_resolves_when(bool alreadyScanned, char *includeName, char *dir,
                                        char *resolvedPath, int includedFileNum, int includerFileNum) {
    expect(directoryName_static, will_return(dir));
    expect(normalizeFileName_static, when(name, is_equal_to_string(includeName)),
           will_return(resolvedPath));
    expect(fileExists, when(fullPath, is_equal_to_string(resolvedPath)),
           will_return(true));
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string(resolvedPath)),
           will_return(includedFileNum));
    expect(addScannedInclude, when(includerFileNumber, is_equal_to(includerFileNum)),
           when(includedFileNumber, is_equal_to(includedFileNum)));
    expect(hasBeenScanned, when(fileNumber, is_equal_to(includedFileNum)),
           will_return(alreadyScanned));
}

/* A header seen for the first time, which the scan then also scans */
static void given_include_resolves(char *includeName, char *dir, char *resolvedPath,
                                   int includedFileNum, int includerFileNum) {
    given_include_resolves_when(false, includeName, dir, resolvedPath, includedFileNum, includerFileNum);
}

/* The include is still recorded, but the header is not scanned again */
static void given_include_resolves_to_scanned(char *includeName, char *dir, char *resolvedPath,
                                              int includedFileNum, int includerFileNum) {
    given_include_resolves_when(true, includeName, dir, resolvedPath, includedFileNum, includerFileNum);
}


static void given_header_with_content(char *path, char *content) {
    expect(hasBeenScanned, will_return(false));
    given_no_buffer_held_for(path);
    expect(openFile, when(fileName, is_equal_to_string(path)),
           will_return((FILE *)1));
    expect(startScanOf);
    expect(readFile, will_set_contents_of_parameter(buffer, content, strlen(content)),
           will_return(strlen(content)));
    expect(readFile, will_return(0));
    expect(closeFile);
}

static void given_header_without_includes(char *path) {
    (void)path; /* order of header scanning is not guaranteed */
    expect(hasBeenScanned, will_return(false));
    expect(getOpenedAndLoadedEditorBuffer, will_return(NULL));
    expect(openFile, will_return((FILE *)1));
    expect(startScanOf);
    expect(readFile, will_return(0));
    expect(closeFile);
}

Describe(ProjectStructure);
static ContentToken diskToken = {.hash = 7};

BeforeEach(ProjectStructure) {
    log_set_level(LOG_ERROR);
    always_expect(contentTokenOf, will_return(&diskToken));
    always_expect(editorContentTokenOf, will_return(&diskToken));
}
AfterEach(ProjectStructure) {}

Ensure(ProjectStructure, lightweight_scan_adds_nothing_for_empty_project_directory) {
    given_project_files(NULL);
    never_expect(addFileNameToFileTable);
    never_expect(addScannedInclude);

    scanProjectForFilesAndIncludes("/empty/dir", NULL, NULL, NULL);
}

Ensure(ProjectStructure, lightweight_scan_adds_only_file_for_cu_without_includes) {
    given_project_files(newStringList("/project/source.c", NULL));
    given_cu_without_includes("/project/source.c");
    never_expect(addScannedInclude);

    scanProjectForFilesAndIncludes("/project", NULL, NULL, NULL);
}

Ensure(ProjectStructure, lightweight_scan_adds_scanned_include_for_single_include) {
    given_project_files(newStringList("/project/source.c", NULL));
    given_cu_with_content("/project/source.c", 1, "#include \"header.h\"\n");
    given_include_resolves("header.h", "/project", "/project/header.h", 2, 1);
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/header.h")),
           will_return(2));
    given_header_without_includes("/project/header.h");

    scanProjectForFilesAndIncludes("/project", NULL, NULL, NULL);
}

Ensure(ProjectStructure, lightweight_scan_adds_scanned_includes_for_multiple_includes) {
    given_project_files(newStringList("/project/source.c", NULL));
    given_cu_with_content("/project/source.c", 1,
                          "#include \"alpha.h\"\n#include \"beta.h\"\n#include \"gamma.h\"\n");
    given_include_resolves("alpha.h", "/project", "/project/alpha.h", 2, 1);
    given_include_resolves("beta.h", "/project", "/project/beta.h", 3, 1);
    given_include_resolves("gamma.h", "/project", "/project/gamma.h", 4, 1);
    /* Worklist is reversed: gamma, beta, alpha */
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/gamma.h")),
           will_return(4));
    given_header_without_includes("/project/gamma.h");
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/beta.h")),
           will_return(3));
    given_header_without_includes("/project/beta.h");
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/alpha.h")),
           will_return(2));
    given_header_without_includes("/project/alpha.h");

    scanProjectForFilesAndIncludes("/project", NULL, NULL, NULL);
}

Ensure(ProjectStructure, lightweight_scan_scans_multiple_cus_independently) {
    given_project_files(newStringList("/project/main.c",
                        newStringList("/project/util.c", NULL)));
    given_cu_with_content("/project/main.c", 1, "#include \"main.h\"\n");
    given_include_resolves("main.h", "/project", "/project/main.h", 2, 1);
    given_cu_with_content("/project/util.c", 3, "#include \"util.h\"\n");
    given_include_resolves("util.h", "/project", "/project/util.h", 4, 3);
    /* Worklist is reversed: util.h first, then main.h */
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/util.h")),
           will_return(4));
    given_header_without_includes("/project/util.h");
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/main.h")),
           will_return(2));
    given_header_without_includes("/project/main.h");

    scanProjectForFilesAndIncludes("/project", NULL, NULL, NULL);
}

Ensure(ProjectStructure, lightweight_scan_handles_include_split_across_buffer_boundary) {
    /* First read ends mid-line: "#include \"hea", second read has: "der.h"\n" */
    char *chunk1 = "#include \"hea";
    char *chunk2 = "der.h\"\n";

    given_project_files(newStringList("/project/source.c", NULL));
    expect(isCompilationUnit, will_return(true));
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/source.c")),
           will_return(1));
    given_no_buffer_held_for("/project/source.c");
    expect(openFile, will_return((FILE *)1));
    expect(startScanOf, when(fileNumber, is_equal_to(1)));
    expect(readFile, will_set_contents_of_parameter(buffer, chunk1, strlen(chunk1)),
           will_return(strlen(chunk1)));
    expect(readFile, will_set_contents_of_parameter(buffer, chunk2, strlen(chunk2)),
           will_return(strlen(chunk2)));
    expect(readFile, will_return(0));
    expect(closeFile);
    given_include_resolves("header.h", "/project", "/project/header.h", 2, 1);
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/header.h")),
           will_return(2));
    given_header_without_includes("/project/header.h");

    scanProjectForFilesAndIncludes("/project", NULL, NULL, NULL);
}

Ensure(ProjectStructure, lightweight_scan_ignores_angle_bracket_includes) {
    given_project_files(newStringList("/project/source.c", NULL));
    given_cu_with_content("/project/source.c", 1, "#include <stdio.h>\n");
    never_expect(addScannedInclude);

    scanProjectForFilesAndIncludes("/project", NULL, NULL, NULL);
}

Ensure(ProjectStructure, lightweight_scan_recognises_indented_include) {
    given_project_files(newStringList("/project/source.c", NULL));
    given_cu_with_content("/project/source.c", 1, "  #include \"header.h\"\n");
    given_include_resolves("header.h", "/project", "/project/header.h", 2, 1);
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/header.h")),
           will_return(2));
    given_header_without_includes("/project/header.h");

    scanProjectForFilesAndIncludes("/project", NULL, NULL, NULL);
}

Ensure(ProjectStructure, lightweight_scan_recognises_space_between_hash_and_include) {
    given_project_files(newStringList("/project/source.c", NULL));
    given_cu_with_content("/project/source.c", 1, "#  include \"header.h\"\n");
    given_include_resolves("header.h", "/project", "/project/header.h", 2, 1);
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/header.h")),
           will_return(2));
    given_header_without_includes("/project/header.h");

    scanProjectForFilesAndIncludes("/project", NULL, NULL, NULL);
}

Ensure(ProjectStructure, lightweight_scan_scans_only_compilation_units) {
    given_project_files(newStringList("/project/main.c",
                        newStringList("/project/parser.y",
                        newStringList("/project/header.h",
                        newStringList("/project/readme.txt", NULL)))));

    given_cu_without_includes("/project/main.c");
    given_cu_without_includes("/project/parser.y");
    expect(isCompilationUnit, will_return(false)); /* header.h */
    expect(isCompilationUnit, will_return(false)); /* readme.txt */

    scanProjectForFilesAndIncludes("/project", NULL, NULL, NULL);
}

/* Transitive include scanning tests */

Ensure(ProjectStructure, lightweight_scan_scans_header_includes_transitively) {
    /* source.c → header.h → deep.h */
    given_project_files(newStringList("/project/source.c", NULL));
    given_cu_with_content("/project/source.c", 1, "#include \"header.h\"\n");
    given_include_resolves("header.h", "/project", "/project/header.h", 2, 1);

    /* Phase 2: header.h popped from worklist */
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/header.h")),
           will_return(2));
    given_header_with_content("/project/header.h", "#include \"deep.h\"\n");
    given_include_resolves("deep.h", "/project", "/project/deep.h", 3, 2);

    /* Phase 2: deep.h popped from worklist */
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/deep.h")),
           will_return(3));
    given_header_with_content("/project/deep.h", "/* no includes */\n");

    scanProjectForFilesAndIncludes("/project", NULL, NULL, NULL);
}

Ensure(ProjectStructure, lightweight_scan_scans_transitive_includes_to_full_depth) {
    /* source.c → a.h → b.h → c.h */
    given_project_files(newStringList("/project/source.c", NULL));
    given_cu_with_content("/project/source.c", 1, "#include \"a.h\"\n");
    given_include_resolves("a.h", "/project", "/project/a.h", 2, 1);

    /* Phase 2: a.h */
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/a.h")),
           will_return(2));
    given_header_with_content("/project/a.h", "#include \"b.h\"\n");
    given_include_resolves("b.h", "/project", "/project/b.h", 3, 2);

    /* Phase 2: b.h */
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/b.h")),
           will_return(3));
    given_header_with_content("/project/b.h", "#include \"c.h\"\n");
    given_include_resolves("c.h", "/project", "/project/c.h", 4, 3);

    /* Phase 2: c.h */
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/c.h")),
           will_return(4));
    given_header_without_includes("/project/c.h");

    scanProjectForFilesAndIncludes("/project", NULL, NULL, NULL);
}

Ensure(ProjectStructure, lightweight_scan_skips_already_known_header_in_transitive_scan) {
    /* CU1 → h1 → shared.h, CU2 → shared.h
       shared.h should be scanned only once.
       Worklist order after CU phase: shared.h (from b.c, prepended last), h1.h */
    given_project_files(newStringList("/project/a.c",
                        newStringList("/project/b.c", NULL)));

    given_cu_with_content("/project/a.c", 1, "#include \"h1.h\"\n");
    given_include_resolves("h1.h", "/project", "/project/h1.h", 2, 1);

    given_cu_with_content("/project/b.c", 3, "#include \"shared.h\"\n");
    given_include_resolves("shared.h", "/project", "/project/shared.h", 4, 3);

    /* Phase 2: shared.h first (no includes) */
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/shared.h")),
           will_return(4));
    given_header_without_includes("/project/shared.h");

    /* Phase 2: h1.h includes shared.h, but shared.h is already known */
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/h1.h")),
           will_return(2));
    given_header_with_content("/project/h1.h", "#include \"shared.h\"\n");
    given_include_resolves_to_scanned("shared.h", "/project", "/project/shared.h", 4, 2);

    scanProjectForFilesAndIncludes("/project", NULL, NULL, NULL);
}

Ensure(ProjectStructure, scans_a_header_two_compilation_units_include_only_once) {
    /* Both CUs are scanned before any header, so shared.h is queued twice */
    given_project_files(newStringList("/project/a.c",
                        newStringList("/project/b.c", NULL)));

    given_cu_with_content("/project/a.c", 1, "#include \"shared.h\"\n");
    given_include_resolves("shared.h", "/project", "/project/shared.h", 3, 1);

    given_cu_with_content("/project/b.c", 2, "#include \"shared.h\"\n");
    given_include_resolves("shared.h", "/project", "/project/shared.h", 3, 2);

    /* Phase 2: the first entry is scanned, the second finds it scanned */
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/shared.h")),
           will_return(3));
    given_header_without_includes("/project/shared.h");
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/shared.h")),
           will_return(3));
    expect(hasBeenScanned, when(fileNumber, is_equal_to(3)), will_return(true));

    scanProjectForFilesAndIncludes("/project", NULL, NULL, NULL);
}

Ensure(ProjectStructure, lightweight_scan_does_not_record_unresolved_include) {
    /* source.c → missing.h, but missing.h doesn't exist on disk.
     * The scan should attempt resolution, see fileExists fail, and
     * skip entirely - no file-table entry, no scanned include, no
     * later scan attempt. Phantom entries would pollute the snapshot
     * with non-existent files (the "doubled-path" pattern we saw in
     * ffmpeg). */
    given_project_files(newStringList("/project/source.c", NULL));
    given_cu_with_content("/project/source.c", 1, "#include \"missing.h\"\n");

    /* Include resolution: try includer's dir - not found, no includeDirs */
    expect(directoryName_static, will_return("/project"));
    expect(normalizeFileName_static, when(name, is_equal_to_string("missing.h")),
           will_return("/project/missing.h"));
    expect(fileExists, when(fullPath, is_equal_to_string("/project/missing.h")),
           will_return(false));

    never_expect(addFileNameToFileTable);
    never_expect(addScannedInclude);

    /* The resolver returns NULL, so the caller skips the include */

    scanProjectForFilesAndIncludes("/project", NULL, NULL, NULL);
}

Ensure(ProjectStructure, lightweight_scan_handles_circular_includes_without_infinite_loop) {
    /* source.c → a.h → b.h → a.h (cycle) */
    given_project_files(newStringList("/project/source.c", NULL));
    given_cu_with_content("/project/source.c", 1, "#include \"a.h\"\n");
    given_include_resolves("a.h", "/project", "/project/a.h", 2, 1);

    /* Phase 2: a.h */
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/a.h")),
           will_return(2));
    given_header_with_content("/project/a.h", "#include \"b.h\"\n");
    given_include_resolves("b.h", "/project", "/project/b.h", 3, 2);

    /* Phase 2: b.h includes a.h, but a.h is already known - cycle broken */
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/b.h")),
           will_return(3));
    given_header_with_content("/project/b.h", "#include \"a.h\"\n");
    given_include_resolves_to_scanned("a.h", "/project", "/project/a.h", 2, 3);
    /* No further scanning - worklist is empty */

    scanProjectForFilesAndIncludes("/project", NULL, NULL, NULL);
}

Ensure(ProjectStructure, lightweight_scan_follows_includes_regardless_of_file_extension) {
    /* source.c → table.tc → table.th - scanner follows any quoted include */
    given_project_files(newStringList("/project/source.c", NULL));
    given_cu_with_content("/project/source.c", 1, "#include \"table.tc\"\n");
    given_include_resolves("table.tc", "/project", "/project/table.tc", 2, 1);

    /* Phase 2: table.tc */
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/table.tc")),
           will_return(2));
    given_header_with_content("/project/table.tc", "#include \"table.th\"\n");
    given_include_resolves("table.th", "/project", "/project/table.th", 3, 2);

    /* Phase 2: table.th */
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/table.th")),
           will_return(3));
    given_header_without_includes("/project/table.th");

    scanProjectForFilesAndIncludes("/project", NULL, NULL, NULL);
}

/* Include path resolution tests */

Ensure(ProjectStructure, lightweight_scan_prefers_includer_dir_over_includeDirs) {
    /* source.c includes "util.h", found in both /project/ and /project/lib/
       - includer's directory should win */
    StringList *includeDirs = newStringList("/project/lib", NULL);

    given_project_files(newStringList("/project/source.c", NULL));
    given_cu_with_content("/project/source.c", 1, "#include \"util.h\"\n");

    /* Include resolution: try includer's dir first - found */
    expect(directoryName_static, will_return("/project"));
    expect(normalizeFileName_static, when(name, is_equal_to_string("util.h")),
           will_return("/project/util.h"));
    expect(fileExists, when(fullPath, is_equal_to_string("/project/util.h")),
           will_return(true));

    /* Resolved to includer's dir, NOT /project/lib/util.h */
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/util.h")),
           will_return(2));
    expect(addScannedInclude, when(includerFileNumber, is_equal_to(1)),
           when(includedFileNumber, is_equal_to(2)));
    expect(hasBeenScanned, when(fileNumber, is_equal_to(2)), will_return(false));

    /* Phase 2: transitive scan of the discovered header */
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/util.h")),
           will_return(2));
    given_header_without_includes("/project/util.h");

    scanProjectForFilesAndIncludes("/project", NULL, NULL, includeDirs);
}

Ensure(ProjectStructure, lightweight_scan_resolves_include_via_includeDirs_when_not_in_includer_dir) {
    /* source.c includes "util.h", not found in /project/, found in /project/lib/ */
    StringList *includeDirs = newStringList("/project/lib", NULL);

    given_project_files(newStringList("/project/source.c", NULL));

    /* CU setup */
    expect(isCompilationUnit, will_return(true));
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/source.c")),
           will_return(1));
    given_no_buffer_held_for("/project/source.c");
    expect(openFile, when(fileName, is_equal_to_string("/project/source.c")),
           will_return((FILE *)1));
    expect(startScanOf, when(fileNumber, is_equal_to(1)));
    char *content = "#include \"util.h\"\n";
    expect(readFile, will_set_contents_of_parameter(buffer, content, strlen(content)),
           will_return(strlen(content)));
    expect(readFile, will_return(0));
    expect(closeFile);

    /* Include resolution: try includer's dir first - not found */
    expect(directoryName_static, will_return("/project"));
    expect(normalizeFileName_static, when(name, is_equal_to_string("util.h")),
           will_return("/project/util.h"));
    expect(fileExists, when(fullPath, is_equal_to_string("/project/util.h")),
           will_return(false));

    /* Try first includeDirs entry - found */
    expect(normalizeFileName_static, when(name, is_equal_to_string("/project/lib")),
           will_return("/project/lib"));
    expect(normalizeFileName_static, when(name, is_equal_to_string("util.h")),
           will_return("/project/lib/util.h"));
    expect(fileExists, when(fullPath, is_equal_to_string("/project/lib/util.h")),
           will_return(true));

    /* File added with the resolved path */
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/lib/util.h")),
           will_return(2));
    expect(addScannedInclude, when(includerFileNumber, is_equal_to(1)),
           when(includedFileNumber, is_equal_to(2)));
    expect(hasBeenScanned, when(fileNumber, is_equal_to(2)), will_return(false));

    /* Phase 2: transitive scan of the discovered header */
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/lib/util.h")),
           will_return(2));
    given_header_without_includes("/project/lib/util.h");

    scanProjectForFilesAndIncludes("/project", NULL, NULL, includeDirs);
}

static bool listContains(StringList *list, const char *name);

Ensure(ProjectStructure, scan_walks_a_listed_directory_beside_the_root) {
    given_directory("/project", newStringList("/project/source.c", NULL));
    given_is_directory("/project/source.c", false);
    given_cu_without_includes("/project/source.c");
    given_is_directory("/lib", true);
    given_directory("/lib", newStringList("/lib/lib.c", NULL));
    given_is_directory("/lib/lib.c", false);
    given_cu_without_includes("/lib/lib.c");

    StringList *discovered = scanProjectForFilesAndIncludes("/project", newStringList("/lib", NULL), NULL, NULL);

    assert_that(listContains(discovered, "/project/source.c"), is_true);
    assert_that(listContains(discovered, "/lib/lib.c"), is_true);
    freeStringList(discovered);
}

/* The root's walk leaves a listed directory under it to the listed directory's own walk */
Ensure(ProjectStructure, scan_walks_a_listed_directory_under_the_root_once) {
    given_directory("/project", newStringList("/project/sub", NULL));
    given_is_directory("/project/sub", true);
    given_is_directory("/project/sub", true);
    given_directory("/project/sub", newStringList("/project/sub/util.c", NULL));
    given_is_directory("/project/sub/util.c", false);
    given_cu_without_includes("/project/sub/util.c");
    expect(fileExists, when(fullPath, is_equal_to_string("/project/sub/.c-xrefrc")),
           will_return(false));

    StringList *discovered = scanProjectForFilesAndIncludes("/project", newStringList("/project/sub", NULL), NULL, NULL);

    assert_that(listContains(discovered, "/project/sub/util.c"), is_true);
    freeStringList(discovered);
}

/* Return value tests */

static bool listContains(StringList *list, const char *name) {
    for (StringList *s = list; s != NULL; s = s->next)
        if (strcmp(s->string, name) == 0)
            return true;
    return false;
}

Ensure(ProjectStructure, lightweight_scan_returns_discovered_compilation_units) {
    given_project_files(newStringList("/project/main.c",
                        newStringList("/project/util.c",
                        newStringList("/project/header.h",
                        newStringList("/project/readme.txt", NULL)))));

    given_cu_without_includes("/project/main.c");
    given_cu_without_includes("/project/util.c");
    expect(isCompilationUnit, will_return(false)); /* header.h */
    expect(isCompilationUnit, will_return(false)); /* readme.txt */

    StringList *discovered = scanProjectForFilesAndIncludes("/project", NULL, NULL, NULL);

    assert_that(discovered, is_non_null);
    assert_that(listContains(discovered, "/project/main.c"), is_true);
    assert_that(listContains(discovered, "/project/util.c"), is_true);
    assert_that(listContains(discovered, "/project/header.h"), is_false);
    assert_that(listContains(discovered, "/project/readme.txt"), is_false);
    freeStringList(discovered);
}

Ensure(ProjectStructure, lightweight_scan_returns_null_for_empty_project) {
    given_project_files(NULL);
    never_expect(addFileNameToFileTable);

    StringList *discovered = scanProjectForFilesAndIncludes("/empty/dir", NULL, NULL, NULL);

    assert_that(discovered, is_null);
}

Ensure(ProjectStructure, lightweight_scan_prunes_directories) {
    /* on-disk tree (single-level lister contract):
     *   /project/        main.c  sub/  pruned/  header.h  readme.txt
     *   /project/sub/    util.c
     *   /project/pruned/ pruned.c   <- must never be listed or descended
     *
     * Mocks are ordered (cgreen FIFO per function): declared below in the
     * walker's call order - depth-first, listing order, prune-check first. */
    given_directory("/project",
                    newStringList("/project/main.c",
                    newStringList("/project/sub",
                    newStringList("/project/pruned",
                    newStringList("/project/header.h",
                    newStringList("/project/readme.txt", NULL))))));
    given_directory("/project/sub", newStringList("/project/sub/util.c", NULL));
    /* deliberately NO given_directory("/project/pruned", ...): descending into a
       pruned dir would surface as an unexpected listFilesInDirectory call. */

    given_is_directory("/project/main.c",     false);
    given_is_directory("/project/sub",        true);
    given_is_directory("/project/sub/util.c", false);
    given_is_directory("/project/header.h",   false);
    given_is_directory("/project/readme.txt", false);
    /* no isDirectory for /project/pruned: prune-check fires before classification */
    /* once to descend into sub, once to find util.c an own file */
    expect(fileExists, when(fullPath, is_equal_to_string("/project/sub/.c-xrefrc")),
           will_return(false));
    expect(fileExists, when(fullPath, is_equal_to_string("/project/sub/.c-xrefrc")),
           will_return(false));

    given_cu_without_includes("/project/main.c");
    given_cu_without_includes("/project/sub/util.c");
    expect(isCompilationUnit, will_return(false)); /* header.h */
    expect(isCompilationUnit, will_return(false)); /* readme.txt */

    /* prune policy is a PARAMETER to the production call, not the tree */
    StringList *skip = newStringList("/project/pruned", NULL);

    StringList *discovered = scanProjectForFilesAndIncludes("/project", NULL, skip, NULL);

    assert_that(listContains(discovered, "/project/main.c"),     is_true);
    assert_that(listContains(discovered, "/project/sub/util.c"), is_true);  /* recursed into sub */
    assert_that(listContains(discovered, "/project/header.h"),   is_false);
    assert_that(listContains(discovered, "/project/readme.txt"), is_false);
    /* pruned/pruned.c never appears: /project/pruned is gated, never listed */
    freeStringList(discovered);
}


/* markMissingFilesAsDeleted tests */

Ensure(ProjectStructure, marks_nothing_when_no_files_and_empty_table) {
    expect(getNextExistingFileNumber, will_return(-1));
    never_expect(markFileAsDeleted);

    markMissingFilesAsDeleted(NULL);
}

Ensure(ProjectStructure, marks_undiscovered_file_as_deleted) {
    FileItem oldFile = { .name = "/project/gone.c" };

    always_expect(isCompilationUnit, will_return(true));
    expect(getNextExistingFileNumber, will_return(1));
    expect(getFileItemWithFileNumber, when(fileNumber, is_equal_to(1)),
           will_return(&oldFile));
    expect(markFileAsDeleted, when(fileNumber, is_equal_to(1)));
    expect(getNextExistingFileNumber, will_return(-1));

    markMissingFilesAsDeleted(NULL);
}

Ensure(ProjectStructure, marks_only_missing_files_in_mixed_table) {
    /* File table has: main.c(1), util.c(2), gone.c(3), old.c(4) */
    /* Discovered:     main.c, util.c                              */
    /* Expected:       gone.c and old.c marked as deleted          */
    StringList *discovered = newStringList("/project/main.c",
                             newStringList("/project/util.c", NULL));

    FileItem mainFile = { .name = "/project/main.c" };
    FileItem utilFile = { .name = "/project/util.c" };
    FileItem goneFile = { .name = "/project/gone.c" };
    FileItem oldFile  = { .name = "/project/old.c" };

    always_expect(isCompilationUnit, will_return(true));

    expect(getNextExistingFileNumber, will_return(1));
    expect(getFileItemWithFileNumber, will_return(&mainFile));

    expect(getNextExistingFileNumber, will_return(2));
    expect(getFileItemWithFileNumber, will_return(&utilFile));

    expect(getNextExistingFileNumber, will_return(3));
    expect(getFileItemWithFileNumber, will_return(&goneFile));
    expect(markFileAsDeleted, when(fileNumber, is_equal_to(3)));

    expect(getNextExistingFileNumber, will_return(4));
    expect(getFileItemWithFileNumber, will_return(&oldFile));
    expect(markFileAsDeleted, when(fileNumber, is_equal_to(4)));

    expect(getNextExistingFileNumber, will_return(-1));

    markMissingFilesAsDeleted(discovered);
}

Ensure(ProjectStructure, does_not_mark_header_as_deleted) {
    FileItem headerFile = { .name = "/project/header.h" };

    expect(getNextExistingFileNumber, will_return(1));
    expect(getFileItemWithFileNumber, will_return(&headerFile));
    expect(isCompilationUnit, will_return(false));
    never_expect(markFileAsDeleted);
    expect(getNextExistingFileNumber, will_return(-1));

    markMissingFilesAsDeleted(NULL);
}


static void given_one_file_in_the_table(FileItem *fileItem) {
    expect(getNextExistingFileNumber, when(fileNumber, is_equal_to(0)), will_return(1));
    expect(getFileItemWithFileNumber, when(fileNumber, is_equal_to(1)),
           will_return(fileItem));
    expect(getNextExistingFileNumber, when(fileNumber, is_equal_to(2)), will_return(-1));
}

void given_a_scanned_file_whose_content_is_unchanged(void) {
    expect(hasBeenScanned, will_return(true));
    expect(contentTokensAreSame, will_return(true));
}

void given_a_scanned_file_whose_content_has_changed(void) {
    expect(hasBeenScanned, will_return(true));
    expect(contentTokensAreSame, will_return(false));
}

void given_a_file_the_scan_never_read(void) {
    expect(hasBeenScanned, will_return(false));
    never_expect(contentTokensAreSame);
}

Ensure(ProjectStructure, rescans_a_file_whose_content_is_not_the_content_scanned) {
    FileItem fileItem = {.name = "/project/a.c"};
    given_one_file_in_the_table(&fileItem);
    given_a_scanned_file_whose_content_has_changed();
    given_no_buffer_held_for("/project/a.c");
    expect(openFile, when(fileName, is_equal_to_string("/project/a.c")),
           will_return((FILE *)1));
    expect(startScanOf, when(fileNumber, is_equal_to(1)));
    expect(readFile, will_return(0));
    expect(closeFile);

    rescanChangedFiles(NULL);
}

Ensure(ProjectStructure, does_not_rescan_a_file_whose_content_is_the_content_scanned) {
    FileItem fileItem = {.name = "/project/a.c"};
    given_one_file_in_the_table(&fileItem);
    given_a_scanned_file_whose_content_is_unchanged();
    never_expect(openFile);

    rescanChangedFiles(NULL);
}

/* Such as a system header, which only a parse has found */
Ensure(ProjectStructure, does_not_scan_a_file_the_scan_never_read) {
    FileItem fileItem = {.name = "/usr/include/stdio.h"};
    given_one_file_in_the_table(&fileItem);
    given_a_file_the_scan_never_read();
    never_expect(openFile);

    rescanChangedFiles(NULL);
}

Ensure(ProjectStructure, also_scans_a_header_a_rescanned_file_now_includes_for_the_first_time) {
    FileItem fileItem = {.name = "/project/a.c"};
    given_one_file_in_the_table(&fileItem);
    given_a_scanned_file_whose_content_has_changed();
    char *content = "#include \"h.h\"\n";
    given_no_buffer_held_for("/project/a.c");
    expect(openFile, when(fileName, is_equal_to_string("/project/a.c")),
           will_return((FILE *)1));
    expect(startScanOf, when(fileNumber, is_equal_to(1)));
    expect(readFile, will_set_contents_of_parameter(buffer, content, strlen(content)),
           will_return(strlen(content)));
    expect(readFile, will_return(0));
    expect(closeFile);
    given_include_resolves("h.h", "/project", "/project/h.h", 2, 1);
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/h.h")),
           will_return(2));
    given_header_with_content("/project/h.h", "/* no includes */\n");

    rescanChangedFiles(NULL);
}

Ensure(ProjectStructure, scans_a_held_file_from_its_buffer_not_from_disk) {
    EditorBuffer *buffer = (EditorBuffer *)1;
    char *text = "#include \"h.h\""; /* a buffer need not end in a newline */

    given_project_files(newStringList("/project/a.c", NULL));
    expect(isCompilationUnit, will_return(true));
    expect(addFileNameToFileTable, when(fileName, is_equal_to_string("/project/a.c")),
           will_return(1));
    expect(getOpenedAndLoadedEditorBuffer, when(name, is_equal_to_string("/project/a.c")),
           will_return(buffer));
    expect(startScanOf, when(fileNumber, is_equal_to(1)));
    expect(getTextInEditorBuffer, when(buffer, is_equal_to(buffer)), will_return(text));
    expect(getSizeOfEditorBuffer, when(buffer, is_equal_to(buffer)), will_return(strlen(text)));
    never_expect(openFile);

    given_include_resolves_to_scanned("h.h", "/project", "/project/h.h", 2, 1);

    scanProjectForFilesAndIncludes("/project", NULL, NULL, NULL);
}
