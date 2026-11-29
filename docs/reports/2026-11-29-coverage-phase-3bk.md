# Batch 3bk of the third phase of coverage

By answer 5 of "Answers of 2026-11-17" in `docs/decisions.md`, this batch
is chosen by the branches the suite misses, and it runs the fuzzer.
`build/coverage/commit.txt` named `c90bd84b` and `clean`, and the two
commands of "Reusing a coverage run" in `docs/notes/hosts-and-harness.md`
printed nothing, since the commits after it change texts alone. The batch
therefore took the "after" run of batch 3bj as its "before" run. Every file
that misses more than 10 branches was read by an earlier batch chosen by
branches, apart from `src/antic/platform.c` and `src/rt/platform_posix.c`,
which batch 3bi passed over. Five files miss 10. The batch read the two of
them with sides a test can reach: the parts of a declaration in
`src/antic/parser_decl.c`, which missed 10 of its 416 branches, and the C
side of `anti.fs` in `src/rt/fs.c`, which missed 10 of its 87. It read them
against "Versions" of `docs/anti-language-additions.md`, the entries on
`compatible` and on `anti.fs` in `docs/decisions.md` and the DESIGN
comments of both files. The batch found T456 and fixed it. The next free id
is T457. The batch before found one, so the phase goes on.

## Findings

- T456, major, fixed. antic took a `compatible` line whose number is not
  written in decimal digits: `0x2`, `1_0`, `1.5e3` and the part `0x2` of
  `1.1.0x2`. `parser_compatible_line` kept the source text of any integer
  or float, and `version_part` of `src/rt/plugin.c` reads the digits of a
  part before the first byte that is no digit. The load of a plugin
  therefore compared against the floor 0, 1, 1.5 or 1.1.0. The parser now
  refuses such a number with the message of a line that names no version,
  which no program reached before, so it left `tests/diagnostics-open.txt`.
  A `[provisional]` line under the entry on `compatible` in
  `docs/decisions.md` records the choice. It needs no new message.

## Commits

- `4bbd5357` tests the sides of `src/rt/fs.c`: `unit_fs` lists a directory
  of the entries `a`, `ab` and `.a`, and the case `read_memory` of
  `faults_conf` fails the read of the configuration with `ENOMEM`, which
  the reader gives as `EIO`.
- `90dd7426` lists T456 with four refusals of `tests/matrix/`, one per
  spelling. `f408b5fe` fixes it.
- `4fa96abb` names the guards of both files in the section of batch 3bk of
  `docs/notes/unreached-guards.md`.
- The docs commits of the records, the state file and this report.

## Choices

- All 10 sides that `parser_decl.c` missed are guards: `internal` before a
  member, which no caller of `member_level` passes on, a `compatible`
  line without a number, which the class body never hands over, and the
  class and nested types of `parser_members_of`, which reads the body of
  an enum alone. The fix adds a test of the kind of the token whose two
  sides are guards for the same reason.
- Of the 10 sides of `fs.c`, the batch reached four. The other six guard
  lengths no path or name of a test reaches, a size above `SIZE_MAX` and a
  short read that sets no error.
- Of the other files that miss 10, `src/anti/build.c` misses the failure of
  `target_host` and guards that serve no macOS target, `src/anti/repo.c`
  second checks of names that `src/anti/deps.c` checks first, and
  `src/rt/fault.c` the seam of the tests itself.

## Fuzzer

`cmake -DFIRST=50601 -DCOUNT=200 -P tools/fuzz/run.cmake` ran 50601 to
50800 at the default size in 160 s. No seed showed a find.

## Coverage

| | Before | After |
|---|---|---|
| Branches | 93.95%, 3535 missed of 58434 | 93.95%, 3537 missed of 58446 |
| Regions | 98.55%, 1282 missed of 88156 | 98.55%, 1279 missed of 88178 |
| Functions | 99.88%, 6 missed of 4811 | 99.88%, 6 missed of 4813 |
| Lines | 98.74%, 1249 missed of 98806 | 98.74%, 1245 missed of 98823 |

| File | Branches missed before | after |
|---|---|---|
| `src/antic/parser_decl.c` | 10 of 416 | 10 of 428 |
| `src/rt/fs.c` | 10 of 87 | 6 of 87 |

The run before, at `c90bd84b`, was that of batch 3bj. The run after, at
`4fa96abb`, had 8648 tests in 1131 s, and every test passed.
`build/coverage/commit.txt` names `4fa96abb` and `clean`, so the next
batch can take the run. The missed branches rose by two, the guard of the
kind of the token in the fix.

## Suites

- Before each commit of code or tests, `./c test changed` ran the tests
  the change selects. It ran 214 in 54 s for `4bbd5357`, 2473 in 52 s for
  `90dd7426`, whose new files of `tests/matrix/` select the loop of the
  matrix, and 132 in 45 s for `f408b5fe`. Every test passed.
- The host suite ran once before the push, in the parts `-I 1,2100`,
  `-I 2101,4300` and `-I 4301,8660`: 391 s, 287 s and 440 s. Every test
  passed.
- Both sanitizer suites ran once before the push, in the six parts of
  `asan`, up to test 8658. `asan` took 250 s, 186 s, 280 s, 164 s,
  112 s and 681 s, and `ubsan` 260 s, 184 s, 279 s, 165 s, 117 s and
  707 s. Every test passed.
- The host runs 8660 tests and each sanitizer tree 8658.
  `tests/known-failures.txt` holds the lines of T136, T138 and T432, as
  before.

## Pinned outputs

The fix refuses a source that antic took before and changes no output of
a program it takes, so `tests/emit-identity/programs.sha256` and
`tests/link-identity/return42.macos-arm64.sha256` stand as they were.

## Questions for Eddie

- A new case of a list `tests/std/*.faults` or `tests/programs/*.faults`
  registers no test until the tree is configured again, since
  `tests/CMakeLists.txt` names those lists as no dependency of the
  configure step, as it names `tests/plugin/<host>.faults`. The batch ran
  `cmake build/host` by hand. Should those lists reconfigure the tree as
  the lists of the plugins do?
