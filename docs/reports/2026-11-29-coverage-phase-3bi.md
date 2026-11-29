# Batch 3bi of the third phase of coverage

By answer 5 of "Answers of 2026-11-17" in `docs/decisions.md`, this batch
is chosen by the branches the suite misses, and it runs the fuzzer.
`build/coverage/commit.txt` named `cdedd43c` and `clean`, and the two
commands of "Reusing a coverage run" in `docs/notes/hosts-and-harness.md`
printed nothing, since the commits after it change texts alone. The batch
therefore took the "after" run of batch 3bh as its "before" run. Of the
files that no earlier batch chosen by branches read, `src/antic/platform.c`
and `src/rt/platform_posix.c` miss the most branches, 14 each, but every
side they miss turns on an answer of the system, on the child between
`fork` and `exec` or on a process that ends before it writes its counts.
The batch read the scan of type arguments in `src/antic/parser_type.c`,
which missed 12 of its 220 branches, and the search of library files in
`src/antic/driver_search.c`, which missed 11 of its 146. It read them
against "Syntax" of "Generics" in `docs/anti-language-additions.md`, the
entries on array lengths and on `??T` in `docs/decisions.md`, "The
spaces" of `docs/notes/fmt.md` and the DESIGN comments of both files and
of `struct angles` in `src/anti/fmt.c`, whose scan mirrors the one of the
parser. The batch found T453 and T454 and fixed both. The next free id is
T455. The batch before found two, so the phase goes on.

## Findings

- T453, minor, fixed. The scan of the rule of C# in `parser_type.c` and
  the one of the formatter read a number or a name alone as the length of
  an array, so `size<[2 * 2]int>()` was refused with `` expected `;` ``
  and formatted as two comparisons. The length is a constant expression,
  so both scans now pass over it to the `]` that closes it, counting the
  brackets inside it.
- T454, minor, fixed. The formatter read `??` as the binary operator
  wherever it stood, so it wrote `let v: ?? int` and `size < ?? int > ()`.
  `??int` is `?` twice, so `??` now binds to the type after it where a
  value opens and after the `]` of a type, and the scan of the formatter
  reads it as the scan of the parser does.

## Commits

- `d51815ff` tests the sides of `parser_type.c`: `a < b >> 1`, a function
  type of no parameters whose result ends at the first half of a `>>`, a
  type named `lent` before `,` and `)`, and three refusals where `<` stays
  a comparison.
- `5bf38f32` tests the sides of `driver_search.c`: a cycle after imports
  of other modules, a library file that lacks its import after two that
  loaded, and a library file of the tests of `anti test` that reads as no
  library file. `4b4ce726` tests a duplicate library file that stands
  third.
- `49accaaa` lists T453 and T454 with their tests. `a9cd13d4` and
  `c711c03f` fix them.
- `56b4a656` tests `??` at the start of a type argument, and `6a37cedf` a
  framework that two library files of a build name.
- The docs commits of the records and of this report.

## Choices

- The new sources of T453 and T454 stood in the skip list of
  `run_fmt_canonical.cmake` while their findings were open, as its header
  says. The fixes removed them.
- The checker refuses a length from `size_of` in a type argument, so the
  program of T453 holds the other lengths. The refusal
  `generics_type_argument_array_whose_length_is_a_size` holds that one,
  where the list now opens.
- The fix of T454 changes the canonical form of `??` before a type. The
  one source of the tests that wrote `?? int`,
  `errors_optional_of_an_optional.anti`, stands in the new form.
- The case `damaged` of `run_anti_reuse.cmake` runs for a dev run of
  `anti test` alone. It is the one caller that checks the imports of a
  cached file without reading its header first.
- The fixture of `anti_build_framework` gained a second module that names
  CoreFoundation, so the build reads one framework twice.
- The six sides that stay unreached keep the rows of batches 3w and 3k or
  have new ones in the section of this batch in
  `docs/notes/unreached-guards.md`.

## Fuzzer

`cmake -DFIRST=50201 -DCOUNT=200 -P tools/fuzz/run.cmake` ran 50201 to
50400 at the default size in 151 s. No seed showed a find.

## Coverage

| | Before | After |
|---|---|---|
| Branches | 93.90%, 3563 missed of 58410 | 93.94%, 3542 missed of 58434 |
| Regions | 98.54%, 1285 missed of 88142 | 98.54%, 1283 missed of 88156 |
| Functions | 99.88%, 6 missed of 4809 | 99.88%, 6 missed of 4811 |
| Lines | 98.73%, 1253 missed of 98776 | 98.74%, 1249 missed of 98805 |

| File | Branches missed before | after |
|---|---|---|
| `src/antic/parser_type.c` | 12 of 220 | 3 of 228 |
| `src/antic/driver_search.c` | 11 of 146 | 4 of 146 |
| `src/anti/fmt.c` | 101 of 1406 | 96 of 1422 |

The run before, at `cdedd43c`, was that of batch 3bh. A run at
`56b4a656` had 8640 tests in 1103 s and found the framework read twice
missed, which `6a37cedf` tests. The run after it, at `6a37cedf`, had
8640 in 1101 s. Every test passed in each. `build/coverage/commit.txt`
names `6a37cedf` and `clean`, so the next batch can take the run.

## Suites

- Before each commit of code or tests, `./c test changed` ran the tests
  the change selects. It ran 8642 in 1068 s for `d51815ff` and
  `5bf38f32` together, since the change of `tests/runners/` selects every
  test, and 8643 in 1060 s for `4b4ce726`, whose new case of
  `tests/CMakeLists.txt` it tied to no test. `known_failures` failed
  there on the rows of T453 and T454, which stood in the working tree
  before their lines, and passed once the list commit held both. It ran
  8648 in 1079 s for `49accaaa`, 8649 in 1076 s for `a9cd13d4` and 8649
  in 1074 s for `c711c03f`, each through the skip list of
  `run_fmt_canonical.cmake`, 2472 in 53 s for `56b4a656` and 226 in 52 s
  for `6a37cedf`. Every other test passed.
- The host suite ran once before the push, in the parts `-I 1,2100`,
  `-I 2101,4300` and `-I 4301,8652`: 377 s, 283 s and 412 s. Every test
  passed.
- Both sanitizer suites ran once before the push, in the six parts of
  `asan`, up to test 8650. `asan` took 245 s, 185 s, 276 s, 168 s,
  113 s and 675 s, and `ubsan` 252 s, 186 s, 279 s, 167 s, 119 s and
  706 s. Every test passed.
- The host runs 8652 tests and each sanitizer tree 8650.
  `tests/known-failures.txt` holds the lines of T136, T138 and T432, as
  before.

## Pinned outputs

The fixes change the scan of a list of type arguments in an expression
and the formatter. The programs of `tests/emit-identity/` and
`tests/link-identity/` hold no such list, so
`tests/emit-identity/programs.sha256` and
`tests/link-identity/return42.macos-arm64.sha256` stand as they were.

## Questions for Eddie

- T454 changes the canonical form of `??` before a type from `?? int` to
  `??int`, as `docs/anti-syntax-overview.md` and `docs/decisions.md` write
  it. The fix follows "The spaces" of `docs/notes/fmt.md`, and a word from
  Eddie would settle it.
