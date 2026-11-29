# Test selection, third set

This step builds the three answers of "Answers of 2026-11-28, second set" in
`docs/decisions.md`. It starts at `c32de0dc`.

## Commits

- `c8abc1a5` records the three answers. Answer 1 narrows the provisional entry of the
  `cases` rule for the lines a change adds, and that entry keeps its tag. Answers 2 and
  3 confirm what is built. A new provisional entry gives the reading of an added line.
- `be74abed` builds answer 1 in `tests/test_areas.cmake`. The function
  `test_areas_commands` reads the lines each command of a CMake file spans, outside
  texts and comments. `test_areas_selection` holds eight new cases, and five of them
  failed before the change.
- The last commit records the times and the counts in `CLAUDE.md`, with this report.
- No defect came up, and no finding changed.

## The rule

- A line that a change adds to `tests/CMakeLists.txt` outside a list of cases ties to
  the command it stands in. The command ties to the tests whose chain of frames in
  `ctest --show-only=json-v1` holds its first line in that file, the reading of the
  lists of cases. A new `add_test` and a new call of a helper whose `add_test` stands in
  the body of the helper both select the tests they register.
- A removed or changed line outside a list selects every test. So does an added command
  that registers no test, such as `set(...)`, `function(...)` or
  `antic_test_area(...)`, and an added line of a command whose first line the change
  keeps.
- A comment or an empty line still selects nothing, and a new file of `tests/errors/`
  still selects the tests of its directory.
- A new test with a new runner selects every test, by the line `tests/runners/ all` of
  the map.

## Measurements

Each change was made in the tree, measured with `./c test changed` and reverted. The
wall time holds the configure step and the build.

| Change | Selected | Wall time |
|---|---|---|
| `add_test(NAME selection_probe COMMAND "${CMAKE_COMMAND}" -E true)` appended | 129: the probe, `repo` and `unit` | 52 s |
| `add_expect_test(selection_probe_helper ...)` appended, over two lines | 129: the new test, `repo` and `unit` | 52 s |
| a second space in the line `add_test(NAME unit_signal ...)` | every test, 8596 | 1127 s |

The two appended tests stand after the last `antic_test_area()` of the file, so they
carry no area, and `test_areas` refused each of them: "selection_probe carries no area".
A new test of the suite stands in a section, and the guard then passes. Before
`be74abed` each of the two changes selected every test.

## Suites

`./c test changed` selected every test before `be74abed`, which changes `tests/runners/`
and `tests/*.cmake`: 8596 tests in 1123 s, all passed. The host suite ran as
`ctest -I 1,2100`, `-I 2101,4300` and `-I 4301,8596`: 387 s, 285 s and 429 s.
Each sanitizer suite ran in the six parts of `asan`, the last up to test 8594:
`asan` 251 s, 185 s, 274 s, 168 s, 112 s and 671 s, `ubsan` 251 s, 183 s, 275 s,
168 s, 117 s and 694 s. Every test passed. The host tree holds 8596 tests and each
sanitizer tree 8594, as before the step.

## Questions for Eddie

None.
