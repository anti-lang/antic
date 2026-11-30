# Batch 3br of the third phase of coverage

By answer 5 of "Answers of 2026-11-17" in `docs/decisions.md`, this batch
is chosen by the branches the suite misses, and it runs the fuzzer.
`build/coverage/commit.txt` named `80fa2744` and `clean`, but the step of
the symbols of nested aggregates changed `src/antic/` and `tests/` after
it, so the first command of "Reusing a coverage run" in
`docs/notes/hosts-and-harness.md` printed files. The batch ran
`./c coverage` at `57e725ee` with every core as its "before" run. Every
file that misses more than 4 branches was read by an earlier batch chosen
by branches. The batch took the two files with the most missed branches
that no such batch read: the operations of simd structs in
`src/antic/lower_simd.c`, 4 of 160, and the cursor over a line of a trace
or a map, `src/anti/cursor.c`, 3 of 48. It read the first against "Simd
structs" of `docs/decisions.md`, `docs/notes/simd.md` and its DESIGN
comments. It read the second against "The symbols command" of
`docs/decisions.md` and the DESIGN comments of its callers in
`src/anti/syms.c`. It found no defect. The next free id stays T469. The
batches before found T465 to T467, so the phase goes on.

## Commits

- `f94a31a7` tests the sides. `types_simd_one_lane_load_and_store` of
  `tests/matrix/` loads and stores a simd struct of one lane, of `f64` and
  of `i64`, whose bounds check covers its one element. The trap
  `check_bounds_simd_one_lane` stops a load of it past the end.
  `types_simd_dot_of_f64_lanes` takes a dot of `f64` lanes below the
  vector cap, and its products of four lanes cancel only in the order of
  the halves. `types_simd_above_the_cap_select_of_byte_lanes` selects
  `u8` lanes above the cap, where the byte of the mask needs no widening.
  Three cases of `tests/anti-symbols/messages.cmake` resolve a frame
  through a tab, through `0X` and capitals, and through a map whose lines
  end in a CR.
- `5a38ca16` adds the section of batch 3br to
  `docs/notes/unreached-guards.md`, records the times and the counts in
  `CLAUDE.md` and holds the state file.

## Choices

- `src/rt/cpu.c` and `src/antic/antl_io.c` miss 3 branches each as well.
  The section of batch 3n names their guards, so the batch left both.
- One side of `src/antic/lower_simd.c` is left, a lane after the first
  in a loop over the lanes. It stands in the section of that file since
  batch 3j. The section of batch 3br says so and adds no row.
- A line of a trace that starts `module` and a tab stays as it came in.
  "Error origins and stack traces" in `docs/decisions.md` writes the line
  as `module <n>` with a blank, and the runtime writes it so. The batch
  kept the rule.

## Fuzzer

`cmake -DFIRST=52001 -DCOUNT=200 -P tools/fuzz/run.cmake` ran 52001 to
52200 at the default size in 169 s. No seed showed a find.

## Coverage

| | Before | After |
|---|---|---|
| Branches | 93.99%, 3527 missed of 58686 | 94.00%, 3524 missed of 58686 |
| Regions | 98.56%, 1274 missed of 88556 | 98.56%, 1274 missed of 88556 |
| Functions | 99.88%, 6 missed of 4832 | 99.88%, 6 missed of 4832 |
| Lines | 98.75%, 1244 missed of 99202 | 98.75%, 1244 missed of 99202 |

| File | Branches missed before | after |
|---|---|---|
| `src/antic/lower_simd.c` | 4 of 160 | 1 of 160 |
| `src/anti/cursor.c` | 3 of 48 | 0 of 48 |
| `src/rt/mem.c` | 5 of 39 | 6 of 39 |
| `src/rt/platform_posix.c` | 12 of 139 | 13 of 139 |
| `src/rt/text.c` | 12 of 395 | 13 of 395 |

The batch changed no file of `src/`. The last three rows each lost one
side that the run before reached, in code whose path depends on the
system and the timing of the run. The run before, at `57e725ee`, had 8707
tests in 1163 s. The run after, at `f94a31a7`, had 8720 tests in 1123 s.
Every test of both passed. `build/coverage/commit.txt` names `f94a31a7`
and `clean`, so the next batch can take the run.

## Suites

- Before the commit of the tests, `./c test changed` ran 2576 tests in
  69 s. They were the 128 of the areas and 2448 that the new files of
  `tests/matrix/`, the new trap and the new cases select. Every test
  passed.
- The host suite ran once before the push, in the parts `-I 1,2100`,
  `-I 2101,4300` and `-I 4301,8732`: 395 s, 285 s and 520 s. The third
  part failed `note_claims` on the section of the batch, written while it
  ran, which named `anti` in `src/anti/cursor.c`. It passed alone once the
  section stood right.
- Both sanitizer suites ran once before the push, in the six parts of
  `asan`, up to test 8730. `asan` took 254 s, 187 s, 286 s, 170 s,
  116 s and 681 s, and `ubsan` 254 s, 186 s, 278 s, 165 s, 119 s and
  708 s. Every test passed.
- The host runs 8732 tests and each sanitizer tree 8730.
  `tests/known-failures.txt` holds the lines of T136 and T138.

## Pinned outputs

No pinned output moved. The batch changed tests alone.

## Questions for Eddie

None.
