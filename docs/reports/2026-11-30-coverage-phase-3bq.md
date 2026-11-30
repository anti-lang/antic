# Batch 3bq of the third phase of coverage

By answer 5 of "Answers of 2026-11-17" in `docs/decisions.md`, this batch
is chosen by the branches the suite misses, and it runs the fuzzer.
`build/coverage/commit.txt` named `a7ae7bdd` and `clean`, and both commands
of "Reusing a coverage run" in `docs/notes/hosts-and-harness.md` printed
nothing, since the commits after it changed texts alone. The batch took
that run as its "before" run. Every file that misses more than 5 branches
was read by an earlier batch chosen by branches, or was left by 3bp. Five
files that no such batch read miss 5 each: `src/antic/lower_hash.c`,
`src/anti/bind.c`, `src/anti/check.c`, `src/rt/inject.c` and
`src/rt/mem.c`. The batch took the default hash in
`src/antic/lower_hash.c`, 5 of 118, and the command `anti bind` in
`src/anti/bind.c`, 5 of 60. It read the first against "Hashing and order"
under "Generics and collections" of `docs/decisions.md` and its DESIGN
comments, and compared the default `==` and the default hash on the parts
where they may part: zero of either sign in floats, arrays, tuples,
variants, `?T` and `f16`, a class reached through a pointer to its base,
and an `own` field whose class replaces `hash` and `equals`. Each pair
agreed. It read the second against "The bind command" of
`docs/decisions.md` and its DESIGN comments. It found T466 there, and T467
in `src/anti/project.c` beside it, and fixed both. The next free id is
T468. The phase goes on.

## Findings

- T466, major, fixed. `anti bind` took the module of a binding from the
  file name, or from `--module`, as it stood. `my-lib.json` gave
  `anti.my-lib` and `--module anti.fn` gave `anti.fn`. anti wrote the
  binding and ended with status 0, and antic refused it, since a segment
  of a module path is a lowercase identifier and no keyword.
- T467, major, fixed. `anti new` checked a package name for lowercase
  segments alone. `com.example.fn` and `anti.tools` gave projects that
  `anti build` refused, for the keyword and for the module path that the
  language keeps for its own libraries. Defect 7 of the audit of `anti`
  had refused other names for the same reason.

## Commits

- `cf900f02` lists T466 and T467, with the cases
  `api_module_not_a_module_path` and `api_module_a_keyword` of
  `tests/bind/messages.cmake` and `new_keyword_segment` and
  `new_reserved_path` of `tests/anti_messages.cmake`.
- `c5c83b07` fixes T466. `bind_run` checks the module before it reads its
  input, and `modpath_keyword` of `src/antic/modpath.c` gives the first
  segment that is a keyword. A `[provisional]` entry under "The bind
  command" records the refusal.
- `3bcff0bf` fixes T467 in `project_new`, and the entry on `anti new`
  under "The build command" names both refusals.
- `80fa2744` tests the header of `anti bind --header` under a file and
  where a directory of its name stands. It names the guards of both files
  in the section of batch 3bq of `docs/notes/unreached-guards.md`.
- The docs commit records the times and the counts in `CLAUDE.md`, the
  line on `anti new` in `docs/tooling.md`, the state file and this report.

## Choices

- Each refusal needs its message, so the fixes add three: one of `anti
  bind` and two of `anti new`. The feature freeze lets them in for the
  defects, as no refusal can do without one.
- `anti bind` checks the module in both forms of its input and before it
  reads it, so a refused run writes nothing. A module under `anti` stays
  the default of a binding, by the entry on its module.
- `manifest_name_valid` stays as it is. It reads the names of the
  manifest, the lock file and the index, whose modules antic refuses with
  its own message where a keyword stands.
- `src/rt/inject.c` was read as well and left. Its 5 sides are guards on
  the table of the injectable interfaces, whose descriptor, holder and
  thunk the whole-program pass writes for every entry. `src/anti/check.c`
  misses 5 that the section of `src/anti/check.c` names, and
  `src/rt/mem.c` misses guards on arguments that compiled code alone
  passes.
- Of the 5 sides of `src/anti/bind.c`, the batch reaches 2. The other 3
  and the 5 of `src/antic/lower_hash.c` stand in the note.

## Fuzzer

`cmake -DFIRST=51801 -DCOUNT=200 -P tools/fuzz/run.cmake` ran 51801 to
52000 at the default size in 161 s. No seed showed a find.

## Coverage

| | Before | After |
|---|---|---|
| Branches | 94.00%, 3516 missed of 58590 | 94.00%, 3514 missed of 58604 |
| Regions | 98.56%, 1270 missed of 88412 | 98.57%, 1269 missed of 88439 |
| Functions | 99.88%, 6 missed of 4823 | 99.88%, 6 missed of 4824 |
| Lines | 98.75%, 1237 missed of 99051 | 98.75%, 1237 missed of 99088 |

| File | Branches missed before | after |
|---|---|---|
| `src/antic/lower_hash.c` | 5 of 118 | 5 of 118 |
| `src/anti/bind.c` | 5 of 60 | 3 of 64 |
| `src/anti/project.c` | 1 of 26 | 1 of 30 |
| `src/antic/modpath.c` | 2 of 102 | 2 of 108 |

The run before, at `a7ae7bdd`, had 8693 tests in 1147 s. The run after, at
`80fa2744`, had 8699 tests in 1137 s. Every test of both passed. The fixes
add 14 branches, and the suite reaches each. `build/coverage/commit.txt`
names `80fa2744` and `clean`, so the next batch can take the run.

## Suites

- Before each commit of code or tests, `./c test changed` ran the tests
  the change selects. It ran 441 in 58 s for `cf900f02`, 1179 in 66 s for
  `c5c83b07`, 1179 in 55 s for `3bcff0bf` and 385 in 53 s for
  `80fa2744`. Every test passed, the listed ones as listed failures.
- The host suite ran once before the push, in the parts `-I 1,2100`,
  `-I 2101,4300` and `-I 4301,8711`: 383 s, 281 s and 503 s. Every test
  passed.
- Both sanitizer suites ran once before the push, in the six parts of
  `asan`, up to test 8709. `asan` took 257 s, 186 s, 286 s, 167 s,
  112 s and 676 s, and `ubsan` 257 s, 184 s, 282 s, 167 s, 120 s and
  709 s. Every test passed.
- The host runs 8711 tests and each sanitizer tree 8709.
  `tests/known-failures.txt` holds the lines of T136 and T138.

## Pinned outputs

No pinned output moved. The batch changed `anti`, and the function it
adds to `src/antic/modpath.c` has no caller in antic.

## Questions for Eddie

None. Both fixes refuse an input that the rules of a module path refuse
already.
