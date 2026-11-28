# Test selection, second set

This step builds the three answers of "Answers of 2026-11-28" in `docs/decisions.md`.
It starts at `95581f92`.

## Commits

- `edfea98e` records the three answers, removes the tag of the entry that counts
  `CLAUDE.md`, `README.md` and `CHANGELOG.md` with `docs/`, and adds three provisional
  entries: answer 2 for every name of a command, and the rules of
  `tests/known-failures.txt` and of `tests/CMakeLists.txt`.
- `67e9f746` builds answer 2. `test_areas` asks a test of `packaging` for no area by the
  names of its command and refuses one that carries `compiler`, `runtime`, `std` or
  `tool`. The four sections of the 147 tests of `packaging` name `packaging` alone.
- `3f334d19` builds answer 1 and the two lists. `src/antic/`, `src/rt/` and `src/std/`
  select `unit repo` in the map. The map takes two words more, `lines` for
  `tests/known-failures.txt` and `cases` for `tests/CMakeLists.txt`.
  `tests/test_areas.cmake` run as a script reads the words of each changed path and the
  changed lines of both files. `./c test changed` calls it in place of its own reader of
  the map, and the test `test_areas_selection` holds the three readings.
- `03628b1c` fixes `./c test changed`: it gave ctest the list of the tests that the
  changed files of `tests/` name as a path relative to the root. ctest of a preset
  reads it from the build tree. No named test ran since the step before. The measurement
  of a new refusal showed it.
- `49935ebe` records the times and the counts in `CLAUDE.md`.

## The rules

- `lines`: each line the change adds or removes names a test by its first word. A line
  that is empty, a comment or no test of the tree selects every test.
- `cases`: a list of cases is the arguments of a `foreach(case ...)` after its first
  line, or of a `set(<name>_cases ...)` that a `foreach(case IN LISTS <name>_cases)`
  reads. A changed line of such a list selects the tests whose registration the list of
  `ctest --show-only=json-v1` places in the body of the loop. A line that is empty or a
  comment alone, outside a text that spans lines, selects no test. A hunk that removes
  cases and adds none, any other line and a loop that registers no test select every
  test.
- The 43 loops of `tests/CMakeLists.txt` register 2 to 227 tests each. The refusals of
  `tests/errors/` are the largest, 227, then those of `tests/modules/`, 82.

## Areas

| Area | Tests before | Tests after |
|---|---|---|
| `compiler` | 8486 | 8362 |
| `runtime` | 8502 | 8368 |
| `std` | 8502 | 8368 |
| `tool` | 1116 | 1071 |
| `packaging` | 147 | 147 |
| `repo` | 61 | 61 |
| `unit` | 67 | 67 |

No path selects `std` now. `tools/fuzz/` selects `compiler`, and `src/native/`,
`LICENSES/` and `LICENSE` select `runtime`.

## Measurements

Each change was made in the tree, measured with `./c test changed` and reverted. The
wall time holds the build.

| Change | Selected | Wall time |
|---|---|---|
| one empty line in `src/antic/lexer.c` | 128: `repo`, `unit` | 37 s |
| the same, a refusal `tests/errors/selection_probe.anti` with its `.err` and its case | 603: 128 and 475 named, 228 of them by the case | 58 s |
| the line of T432 removed from `tests/known-failures.txt` and its row `fixed` | 129: the test of T432, `repo`, `unit`, none run | no run |
| one empty line in `src/anti/build.c` | 1138: `tool`, `repo`, `unit` | 83 s |

The step before measured 8553 tests in 1056 s for the first change and 1182 tests in
263 s for the last. Of the 475 named tests of the second change, the directory
`tests/errors` names most: a new file there selects every test that runs in it. ctest
ran 533 of them, with the fixtures they need. The new refusal passed.

## Suites

`./c test changed` selected every test before `67e9f746` and `3f334d19`, which change
`tests/runners/` and `tests/*.cmake`: 1136 s and 1163 s. Before `3f334d19`,
`source_tree` failed on the new runner while git did not know it, and passed once it
stood in the index. Before `03628b1c` it selected `packaging`, `repo` and `unit`, 275
tests in 321 s. The host suite ran as `ctest -I 1,2100`, `-I 2101,4300` and
`-I 4301,8582`: 406 s, 295 s and 423 s. Each sanitizer suite ran in the six parts of
`asan`, the last up to test 8580: `asan` 256 s, 190 s, 277 s, 169 s, 112 s and 667 s,
`ubsan` 255 s, 185 s, 277 s, 168 s, 121 s and 706 s. Every test passed. The host tree
holds 8582 tests and each sanitizer tree 8580, one more than before, `test_areas_selection`.

## Questions for Eddie

1. A change of `tests/CMakeLists.txt` outside a list of cases, such as a new `add_test`
   or a new call of a helper, still selects every test. Should a new registration
   select the tests it adds?
2. A new file of `tests/errors/` selects every test that runs in that directory, by the
   rule `named` of "Answers of 2026-11-25": 475 tests here, in 5 s. Is that the
   selection you want?
3. A change of `tests/CMakeLists.txt` of comments alone selects no test of its own,
   and `./c test changed` still runs `unit` and `repo` for it. Is that right?
