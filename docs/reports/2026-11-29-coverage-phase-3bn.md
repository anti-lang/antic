# Batch 3bn of the third phase of coverage

By answer 5 of "Answers of 2026-11-17" in `docs/decisions.md`, this batch
is chosen by the branches the suite misses, and it runs the fuzzer.
`build/coverage/commit.txt` named `45e2e6f0` and `clean`, and the two
commands of "Reusing a coverage run" in `docs/notes/hosts-and-harness.md`
printed nothing, since the commit after it changes texts alone. The batch
therefore took the "after" run of batch 3bm as its "before" run. Every file
that misses more than 8 branches was read by an earlier batch chosen by
branches. Three files that no such batch read miss 8 each: the licence
text of the runtime in `src/rt/license.c`, 8 of its 16, the units of a run
of `anti` in `src/anti/units.c`, 8 of 94, and the debug metadata of the
LLVM text in `src/antic/llvm_debug.c`, 8 of 120. The batch took
`license.c`, which misses half its branches, and `llvm_debug.c`, the
larger of the other two. It read both against "Static library" in
`docs/libraries-for-c.md`, the entries on the notice and the stub under
"Standard library phase" in `docs/decisions.md`, the entry on
`anti_rt_injectable` under "Injection", "Debug information" of
`docs/work-order-llvm-back-end.md` and the DESIGN comments of both files.
It found T460 and left it open, with a question for Eddie. The next free id
is T461. The phase goes on.

## Findings

- T460, major, open. A static library for C without `--bundle-runtime`
  whose code reads `license.text()`, or a key of the runtime
  configuration through `anti.runtime` or `anti.log`, does not link with
  the line `antic --lib static` prints. For the notice ld64.lld reports
  `undefined symbol: anti_licenses`, and for a key `anti_rt_injectable`
  and `anti_rt_slots` as well. `src/rt/license.c`, `src/rt/inject.c` and
  `src/rt/plugin.c` name the notice and the two tables by references that
  a definition must meet, and `src/rt/conf.c` brings all three objects.
  antic writes the notice and the tables into a program and into a
  bundled library alone. A bundled library links. `clib_notice_static`
  and `clib_keys_static` hold it.

## Commits

- `3d598560` lists T460, with the case `notice_static` of
  `tests/runners/run_clib.cmake`, which builds
  `tests/clib/com/example/notice.anti` without the bundle, its line in
  `tests/known-failures.txt` and its row in `docs/audit/tests-findings.md`.
- `be0baa9a` lists the key under T460, with the case `keys_static`,
  `tests/clib/com/example/keys.anti` and `tests/clib/keys.c`.
- `56bf60d6` tests a frame past the limit under `-g`,
  `error_frame_limit_lines` of `tests/errors/`.
- `baecab85` names the guards of both files in the section of batch 3bn
  of `docs/notes/unreached-guards.md`.
- The docs commit of the records and this report.

## Choices

- The batch tried one fix of T460 and took it back. On macOS the platform
  layer defined `anti_licenses` weakly as the empty text, which the notice
  of a program replaces. `clib_notice_static` then passed, and `rt_names`
  failed: rule 25 of `docs/c-guidelines.md` gives every symbol the runtime
  defines the prefix `anti_rt_`, and the notice is named by antic. Each
  other way changes a rule, a DESIGN comment or an output of antic, so
  T460 stays open.
- The key fails on three symbols where the notice fails on one. Both come
  from runtime objects that name what antic writes into a program alone,
  so the batch lists them as one defect, with two tests. A test of a key
  alone cannot exist, since `src/rt/conf.c` brings `license.o` with it.
- The new refusal reaches one of the 8 sides of `llvm_debug.c`. That side
  is a call whose result slot passes the limit of a frame, an instruction
  that writes no line. The other 7 guard a function without a module and
  an instruction with a line in a function without a file. They also
  guard a text that the emitter never writes. The note names each.
- A notice that antic never writes reaches each of the 8 sides of
  `license.c`. Once T460 is fixed, a C program of a static library
  without the bundle would reach the 4 of the text as well. The note
  names each.
- `src/anti/units.c` stays for a later batch.

## Fuzzer

`cmake -DFIRST=51201 -DCOUNT=200 -P tools/fuzz/run.cmake` ran 51201 to
51400 at the default size in 158 s. No seed showed a find.

## Coverage

| | Before | After |
|---|---|---|
| Branches | 93.99%, 3511 missed of 58452 | 94.01%, 3502 missed of 58452 |
| Regions | 98.55%, 1275 missed of 88188 | 98.56%, 1273 missed of 88188 |
| Functions | 99.88%, 6 missed of 4813 | 99.88%, 6 missed of 4813 |
| Lines | 98.74%, 1241 missed of 98832 | 98.74%, 1241 missed of 98832 |

| File | Branches missed before | after |
|---|---|---|
| `src/rt/license.c` | 8 of 16 | 8 of 16 |
| `src/antic/llvm_debug.c` | 8 of 120 | 7 of 120 |

The run before, at `45e2e6f0`, was that of batch 3bm. The run after, at
`56bf60d6`, had 8666 tests in 1165 s, and every test passed. The total fell
by 9, 1 of them in `llvm_debug.c`. The other 8 lie in files the batch did
not read, whose sides follow the system and the threads. The two new tests
of `tests/clib/` fail at the link, so no program of theirs writes counts.
`build/coverage/commit.txt` names `56bf60d6` and `clean`, so the next batch
can take the run.

## Suites

- Before each commit of code or tests, `./c test changed` ran the tests
  the change selects. It ran 8676 in 1148 s for `3d598560` and 8677 in
  1114 s for `be0baa9a`, whose change of `tests/runners/` selects every
  test, and 667 in 31 s for `56bf60d6`, the 128 of the areas and the 539
  of the loop of `tests/errors/`. For the fix of T460 that the batch took
  back it ran 128 tests and the listed one, where `rt_names` failed.
  Every other test passed, the listed ones as listed failures.
- The host suite ran once before the push, in the parts `-I 1,2100`,
  `-I 2101,4300` and `-I 4301,8678`: 385 s, 284 s and 422 s. Every test
  passed.
- Both sanitizer suites ran once before the push, in the six parts of
  `asan`, up to test 8676. `asan` took 253 s, 186 s, 279 s, 163 s,
  113 s and 708 s, and `ubsan` 261 s, 186 s, 278 s, 162 s, 120 s and
  745 s. Every test passed.
- The host runs 8678 tests and each sanitizer tree 8676.
  `tests/known-failures.txt` holds the lines of T136, T138, T432, T459 and
  the two of T460.

## Pinned outputs

No pinned output moved. The batch changed no code of antic, anti or the
runtime.

## Questions for Eddie

- T460. A C program of a static library without the bundle cannot link
  the runtime objects that name the notice and the two tables of the
  configuration. There are three ways. The runtime could define each
  weakly as an empty default on macOS, which a program replaces, which
  takes an exception to rule 25 of `docs/c-guidelines.md` for
  `anti_licenses` and admits that a program that lost a table links. The
  printed line could name `anti_rt_license_stub.o` and an object of empty
  tables before the runtime library, which changes the line of
  `docs/libraries-for-c.md` and every test that holds it. antic could
  write the tables weakly into every static library, which changes the
  DESIGN of `whole_write_injections` in `src/antic/whole_tables.c` and of
  `anti_rt_slots` in `src/rt/plugin.h`, and still leaves the notice.
  Which should it be?
