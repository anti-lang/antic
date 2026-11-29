# Batch 3bm of the third phase of coverage

By answer 5 of "Answers of 2026-11-17" in `docs/decisions.md`, this batch
is chosen by the branches the suite misses, and it runs the fuzzer.
`build/coverage/commit.txt` named `72c3d2bf` and `clean`, and the two
commands of "Reusing a coverage run" in `docs/notes/hosts-and-harness.md`
printed nothing, since the commits after it change texts alone. The batch
therefore took the "after" run of batch 3bl as its "before" run. Every file
that misses more than 9 branches was read by an earlier batch chosen by
branches. The two files that miss the most of the rest are the SDK of the
Command Line Tools in `src/antic/applesdk.c`, 9 of its 38, and the run of
`anti test` in `src/anti/test.c`, 8 of its 186. The batch read both against
"Tests and fixtures" in `docs/anti-language-additions.md` and in
`docs/decisions.md`, "The test run" in `docs/decisions.md` and the DESIGN
comments of both files and of the driver of antic. It found T459 and left
it open, with a question for Eddie. The next free id is T460. The phase goes
on.

## Findings

- T459, major, open. `anti test` in dev mode of a module that declares
  `main` beside its `tests` block fails at the link of the runner, with
  `duplicate symbol: _anti.rt.main` and the same for the registry, the
  notice and the other tables of a program. `compile_object` of
  `src/anti/test.c` compiles the module from its source with `--dev`, and
  antic links a dev build of a module that defines `main` and writes the
  tables of the whole program into its object. The runner defines them as
  well. In a project the dev link of the module itself fails first, on the
  functions of its imports. `anti test --release` passes. The specification
  says `anti test` compiles each module with its blocks and runs every test
  in dev mode, and names no exception for the module of `main`.
  `anti_test_program` holds it.

## Commits

- `42727021` lists T459, with `tests/anti-test/com/example/program.anti`
  and its expected output, the test `anti_test_program`, its line in
  `tests/known-failures.txt` and its row in `docs/audit/tests-findings.md`.
- `83154574` tests two SDK names in `sdk_names` of
  `tests/unit/test_link.c`, `MacOSX15` and `MacOSX15a.0.sdk`, whose major
  version no dot follows.
- `45e2e6f0` names the guards of both files in the section of batch 3bm of
  `docs/notes/unreached-guards.md`, and adds the project to the row of
  T459.
- The docs commit of the records and this report.

## Choices

- The batch tried one fix of T459 and took it back. It compiled the object
  of a module with `main` from the library file the run writes, as `build.c`
  compiles every module but the one that links. The object of a library
  file still held the tables, since `back_end` of `src/antic/driver.c` runs
  the passes over the whole program for any module that has `main` in dev
  mode, and the memory checks and the emitter key on the same test. The
  DESIGN of `back_end` says the module that links in dev mode is the one
  that has `main`, and the DESIGN of `compile_library_file` says a main
  module comes from source. A fix makes antic stop such a module at an
  object without the tables, which changes both decisions, so T459 stays
  open.
- Of the 8 sides of `test.c`, the new test reaches 1, the status 0 of the
  object of a module that links. Of the other 7, one guards a project
  without a package name and two a host anti does not know. Three guard a
  library file on the command line of an import outside a project, and
  the last an import whose object links. The note names each.
- Of the 9 sides of `applesdk.c`, the unit test reaches 2. The other 7 read
  the directory of the SDKs, which the system fills, or guard a host antic
  does not know.

## Fuzzer

`cmake -DFIRST=51001 -DCOUNT=200 -P tools/fuzz/run.cmake` ran 51001 to
51200 at the default size in 152 s. No seed showed a find.

## Coverage

| | Before | After |
|---|---|---|
| Branches | 94.00%, 3507 missed of 58452 | 93.99%, 3511 missed of 58452 |
| Regions | 98.56%, 1274 missed of 88188 | 98.55%, 1275 missed of 88188 |
| Functions | 99.88%, 6 missed of 4813 | 99.88%, 6 missed of 4813 |
| Lines | 98.74%, 1241 missed of 98832 | 98.74%, 1241 missed of 98832 |

| File | Branches missed before | after |
|---|---|---|
| `src/anti/test.c` | 8 of 186 | 7 of 186 |
| `src/antic/applesdk.c` | 9 of 38 | 7 of 38 |

The run before, at `72c3d2bf`, was that of batch 3bl. The run after, at
`45e2e6f0`, had 8663 tests in 1137 s, and every test passed. The total
rose by 4, since sides that follow the system and the threads moved:
`src/rt/platform_posix.c` by 5, `src/rt/mem.c` by 2 and `src/rt/trace.c`
by 1 more, and `src/rt/threads.c` by 1 fewer. `build/coverage/commit.txt`
names `45e2e6f0` and `clean`, so the next batch can take the run.

## Suites

- Before each commit of code or tests, `./c test changed` ran the tests
  the change selects. It ran 215 in 51 s for `42727021`, the 128 of the
  areas and the 87 that the new module of `tests/anti-test/` names, and
  128 in 34 s for `83154574`. Every test passed, `anti_test_program` as a
  listed failure.
- The host suite ran once before the push, in the parts `-I 1,2100`,
  `-I 2101,4300` and `-I 4301,8675`: 379 s, 280 s and 423 s. Every test
  passed.
- Both sanitizer suites ran once before the push, in the six parts of
  `asan`, up to test 8673. `asan` took 245 s, 184 s, 280 s, 167 s,
  112 s and 674 s, and `ubsan` 252 s, 188 s, 279 s, 166 s, 118 s and
  701 s. Every test passed.
- The host runs 8675 tests and each sanitizer tree 8673.
  `tests/known-failures.txt` holds the lines of T136, T138, T432 and T459.

## Pinned outputs

No pinned output moved. The batch changed no code of antic, anti or the
runtime.

## Questions for Eddie

- T459. `anti test` cannot run the tests of a module that declares `main`
  in dev mode, since antic writes the tables of a program into the dev
  object of every module with `main`, and the runner is the program. There
  are three ways. antic could stop such a module at an object without the
  tables when `anti test` compiles it, from its library file or under
  `--tests`, which changes the DESIGN of `back_end` and of
  `compile_library_file` in `src/antic/driver.c`. `anti test` could refuse
  a module with `main` in dev mode with a message of its own. The runner
  could call the tests of that module in another way. Which should it be?
