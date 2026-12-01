# Batch 3bu of the third phase of coverage

By answer 5 of "Answers of 2026-11-17" in `docs/decisions.md`, this batch
is chosen by the branches the suite misses, and it runs the fuzzer.
`build/coverage/commit.txt` named `5b0b22cf` and `clean`, and both
commands of "Reusing a coverage run" in `docs/notes/hosts-and-harness.md`
printed nothing, since the commit after it changed texts alone. The batch
took that run as its "before" run.

Every file that misses 3 branches or more was read by an earlier batch
chosen by branches, from batch 3o on, or was left by one, as
`src/rt/signal.c` was, whose guards the section of batch 3n names. Of
the files that miss 2, five were read by no such batch. The section of
batch 3n names the guards of `src/antic/llvm_run.c`. `src/antic/alloc.c`
misses 2 in the summary, but its annotated page shows every side taken.
The two sides of `src/antic/target.c` are a byte above `z` in a symbol,
which no name of the language holds, and the end of a switch over the
formats of objects. The batch took the other two: the rule of what a
program reaches in `src/antic/reach.c`, 2 of 108, and the walk that takes
apart a long chain of declarations in `src/antic/sema_chain.c`, 2 of 22.
It read the first against the DESIGN comments of `src/antic/reach.h` and
its callers in `src/antic/optimize.c` and `src/antic/whole.c`, and the
second against its DESIGN comment and its three callers
in `src/antic/sema_const.c` and `src/antic/sema_generic.c`. Each of the
four sides is a guard. The batch found no defect. The next free id stays
T470.

Batch 3bt found no defect either. This is the second empty batch in a
row, so the third phase of coverage ends here.

## Commits

- `14de638c` adds the section of batch 3bu to
  `docs/notes/unreached-guards.md`: the two guards of `ir_reach` of
  `src/antic/reach.c` and the two of `src/antic/sema_chain.c`.
- The last commit records the times in `CLAUDE.md` and holds this report.

## Choices

- `ir_reach` takes every datum of the unit as an entry when it is given
  `all`. Its one caller with `all` is `optimize_module`, with the module
  of the source or of a library file, so a call with `all` and no unit
  does not occur. Each datum without a module is an export, which the
  first test of the line takes, so the test of the module never fails.
- `sema_chain_prepare` walks the declarations a chain names before it
  resolves any. `sema_chain_add` adds a declaration that is neither
  resolved nor busy. Each caller runs the walk at a depth of zero, so no
  declaration of its kind is busy, and none changes state on the walk.
- The walk over a chain of constants follows a name and leaves the
  constants of a class body named through `Type.NAME` to the depth
  `CONST_DEPTH_MAX`. The DESIGN comment of `src/antic/sema_const.c` names
  such a form as one the depth bounds, so the batch counts it as no
  defect.

## Fuzzer

`cmake -DFIRST=52601 -DCOUNT=200 -P tools/fuzz/run.cmake` ran 52601 to
52800 at the default size in 153 s. No seed showed a find.

## Coverage

| | Before | After |
|---|---|---|
| Branches | 94.01%, 3516 missed of 58686 | 94.00%, 3520 missed of 58686 |
| Regions | 98.56%, 1274 missed of 88556 | 98.56%, 1274 missed of 88556 |
| Functions | 99.88%, 6 missed of 4832 | 99.88%, 6 missed of 4832 |
| Lines | 98.75%, 1244 missed of 99202 | 98.75%, 1244 missed of 99202 |

| File | Branches missed before | after |
|---|---|---|
| `src/antic/reach.c` | 2 of 108 | 2 of 108 |
| `src/antic/sema_chain.c` | 2 of 22 | 2 of 22 |
| `src/rt/mem.c` | 5 of 39 | 6 of 39 |
| `src/rt/platform_posix.c` | 12 of 139 | 14 of 139 |
| `src/rt/signal.c` | 3 of 12 | 4 of 12 |

The batch changed no file outside `docs/`. The last three rows moved in
code whose path depends on the system and the timing of the run. The run
after, at `14de638c`, ran 8723 tests in one run of 1022 s. Every test
passed. `build/coverage/commit.txt` names `14de638c` and `clean`.

## Suites

- The batch changed no code and no test, so no commit ran `./c test
  changed`. `note_claims` and `note_claims_runner` ran alone before the
  commit of the note. Both passed.
- The host suite ran once before the push, in the parts `-I 1,2100`,
  `-I 2101,4300` and `-I 4301,8735`: 387 s, 278 s and 498 s. Every test
  passed.
- Both sanitizer suites ran once before the push, in the six parts of
  `asan`, up to test 8733. `asan` took 251 s, 169 s, 175 s, 109 s, 76 s
  and 681 s, and `ubsan` 226 s, 167 s, 246 s, 162 s, 117 s and 702 s.
  Every test passed.
- `tests/known-failures.txt` holds the lines of T136, T138 and T469, as
  before.

## Pinned outputs

No pinned output moved. The batch changed no file of `src/` or `tests/`.

## Questions for Eddie

None.
