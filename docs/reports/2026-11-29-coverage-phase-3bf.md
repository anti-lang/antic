# Batch 3bf of the third phase of coverage

By answer 5 of "Answers of 2026-11-17" in `docs/decisions.md`, this batch
is chosen by the branches the suite misses, and it runs the fuzzer.
`build/coverage/commit.txt` named `7d1e6697` and `clean`, but the three
commits since then change `tests/runners/run_test_areas_selection.cmake`,
`tests/test-areas.txt`, `tests/test_areas.cmake` and `tools/compile.sh`.
The rule of "Reusing a coverage run" in `docs/notes/hosts-and-harness.md`
therefore did not hold, and the batch ran `./c coverage` at HEAD
`752b0209` with every core. The files above them that miss more branches
were read by earlier batches chosen by branches. The batch read two of the
files with the most missed branches that no such batch had read: the
module of the LLVM text in `src/antic/llvm_emit.c`, which missed 15 of its
344 branches, and the module of the IR in `src/antic/ir.c`, which missed
14 of its 200. It read them against "Globals, sections and constructors"
of `docs/work-order-llvm-back-end.md`, the DESIGN comments of both files
and the rows of `ir.c` in `docs/notes/unreached-guards.md`. Each side ran
first through the antic of the coverage tree alone, with a profile of
its own. The batch found no defect. The next free id stays T448.

## Commits

- `b1e31197` tests the sides of `llvm_emit.c`. A library for C that
  declares `anti_rt_init` as an `extern fn` of the runtime gets one
  declaration of it beside the list of the constructors,
  `dump_llvm_init_declared_macos-arm64`. A program that loads a library,
  for macos-x86_64 at `v2`, roots the two conversions of `f16` first in
  the text of `--dump-llvm`, which holds no notice,
  `dump_llvm_plugin_host_f16_macos-x86_64`. Two functions whose frames
  pass the limit give one message, for the first, `error_frame_limit_first`.
  `unit_llvm_emit` adds a C name that starts with `$`, one that holds
  `-`, one with a byte past `z`, and a global of no bytes and of the
  alignment 0.
- `c66d7102` tests the sides of `ir.c`. A class of a library module
  fills the table of its base and that of its interface, each a class of
  another module, so lowering notes two writes of tables, which
  `modules_two_tables` builds in both modes. `unit_ir` compares constants
  that are missing, of two scalar types, of two functions and of two
  lengths, a global operand of `ir_same_scalar`, a name of no module and
  no unit, a start of the patterns of no module, and the records of a
  second function at one slot and of a second module of one class.
- `c2491ea8` records the times and the counts in `CLAUDE.md` and the
  section "The sides of batch 3bf" of `docs/notes/unreached-guards.md`.
- The docs commit of this report.

## Choices

- A side that no input reaches got a test of `unit_llvm_emit` or
  `unit_ir` where the function holds a contract of its own, such as the
  equality of two constants. The five sides of `llvm_emit.c` that stay
  unreached have a row in the new section: an empty name, a symbol of
  Mach-O without its `_`, a declaration whose signature fails, the
  notice beside the marker of a bundle and a C function reached by name.
  The sides of `ir.c` that stay unreached are the caps of `ir_index`,
  `ir_temp` and `ir_const_agg`, which the section of `ir.c` names.
- The two dumps are whole-file goldens, as the other cases of their loop
  are. The dump of the plugin host is a dev build, so it holds the module
  alone and not the standard library.

## Fuzzer

`cmake -DFIRST=49601 -DCOUNT=200 -P tools/fuzz/run.cmake` ran 49601 to
49800 at the default size in 152 s. No seed showed a find.

## Coverage

| | Before | After |
|---|---|---|
| Branches | 93.83%, 3605 missed of 58408 | 93.86%, 3586 missed of 58408 |
| Regions | 98.52%, 1304 missed of 88140 | 98.53%, 1300 missed of 88140 |
| Functions | 99.88%, 6 missed of 4808 | 99.88%, 6 missed of 4808 |
| Lines | 98.72%, 1264 missed of 98775 | 98.72%, 1261 missed of 98775 |

| File | Branches missed before | after |
|---|---|---|
| `src/antic/llvm_emit.c` | 15 of 344 | 5 of 344 |
| `src/antic/ir.c` | 14 of 200 | 4 of 200 |

The run before had 8584 tests in 1093 s, and the run after, at
`c66d7102`, 8589 in 1092 s. Every test passed in both. `src/rt/mem.c`
misses two more and `src/rt/sync.c` one fewer. The batch changed
neither. `build/coverage/commit.txt` names `c66d7102` and `clean`, so the
next batch can take the run.

## Suites

- Before each commit of tests, `./c test changed` ran the tests the
  change selects: 650 in 60 s for `b1e31197` and 219 in 55 s for
  `c66d7102`. The first run of the first commit failed `fmt_canonical`
  on the comment of the new dump program, which passed once it stood in
  its canonical form, and the run again passed every test.
- The host suite ran once before the push, in the parts `-I 1,2100`,
  `-I 2101,4300` and `-I 4301,8601`: 374 s, 278 s and 408 s. Every test
  passed.
- Both sanitizer suites ran once before the push, in the six parts of
  `asan`, up to test 8599. `asan` took 244 s, 182 s, 275 s, 168 s,
  112 s and 670 s, and `ubsan` 250 s, 185 s, 274 s, 169 s, 118 s and
  713 s. Every test passed.
- The host runs 8601 tests and each sanitizer tree 8599.
  `tests/known-failures.txt` holds the lines of T136, T138 and T432, as
  before.

## Pinned outputs

No commit of the batch changes code, so
`tests/emit-identity/programs.sha256` and
`tests/link-identity/return42.macos-arm64.sha256` stand as they were.

## Questions for Eddie

None. The batch found no defect, so it is the first empty batch after
batch 3be, which found three. A second empty batch ends the phase.
