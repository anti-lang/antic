# Batch 3bt of the third phase of coverage

By answer 5 of "Answers of 2026-11-17" in `docs/decisions.md`, this batch
is chosen by the branches the suite misses, and it runs the fuzzer.
`build/coverage/commit.txt` named `7d4ce89c` and `clean`, and both
commands of "Reusing a coverage run" in `docs/notes/hosts-and-harness.md`
printed nothing, since the two commits after it changed texts alone. The
batch took that run as its "before" run.

Every file that misses more than 6 branches was read by a batch chosen
by branches, from batch 3o on. `src/antic/sema_expr.c` was read by 3p and
`src/antic/sema_safety.c` by 3q, for example. Of the files that miss 6,
two were read by no such batch: the walks over a source that `anti` asks
for in `src/antic/antic.c`, 6 of 60, and the worker pool of the runtime
in `src/rt/threads.c`, 6 of 104. The section of batch 3ak in
`docs/notes/unreached-guards.md` named three sides of the first as
unsorted. The batch read the first against its callers in
`src/anti/units.c` and `src/anti/check.c` and the doc comments of
`src/antic/parser.c`, and the second against its DESIGN comments and the
entries on `parallel` and `dispatch` under "Threading" in
`docs/decisions.md`. It found no defect. The next free id stays T470.

## Commits

- `5b0b22cf` tests the three sides of the outline of a module in
  `src/antic/antic.c` that the suite missed. The unit test `reads_after`
  of `tests/unit/test_units.c` reads a module whose function after `main`
  leaves it a program, and whose function of the `fixtures` block after
  `teardown` leaves both fixtures found. The case `source_does_not_lex` of
  `tests/anti-build/messages.cmake` builds a module that does not lex,
  which the outline reports before the parser runs.
- `89730478` adds the section of batch 3bt to
  `docs/notes/unreached-guards.md`: the three guards of
  `src/antic/antic.c` and the six of `src/rt/threads.c`.
- The last commit records the times and the counts in `CLAUDE.md` and
  holds this report.

## Choices

- The brief named the reports from 2026-11-20 on as the record of what
  earlier batches read. Batches 3o to 3ae chose by branches as well, and
  their reports, from 2026-11-17 to 2026-11-19, name the files they read.
  The batch counted them, as batch 3bs did.
- A worker that returns nothing passes the size of a word to
  `anti_rt_parallel`. The program gets one word per chunk, which no chunk
  writes. The `len` of the slice is the count of chunks, as the entries
  on `parallel` give it. The batch therefore counts the side of a size
  of zero as a guard and not as a defect.

## Fuzzer

`cmake -DFIRST=52401 -DCOUNT=200 -P tools/fuzz/run.cmake` ran 52401 to
52600 at the default size in 155 s. No seed showed a find.

## Coverage

| | Before | After |
|---|---|---|
| Branches | 94.01%, 3517 missed of 58686 | 94.01%, 3516 missed of 58686 |
| Regions | 98.56%, 1274 missed of 88556 | 98.56%, 1274 missed of 88556 |
| Functions | 99.88%, 6 missed of 4832 | 99.88%, 6 missed of 4832 |
| Lines | 98.75%, 1244 missed of 99202 | 98.75%, 1244 missed of 99202 |

| File | Branches missed before | after |
|---|---|---|
| `src/antic/antic.c` | 6 of 60 | 3 of 60 |
| `src/rt/threads.c` | 6 of 104 | 6 of 104 |
| `src/rt/mem.c` | 2 of 39 | 5 of 39 |
| `src/rt/platform_posix.c` | 13 of 139 | 12 of 139 |

The batch changed no file of `src/`. The last two rows moved in code
whose path depends on the system and the timing of the run. The run
after, at `5b0b22cf`, ran in three parts of 2911, 2942 and 2908 tests in
544 s, 342 s and 337 s. Every test passed. `build/coverage/commit.txt`
names `5b0b22cf` and `clean`, so the next batch can take the run.

## Suites

- Before the commit of the tests, `./c test changed` selected 464 tests:
  the 128 of the areas and 336 that the unit test and the case name or
  register. They ran in 49 s, and every test passed.
- The host suite ran once before the push, in the parts `-I 1,2100`,
  `-I 2101,4300` and `-I 4301,8735`: 387 s, 281 s and 498 s.
- Both sanitizer suites ran once before the push, in the six parts of
  `asan`, up to test 8733. `asan` took 150 s, 119 s, 172 s, 110 s, 77 s
  and 678 s, and `ubsan` 255 s, 187 s, 282 s, 167 s, 119 s and 688 s.
  Every test passed.
- `tests/known-failures.txt` holds the lines of T136, T138 and T469, as
  before.

## Pinned outputs

No pinned output moved. The batch changed tests alone.

## Questions for Eddie

None.
