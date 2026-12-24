# The answers of 2026-12-24 and the defects of the manual

This batch builds five of the six answers of 2026-12-24 and mends the first
defects of `docs/reports/2026-12-23-v2-manual.md`. An expert who wrote none of
the code accepted each part before its merge.

## What is new

- `v == 5` works where `v` may be empty. An empty `v` is equal to no value, so
  `v == 5` is false and `v != 5` is true. The other side may stand first.
- antic refuses a literal text in an `own` place, with the advice
  `text.copy("...")`, and the bytes of a literal in an `own []byte`. It refuses
  a write to the bytes of a literal too.
- No part of a value behind a `thread.Locked` leaves the function that `with`
  runs. A part may go into a collection or an object that the function makes,
  and back into the value. Chapter 13 has the rules with programs.
- `anti.fs` makes and removes a directory. `fs.remove` refuses a directory on
  every target. `anti.graphics` gives the width of a text, and `clear` covers
  what was drawn before it.
- A library for C exports the functions in the body of an exported struct or
  enum, also from an imported module.
- The names of the C header come from one list. Two items with one name in C are
  refused with a message that names both, across libraries as well.
- The line that `--lib static` prints names the library that stays and quotes its
  paths. `--lto full` and `--lto none` give two build ids.

## Two wrong programs

Two defects gave wrong results without a message, and both are mended.

- T1443: a call that may fail and gives an `int`, assigned to a `?int`, set no
  mark that the value is there. The program could read it as empty.
- T1444: a call that may fail and gives a pointer was taken where a `?T` stands.
  The program read the address as the value, or crashed.

## What the compiler still misses

The rule for `Locked` misses eight forms. Chapter 13 lists them, and so does the
entry `M-14` under "Provisional" of `docs/v2-decisions.md`. The most ordinary
one is a named function given to `with`. Each needs a mark in the signature of a
function or a check of every path, which is a larger change.

## The suites

Each suite ran once, on the commit 67ba0a775, beside other work on the Mac.

| Suite | Tests | Time | Failed |
|---|---|---|---|
| `host` | 7348 | 534 s | 1 |
| `asan` | 7346 | 1055 s | 0 |
| `ubsan` | 7346 | 1033 s | 0 |

The one failure was `link_identity_macos-arm64`, a pinned digest. The next
commit writes it, and the test passes there. Two tests skip on the Mac.

The pinned output of antic moved for one program alone, whose source had
changed. The old source still gives the old text on all six targets. The pinned
executable moved with the new functions of the runtime. With the old runtime
antic links the old bytes.

## In work

- `anti build` compiles the `.c` files of a project, the sixth answer. Eddie
  chose the form with a C compiler that `anti.toml` names.
- An `extern fn` and an `export fn` of one name become one function of C, for a
  library that leaves a function to its user. T1453.

## Open

- Points 5, 6, 7, 9 and 10 of the list of defects in the report of the manual.
- The known failures: T841, T921, T1064, T1101, T1105, T1106, T1110, T1113, T1400
  and T1426.
- The times of chapter 21 and the factor of `--memory-checks`.

## Question for Eddie

C++20 and C23 have newer reserved words, such as `concept`, `requires` and
`typeof`. A header with such a name does not compile there. Give these names a
trailing `_` as well? Recommended. It changes the C name of an item that has one
of them today.
