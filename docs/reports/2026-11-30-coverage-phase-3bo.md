# Batch 3bo of the third phase of coverage

By answer 5 of "Answers of 2026-11-17" in `docs/decisions.md`, this batch
is chosen by the branches the suite misses, and it runs the fuzzer.
`build/coverage/commit.txt` named `56bf60d6` and `clean`, but 76 files
outside the texts changed in the commits after it, so the rule of
"Reusing a coverage run" in `docs/notes/hosts-and-harness.md` did not hold.
The batch ran `./c coverage` with every core at `fe40d714` as its "before"
run. Every file that misses more than 8 branches was read by an earlier
batch chosen by branches. Two files that no such batch read miss 8 each:
the units of a run of `anti` in `src/anti/units.c`, 8 of 94, which batch
3bn left for a later batch, and the command lines of the linkers in
`src/antic/linker.c`, 8 of 256. The batch took both. It read them against
"Project layout" of `docs/tooling.md`, "The build command", "The check
command" and "The doc command" of `docs/decisions.md`, R151 of "Rules of
2026-10-13" and the DESIGN comments of both files. It found T463 and T464
and fixed both. The next free id is T465. The phase goes on.

## Findings

- T463, major, fixed. `anti check`, `anti doc` and `anti test` took two
  sources whose module paths are equal, such as `src/` and `test/` of a
  project that hold `com.example.util`, or two files of the command line.
  The compile of the second wrote the library file of the first.
  `anti check` then checked an importer against either file, `anti doc`
  wrote one page over the other and named the module twice in the index,
  and `anti test` built the runner of the first against the library file
  of the second. `unit_order` of `src/anti/units.c` compared no two paths.
  A run of `anti build` refuses two library files of one module for that
  reason.
- T464, major, fixed. `anti doc` took the library file of a module beside
  its source, or two copies of one library file. It wrote the page of the
  second over that of the first and named the module twice in the index.
  A library file has no unit of the run, so the refusal of T463 did not
  reach it.

## Commits

- `8ba4da9c` lists T463, with the case `two_sources_of_one_module` of
  `tests/check/messages.cmake`, `tests/doc/messages.cmake` and
  `tests/anti-test/messages.cmake`, their lines in
  `tests/known-failures.txt` and the row in `docs/audit/tests-findings.md`.
- `53d45b49` fixes T463. `unit_distinct` of `src/anti/units.c` names both
  sources of one path, `` anti: src/com/example/util.anti and
  test/com/example/util.anti both hold the module com.example.util ``.
  `unit_order` calls it over every pair, and `test_run` of
  `src/anti/test.c` as it reads each source. A provisional entry under
  "The build command" records the rule.
- `566bc141` lists T464, with the case
  `library_file_and_source_of_one_module` of `tests/doc/messages.cmake`.
- `d1675992` fixes T464. `doc_run` of `src/anti/doc.c` compares the module
  path of each page with those before it, with the message of T463, and
  the provisional entry names it.
- `b4dc6165` tests the read of the `link linux` lines of a library file,
  `fault_linux_libraries_unread` of `tests/anti-test/messages.cmake`, and
  names the guards of both files in the section of batch 3bo of
  `docs/notes/unreached-guards.md`.
- `93e0d578` tests a second source of one path that does not parse,
  `second_source_of_one_module_does_not_parse` of
  `tests/check/messages.cmake`, a side of the fix of T463.
- `793a1f57` records the times and the counts, and the docs commit of
  this report.

## Choices

- The message of both refusals is the one of two library files of one
  module. The entry on the files of a dependency of a path under "The
  build command" gives it. The freeze lets a refusal in as the fix of a
  defect, and the message adds no form.
- A unit that did not parse is compared with none, since the parser
  reported it. `anti check` reads such a unit and fails at the front end.
- The first case of T464 gave the source no root, so its module path was
  `one` beside the `com.example.one` of the library file. It failed for
  that reason. The list commit was not pushed, so the batch amended it
  with `-I src` and read the failure again.
- The count of the fault of `fault_linux_libraries_unread` is the
  fifteenth read. The batch read it in the coverage tree with the runtime
  of the host tree and with its own. Both put the read of the `link linux` lines at 15.
- Of the 8 sides of `src/antic/linker.c`, 5 are the systems that a switch
  does not name and 1 the bound of the strings of a command. The other 2
  serve no macOS target. Of the 8 of `src/anti/units.c`, 1 is the read of
  the `link linux` lines, which the new case reaches. The note names the
  rest.

## Fuzzer

`cmake -DFIRST=51401 -DCOUNT=200 -P tools/fuzz/run.cmake` ran 51401 to
51600 at the default size in 344 s, beside the "after" run of coverage. No
seed showed a find.

## Coverage

| | Before | After |
|---|---|---|
| Branches | 93.98%, 3523 missed of 58568 | 93.99%, 3520 missed of 58588 |
| Regions | 98.56%, 1273 missed of 88372 | 98.56%, 1274 missed of 88404 |
| Functions | 99.88%, 6 missed of 4821 | 99.88%, 6 missed of 4822 |
| Lines | 98.75%, 1241 missed of 99008 | 98.75%, 1241 missed of 99041 |

| File | Branches missed before | after |
|---|---|---|
| `src/anti/units.c` | 8 of 94 | 7 of 106 |
| `src/antic/linker.c` | 8 of 256 | 8 of 256 |

The run before, at `fe40d714`, had 8684 tests in 1120 s. The run after, at
`93e0d578`, had 8690 tests in 1121 s. Every test of both passed. The fixes
add 20 branches, 12 of them in `units.c`, and the suite reaches each. The
7 left in `units.c` and the 8 of `linker.c` stand in the note. The new
region missed lies in a file the batch did not read.
`build/coverage/commit.txt` names `93e0d578` and `clean`, so the next batch
can take the run.

## Suites

- Before each commit of code or tests, `./c test changed` ran the tests
  the change selects. It ran 327 in 56 s for `8ba4da9c`, 1169 in 74 s for
  `53d45b49`, 238 in 48 s for the list of T464 before its case took
  `-I src`, 1170 in 66 s for the fix of T464 while the case lacked it,
  where `anti_doc_message_library_file_and_source_of_one_module` failed,
  and 1170 in 65 s for `d1675992`. It ran 255 in 53 s for `b4dc6165` and
  247 in 53 s for `93e0d578`. Every other test passed, the listed ones as
  listed failures.
- The host suite ran once before the push, in the parts `-I 1,2100`,
  `-I 2101,4300` and `-I 4301,8702`: 382 s, 282 s and 502 s. Every test
  passed.
- Both sanitizer suites ran once before the push, in the six parts of
  `asan`, up to test 8700. `asan` took 247 s, 185 s, 278 s, 166 s,
  111 s and 671 s, and `ubsan` 255 s, 185 s, 278 s, 165 s, 118 s and
  743 s. Every test passed.
- The host runs 8702 tests and each sanitizer tree 8700.
  `tests/known-failures.txt` holds the lines of T136 and T138.

## Pinned outputs

No pinned output moved. The batch changed `anti` alone.

## Questions for Eddie

None. Both fixes follow the refusal of two library files of one module,
and each stands as a provisional entry.
