# Batch 3bg of the third phase of coverage

By answer 5 of "Answers of 2026-11-17" in `docs/decisions.md`, this batch
is chosen by the branches the suite misses, and it runs the fuzzer.
`build/coverage/commit.txt` named `c66d7102` and `clean`, and the two
commands of "Reusing a coverage run" in `docs/notes/hosts-and-harness.md`
printed nothing, since the commits after it change texts alone. The batch
therefore took the "after" run of batch 3bf as its "before" run. The files
above it that miss more branches were read by earlier batches chosen by
branches, and `src/antic/coff.c` serves no macOS target. The batch read the
statements of the parser in `src/antic/parser_stmt.c`, which missed 19 of
its 440 branches, the most of a file that no such batch had read. It read
one file, since its sides led into `postfix_links` and the `try` of
`src/antic/parser_expr.c`. It read them against "Errors" of
`docs/anti-object-model.md`, "Failing functions" and the entry on both
forms of a failing call in `docs/decisions.md`, T186 of
`docs/audit/tests-findings.md` and the DESIGN comments of both files. The
batch found T448 to T450 and fixed all three. The next free id is T451.
The batch before found none and this one found three, so the phase goes
on.

## Findings

- T448, major, fixed. A call takes one handler. A statement read a
  `catch` after its expression onto any call, and `parser_read_handler`
  cleared the handler the call held. The `let` of
  `let a = (half(3) catch fatal) catch e { yield 7; };`
  gave 7 where `catch fatal` stops the program, and the same held in a `let` that takes a tuple apart, an assignment, a
  statement and an arm. In a `let` the second `catch` now guards the
  value the handled call gives, and the others refuse it.
- T449, major, fixed. The `try` of `unary_level` wrote `HANDLE_TRY` over
  the handler that `postfix` had read, so `try half(3) catch e { yield 7;
  }` handed the error on where the source yields 7. `try` before a call
  that carries a handler is now refused as `try` before a value is.
- T450, minor, fixed. `postfix_links` read a `catch` after a link alone,
  so a call in parentheses with its `catch` after the closing parenthesis
  was refused as an argument, an operand and after `return`, while the
  statements took it. By the entry on both forms of a failing call and
  T186, `postfix_links` now reads it after a primary that is a call
  without a handler. Every `catch` after a call is then read there, so
  the statements of `parser_stmt.c` no longer read one onto a call.

## Commits

- `8f97c1ea` tests the sides of `parser_stmt.c`: a call in parentheses
  with its `catch` in five statements, a `for` whose step does not parse
  and a `try` block that the end of the file cuts. The second takes no
  branch the suite missed: the missed side of that condition is the one
  that the section of the batch in `docs/notes/unreached-guards.md` names
  at line 449.
- `5d855599` lists T448 to T450 with their nine tests.
- `16adb2f3`, `e750bb5c` and `f0432440` fix T448, T449 and T450. The fix
  of T450 also adds `import anti.lang` to the program of T450, which its
  `may fail` needs and which the refusal of the parser had hidden.
- `6002477d` tests a `catch` after a call in parentheses that names its
  error and no block. The run of coverage after the fixes found that side
  of the fix of T450 missed.
- `c278cd29` records the times and the counts in `CLAUDE.md`, the commits
  of the fixes in `docs/audit/tests-findings.md` and the section "The
  sides of batch 3bg" of `docs/notes/unreached-guards.md`.
- The docs commit of this report.

## Choices

- Two `[provisional]` lines under "Failing functions" in
  `docs/decisions.md` give a call one handler, since no entry names a
  second. Each refusal takes a message that the parser or the checker
  already gives a `catch` or a `try` after a value. The messages are
  `` `catch` here guards a `?*T`, found `int` ``, `` expected `;` ``,
  `` expected `}` `` and `` `try` stands before a call ``. The fifth is
  `` `catch` stands after a call here, and a `catch` that guards a pointer stands in a `let` ``.
  No message, option or form is new.
- T450 follows T186 and does not refuse the form in the statements. The
  entry on both forms of a failing call lets them stand wherever the call
  stands. The parentheses around a call change no other rule.
- The seven sides of `parser_stmt.c` that stay unreached have a row in the
  new section of `docs/notes/unreached-guards.md`.

## Fuzzer

`cmake -DFIRST=49801 -DCOUNT=200 -P tools/fuzz/run.cmake` ran 49801 to
50000 at the default size in 150 s. No seed showed a find.

## Coverage

| | Before | After |
|---|---|---|
| Branches | 93.86%, 3586 missed of 58408 | 93.88%, 3575 missed of 58396 |
| Regions | 98.53%, 1300 missed of 88140 | 98.54%, 1283 missed of 88121 |
| Functions | 99.88%, 6 missed of 4808 | 99.88%, 6 missed of 4808 |
| Lines | 98.72%, 1261 missed of 98775 | 98.73%, 1251 missed of 98756 |

| File | Branches missed before | after |
|---|---|---|
| `src/antic/parser_stmt.c` | 19 of 440 | 7 of 416 |
| `src/antic/parser_expr.c` | 10 of 590 | 10 of 602 |

The run before, at `c66d7102`, had 8589 tests in 1092 s. The run after the
fixes, at `f0432440`, had 8641 in 1186 s and found the side that
`6002477d` tests. The run after that commit had 8642 in 1179 s. Every test
passed in each. `build/coverage/commit.txt` names `6002477d` and `clean`,
so the next batch can take the run.

## Suites

- Before each commit of code or tests, `./c test changed` ran the tests
  the change selects: 2456 in 56 s for `8f97c1ea`, 2459 in 66 s for
  `5d855599`, 133 in 45 s for `16adb2f3`, 129 in 43 s for `e750bb5c`,
  2460 in 52 s for `f0432440` and 2456 in 52 s for `6002477d`. A new file
  of `tests/matrix/` registers its tests through the loop of the matrix,
  which selects the tests of that loop. Every test passed.
- The host suite ran once before the push, in the parts `-I 1,2100`,
  `-I 2101,4300` and `-I 4301,8616`: 375 s, 280 s and 406 s. Every test
  passed.
- Both sanitizer suites ran once before the push, in the six parts of
  `asan`, up to test 8614. `asan` took 244 s, 182 s, 276 s, 168 s,
  112 s and 667 s, and `ubsan` 250 s, 184 s, 275 s, 168 s, 118 s and
  697 s. Every test passed.
- The host runs 8616 tests and each sanitizer tree 8614.
  `tests/known-failures.txt` holds the lines of T136, T138 and T432, as
  before.

## Pinned outputs

The fixes change the parser alone, and the programs of
`tests/emit-identity/` and `tests/link-identity/` parse as before, so
`tests/emit-identity/programs.sha256` and
`tests/link-identity/return42.macos-arm64.sha256` stand as they were.

## Questions for Eddie

None. The two `[provisional]` lines of T448 and T449 wait for the review
of the provisional entries.
