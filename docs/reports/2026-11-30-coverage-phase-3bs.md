# Batch 3bs of the third phase of coverage

By answer 5 of "Answers of 2026-11-17" in `docs/decisions.md`, this batch
is chosen by the branches the suite misses, and it runs the fuzzer.
`build/coverage/commit.txt` named `f94a31a7` and `clean`, and both
commands of "Reusing a coverage run" in `docs/notes/hosts-and-harness.md`
printed nothing, since the two commits after it changed texts alone. The
batch took that run as its "before" run. No file that misses more than 3
branches is left that an earlier batch chosen by branches did not read.
`src/rt/lock.c` and `src/antic/main.c` miss 3 each. The section of batch
3n names the three guards of the first, so the batch took the command
line of antic in `src/antic/main.c`, 3 of 222. Of the files that miss 2,
it took the one with the most branches, the walk of a body in
`src/antic/ast_walk.c`, 2 of 164. It read the first against its usage,
its DESIGN comments and "Hooks and tracing" of
`docs/anti-language-additions.md`, and the second against its DESIGN
comment and the tree of `src/antic/ast.h`. It found T469 and left it
open for a question to Eddie. The next free id is T470.

## Commits

- `0be4b1c3` tests the side of `run` of `src/antic/main.c` where bare
  `--trace` is one of the last two words. The case
  `antic_option_trace_before_the_source` of
  `tests/runners/run_antic_options.cmake` gives it before the source as
  the last two words and after the source as the last word. Both give the
  LLVM text of `--trace` before another option.
- `7d4ce89c` lists T469. The case
  `antic_option_trace_before_the_source_and_a_library` builds
  `antic --dump-llvm --trace app.anti counter.antl`, a command line of the
  form of the usage, and antic takes `app.anti` as the pattern, prints
  the usage and ends with 2. With an object or `-o` after the source it
  does the same, and with `--dev` it compiles the library file as its
  input.
- `fc810269` adds the section of batch 3bs to
  `docs/notes/unreached-guards.md`: the two sides of `run` that need a
  host `target_host` does not know, and the two switches of the walk,
  whose enums hold the kinds they name.
- The last commit records the times and the counts in `CLAUDE.md` and
  holds this report.

## Choices

- T469 stays open. The DESIGN comment of `--trace` in `src/antic/main.c`
  takes the word after the option as its pattern when it is no option
  and no last argument. Its reason is that "the last argument is the
  source file", and `docs/notes/hooks.md` says the same. The usage writes the library
  files and the link inputs after the source. A fix changes the rule of
  the DESIGN, so the batch asks first.
- `src/antic/ast_walk.c` walks every expression the tree holds. The place
  a failing call writes its result to is the call itself. The call of
  `value` of a walk in place stands inside the current value, as its
  DESIGN says. Neither needs a walk of its own.

## Fuzzer

`cmake -DFIRST=52201 -DCOUNT=200 -P tools/fuzz/run.cmake` ran 52201 to
52400 at the default size in 157 s. No seed showed a find.

## Coverage

| | Before | After |
|---|---|---|
| Branches | 94.00%, 3524 missed of 58686 | 94.01%, 3517 missed of 58686 |
| Regions | 98.56%, 1274 missed of 88556 | 98.56%, 1274 missed of 88556 |
| Functions | 99.88%, 6 missed of 4832 | 99.88%, 6 missed of 4832 |
| Lines | 98.75%, 1244 missed of 99202 | 98.75%, 1244 missed of 99202 |

| File | Branches missed before | after |
|---|---|---|
| `src/antic/main.c` | 3 of 222 | 2 of 222 |
| `src/antic/ast_walk.c` | 2 of 164 | 2 of 164 |
| `src/rt/mem.c` | 6 of 39 | 2 of 39 |
| `src/rt/sync.c` | 7 of 55 | 6 of 55 |
| `src/rt/text.c` | 13 of 395 | 12 of 395 |

The batch changed no file of `src/`. The last three rows each reached
sides that the run before missed, in code whose path depends on the
system and the timing of the run. The run before, at `f94a31a7`, had 8720
tests in 1123 s. The run after, at `7d4ce89c`, had 8722 tests in 1152 s.
Every test of both passed. `build/coverage/commit.txt` names `7d4ce89c`
and `clean`, so the next batch can take the run.

## Suites

- Before each commit of a test, `./c test changed` selected every test,
  since each changes `tests/runners/`: 8733 tests in 1200 s, then 8734 in
  1184 s. Every test passed, the listed case of T469 as a known failure.
- The host suite ran once before the push, in the parts `-I 1,2100`,
  `-I 2101,4300` and `-I 4301,8734`: 388 s, 286 s and 521 s.
- Both sanitizer suites ran once before the push, in the six parts of
  `asan`, up to test 8732. `asan` took 250 s, 190 s, 398 s, 175 s,
  129 s and 705 s, and `ubsan` 253 s, 191 s, 283 s, 168 s, 118 s and
  714 s. Every test passed.
- `tests/known-failures.txt` holds the lines of T136, T138 and T469.

## Pinned outputs

No pinned output moved. The batch changed tests alone.

## Questions for Eddie

1. T469. May the word after `--trace` count as a pattern only when it is
   no option, no last argument and no input file, a name that ends in
   `.anti` or `.antl` or that `link_is_input` takes? That changes the
   DESIGN of `--trace` in `src/antic/main.c` and the line of
   `docs/notes/hooks.md`. A module path that ends in a segment `anti` or
   `antl` then names no class through `--trace`. The other choice keeps
   the rule and writes in the usage that `--trace` stands after the
   source or before another option.
