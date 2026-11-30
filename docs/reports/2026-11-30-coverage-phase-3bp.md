# Batch 3bp of the third phase of coverage

By answer 5 of "Answers of 2026-11-17" in `docs/decisions.md`, this batch
is chosen by the branches the suite misses, and it runs the fuzzer.
`build/coverage/commit.txt` named `93e0d578` and `clean`, and both commands
of "Reusing a coverage run" in `docs/notes/hosts-and-harness.md` printed
nothing, since the commits after it changed texts alone. The batch took
that run as its "before" run. Every file that misses more than 6 branches
was read by an earlier batch chosen by branches. Four files that no such
batch read miss 6 each. The batch took the platform layer of `anti` in
`src/anti/platform.c`, 6 of 50, and the slots of the open libraries in
`src/rt/loaded.c`, 6 of 24. It left `src/antic/userdirs.c`, whose sides
serve no macOS target, are the end of a switch over an enum, or need the
program at the root of the file system, and `src/antic/text.c`, whose
sides are folded by the compiler or need `vsnprintf` to fail. It read
both files against "The build command" and "Plugins" of
`docs/decisions.md`, the comments of `src/anti/platform.h` and
`src/rt/plugin.h` and the DESIGN comments of both files. It found T465
and fixed it. The next free id is T466. The phase goes on.

## Findings

- T465, major, fixed. `anti build --runtime <dir>` whose runtime archive
  holds an archive of the target that is no regular file, a FIFO or a
  link to `/dev/zero`, never ended. The walk of the archives lists both as
  files, `platform_identity` of `src/anti/platform.c` gives them no
  identity, and `archive_digest` of `src/anti/cache.c` then hashed the
  file through `sha256_file`, whose `fopen` waits for a writer of the FIFO
  and reads the device without end. The comment of `platform_open_file`
  in `src/anti/platform.h` names both and says a path an input names is
  read through that function.

## Commits

- `d2d88292` lists T465, with the cases `runtime_archive_fifo` and
  `runtime_archive_device` of `tests/anti-build/messages.cmake`, their
  lines in `tests/known-failures.txt` and the row in
  `docs/audit/tests-findings.md`. A case of the tables of messages takes
  `TIMEOUT`, which `anti_run` of `tests/program_output.cmake` passes to
  `execute_process`, so a case whose anti waits without end fails as any
  other case does. Both cases stop anti after 60 seconds.
- `46449bb7` fixes T465. `regular_digest` of `src/anti/cache.c` reads an
  archive through `platform_open_file`, which refuses a directory, a
  device, a FIFO and a socket at once, and both digests of
  `archive_digest` take it. The build stops with `cannot read <path>`, as
  it does for an archive it cannot read.
- `a7ae7bdd` tests a configuration of `anti symbols check` whose `fstat`
  fails, `fault_check_configuration_not_examined` of
  `tests/anti-symbols/messages.cmake`, and names the guards of both files
  in the section of batch 3bp of `docs/notes/unreached-guards.md`.
- The records of the times and the counts, and the docs commit of this
  report.

## Choices

- The fix refuses the archive and does not pass over it. The case
  `runtime_archive_unread` stops the build for an archive it cannot read.
  A FIFO or a device among the archives is no archive the link can take
  either.
- `regular_digest` stands in `src/anti/cache.c` and `sha256_file` of
  `src/antic/sha256.c` stays as it is. antic and the other callers of
  `anti` hash files that the build wrote or that antic reads in any case.
- The new keyword of the tables of messages is no option of a tool. It
  changes `tests/runners/`, so `./c test changed` selected every test for
  the list commit.
- Of the 6 sides of `src/anti/platform.c`, the batch reaches 2: the fault
  of the `fstat` of `platform_open_file` and a file of no identity. The
  other 4 and the 6 of `src/rt/loaded.c` stand in the note. The functions
  of `src/anti/platform.c` before line 363 serve no macOS target.

## Fuzzer

`cmake -DFIRST=51601 -DCOUNT=200 -P tools/fuzz/run.cmake` ran 51601 to
51800 at the default size in 160 s. No seed showed a find.

## Coverage

| | Before | After |
|---|---|---|
| Branches | 93.99%, 3520 missed of 58588 | 94.00%, 3516 missed of 58590 |
| Regions | 98.56%, 1274 missed of 88404 | 98.56%, 1270 missed of 88412 |
| Functions | 99.88%, 6 missed of 4822 | 99.88%, 6 missed of 4823 |
| Lines | 98.75%, 1241 missed of 99041 | 98.75%, 1237 missed of 99051 |

| File | Branches missed before | after |
|---|---|---|
| `src/anti/platform.c` | 6 of 50 | 4 of 50 |
| `src/rt/loaded.c` | 6 of 24 | 6 of 24 |

The run before, at `93e0d578`, had 8690 tests in 1121 s. The run after, at
`a7ae7bdd`, had 8693 tests in 1147 s. Every test of both passed. The fix
adds 2 branches in `src/anti/cache.c`, and the suite reaches both. The 4
left in `src/anti/platform.c` and the 6 of `src/rt/loaded.c` stand in the
note. `build/coverage/commit.txt` names `a7ae7bdd` and `clean`, so the
next batch can take the run.

## Suites

- Before each commit of code or tests, `./c test changed` ran the tests
  the change selects. It ran 8704 in 1219 s for `d2d88292`, whose change
  of `tests/runners/` selects every test, 1174 in 73 s for `46449bb7` and
  287 in 54 s for `a7ae7bdd`. Every test passed, the listed ones as listed
  failures.
- The host suite ran once before the push, in the parts `-I 1,2100`,
  `-I 2101,4300` and `-I 4301,8705`: 385 s, 285 s and 535 s. Every test
  passed.
- Both sanitizer suites ran once before the push, in the six parts of
  `asan`, up to test 8703. `asan` took 253 s, 188 s, 281 s, 163 s,
  112 s and 738 s, and `ubsan` 265 s, 186 s, 280 s, 165 s, 118 s and
  703 s. Every test passed.
- The host runs 8705 tests and each sanitizer tree 8703.
  `tests/known-failures.txt` holds the lines of T136 and T138.

## Pinned outputs

No pinned output moved. The batch changed `anti` alone.

## Questions for Eddie

None. The fix refuses the archive with the message of an archive that
cannot be read, and adds no message or option.
