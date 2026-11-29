# Batch 3bh of the third phase of coverage

By answer 5 of "Answers of 2026-11-17" in `docs/decisions.md`, this batch
is chosen by the branches the suite misses, and it runs the fuzzer.
`build/coverage/commit.txt` named `6002477d` and `clean`, and the two
commands of "Reusing a coverage run" in `docs/notes/hosts-and-harness.md`
printed nothing, since the commits after it change texts alone. The batch
therefore took the "after" run of batch 3bg as its "before" run. Every file
that misses more branches was read by an earlier batch chosen by branches,
and `src/antic/coff.c` serves no macOS target. The batch read the keys of
the cache in `src/anti/cache.c`, which missed 15 of its 122 branches, and
the helpers of the parser in `src/antic/parser.c`, which missed 14 of its
332. It read them against the DESIGN comments of both files and against
Q4 of "Answers of 2026-11-07, second set" and R012 of "Rules of
2026-10-13" in `docs/decisions.md`. It read the parser against T071,
T100, T101, T294 and T296 of `docs/audit/tests-findings.md` as well. The batch found T451 and T452 and fixed
both. The next free id is T453. The two batches before found none and
three, so the phase goes on.

## Findings

- T451, minor, fixed. `parser_sync_statement` stopped at every `do`, so
  `while 1 + do { }` gave `expected an expression` at the `do` and a
  second message, `` expected `while` ``, at the statement after the
  block, which the recovery read as a `do` loop. One mistake gives one
  message. The `do` that the refused `while` has not taken yet now
  belongs to it, as its braces do by T100.
- T452, minor, fixed. `parser_parse` passed an `import` after any item
  that failed, which is right for `pub import`, where the item stopped at
  the `import` and had its message there. A struct whose body the parser
  refused is left after its `}`, so the misplaced `import` after it got
  no message, while one after a sound item gets `expected an item`. The
  module now passes the `import` only when the last message stands at it.

## Commits

- `44a15f0b` tests the sides of `cache.c`. A key is missing beside its
  output, and an archive has another device or file than the line of the
  file of digests. A directory stands where that file belongs, and the
  directory of the target or of the libraries of the sysroot cannot be
  read.
- `4030aacb` tests the sides of `parser.c`: a refused statement that ends
  at a `const`, a `while`, a `do`, a `break` and a `continue`, a refused
  item that ends at an `import`, and a `///` comment of its marker alone.
- `28361e64` lists T451 and T452 with their two tests.
- `ac927ec5` and `b1c483d4` fix T451 and T452.
- `c700e933` tests a refused `while` that took its `do` before a `do`
  loop, the other side of the fix of T451.
- `278c0fec` tests an `import` on the line of a refused body, and
  `cdedd43c` an archive of the runtime that cannot be read. The run of
  coverage after the fixes found both sides missed.
- The docs commits of the records and of this report.

## Choices

- The case of `278c0fec` stands in `unit_parser`, since the canonical
  form of `anti fmt` puts the body and the `import` on two lines, and a
  file of the matrix stands in that form.
- The guards of `parser_next` and `too_deep` cannot be taken by a unit
  test: `header_sections` refuses `parser_parser.h` outside the files of
  the parser. They keep a row in the note, with the other sides that no
  input reaches.
- The new cases of `run_anti_reuse.cmake` run for a dev build of `anti
  build` alone, since the sides they take are the same in every mode.
- The fifteen sides that stay unreached have their rows in the new
  section of `docs/notes/unreached-guards.md`. The link of a Linux target
  in the mode of glibc, line 416 of `cache.c`, serves no macOS target and
  has none.

## Fuzzer

`cmake -DFIRST=50001 -DCOUNT=200 -P tools/fuzz/run.cmake` ran 50001 to
50200 at the default size in 152 s. No seed showed a find.

## Coverage

| | Before | After |
|---|---|---|
| Branches | 93.88%, 3575 missed of 58396 | 93.90%, 3563 missed of 58410 |
| Regions | 98.54%, 1283 missed of 88121 | 98.54%, 1285 missed of 88142 |
| Functions | 99.88%, 6 missed of 4808 | 99.88%, 6 missed of 4809 |
| Lines | 98.73%, 1251 missed of 98756 | 98.73%, 1253 missed of 98776 |

| File | Branches missed before | after |
|---|---|---|
| `src/anti/cache.c` | 15 of 122 | 8 of 122 |
| `src/antic/parser.c` | 14 of 332 | 8 of 346 |

The run before, at `6002477d`, was that of batch 3bg. The run after the
fixes, at `c700e933`, had 8620 tests in 1096 s and found the two sides
that `278c0fec` and `cdedd43c` test. The run after those, at `cdedd43c`,
had 8621 in 1090 s. Every test passed in each. The total of the missed
branches went from 3559 in the first run after to 3563 in the second, in
files the batch did not change. `build/coverage/commit.txt` names
`cdedd43c` and `clean`, so the next batch can take the run.

## Suites

- Before each commit of code or tests, `./c test changed` ran the tests
  the change selects. For `44a15f0b` it ran 8631 in 1070 s, since the
  change of `tests/runners/` selects every test. `header_sections` failed
  there on a unit test that included `parser_parser.h`, which the batch
  then removed, and `header_sections` and `unit_parser` passed alone. One
  run of 2923 in 70 s before `4030aacb` held the changes of `28361e64`
  as well. It ran 129 in 42 s for `ac927ec5`, 129 in 37 s for
  `b1c483d4`, 2465 in 51 s for `c700e933`, 128 in 42 s for `278c0fec`
  and 459 in 60 s for `cdedd43c`. Every other test passed.
- The host suite ran once before the push, in the parts `-I 1,2100`,
  `-I 2101,4300` and `-I 4301,8633`: 376 s, 280 s and 409 s. Every test
  passed.
- Both sanitizer suites ran once before the push, in the six parts of
  `asan`, up to test 8631. `asan` took 246 s, 184 s, 276 s, 167 s,
  113 s and 671 s, and `ubsan` 246 s, 184 s, 276 s, 167 s,
  120 s and 691 s. Every test passed.
- The host runs 8633 tests and each sanitizer tree 8631.
  `tests/known-failures.txt` holds the lines of T136, T138 and T432, as
  before.

## Pinned outputs

The fixes change the recovery of the parser after an error alone, and the
programs of `tests/emit-identity/` and `tests/link-identity/` parse without
one, so `tests/emit-identity/programs.sha256` and
`tests/link-identity/return42.macos-arm64.sha256` stand as they were.

## Questions for Eddie

None. The fixes add no message, option or form, and no `[provisional]`
line.
