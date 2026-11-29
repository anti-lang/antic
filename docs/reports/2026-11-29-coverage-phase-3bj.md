# Batch 3bj of the third phase of coverage

By answer 5 of "Answers of 2026-11-17" in `docs/decisions.md`, this batch
is chosen by the branches the suite misses, and it runs the fuzzer.
`build/coverage/commit.txt` named `6a37cedf` and `clean`, and the two
commands of "Reusing a coverage run" in `docs/notes/hosts-and-harness.md`
printed nothing, since the commits after it change texts alone. The batch
therefore took the "after" run of batch 3bi as its "before" run. Every file
that misses more branches was read by an earlier batch chosen by branches,
apart from `src/antic/platform.c` and `src/rt/platform_posix.c`, which
batch 3bi passed over. The batch read the default `==` in
`src/antic/lower_eq.c`, which missed 11 of its 174 branches, and the tree
of a JSON document in `src/anti/jsontree.c`, which missed 11 of its 121.
It read them against "Hashing and order" of
`docs/anti-language-additions.md`, "Ownership and copies" of
`docs/anti-object-model.md`, the entry on `anti.raylib` under "The bind
command" in `docs/decisions.md` and the DESIGN comments of both files. The
batch found T455 and fixed it. The next free id is T456. The batch before
found two, so the phase goes on.

## Findings

- T455, minor, fixed. The reader of `src/anti/jsontree.c` refused a number
  that is no JSON number, such as `01`, after the scan of `src/rt/json.c`
  had moved past its bytes. `anti bind` therefore named the column after
  the number, where the refusal of every other value names its first byte.
  `read_value` now moves the scan back to the start of the number first.

## Commits

- `4b1c8b8c` tests the sides of `json_integer` of `jsontree.c`: a value of
  an enum of `1.5` and a value without its number, each of which `anti
  bind` warns is no integer.
- `eb8b53c9` lists T455 with its case `json_number` of
  `tests/bind/messages.cmake`. `c169fc36` fixes it.
- `c90bd84b` names the guards of both files in the section of batch 3bj of
  `docs/notes/unreached-guards.md`.
- The docs commits of the records and of this report.

## Choices

- All 11 sides that `lower_eq.c` misses are guards: a base of a class that
  is no class, a part or a field of no kind, the hidden lock of a
  synchronized class as a part, an `own` field of a type that the checker
  refuses and a name that the root class lacks. A struct takes neither
  `own` nor `transient`, so its fields compare as parts.
- Of the 11 sides of `jsontree.c`, the batch reached three. The other
  eight are guards. Five guard what `snprintf` writes and the sizes of
  buffers and lists, one a second scan of a string the first scan took.
  Two guard members of the JSON dump of clang that clang writes as `true`
  alone.

## Fuzzer

`cmake -DFIRST=50401 -DCOUNT=200 -P tools/fuzz/run.cmake` ran 50401 to
50600 at the default size in 154 s. No seed showed a find.

## Coverage

| | Before | After |
|---|---|---|
| Branches | 93.94%, 3542 missed of 58434 | 93.95%, 3535 missed of 58434 |
| Regions | 98.54%, 1283 missed of 88156 | 98.55%, 1282 missed of 88156 |
| Functions | 99.88%, 6 missed of 4811 | 99.88%, 6 missed of 4811 |
| Lines | 98.74%, 1249 missed of 98805 | 98.74%, 1249 missed of 98806 |

| File | Branches missed before | after |
|---|---|---|
| `src/antic/lower_eq.c` | 11 of 174 | 11 of 174 |
| `src/anti/jsontree.c` | 11 of 121 | 8 of 121 |

The run before, at `6a37cedf`, was that of batch 3bi. The run after, at
`c90bd84b`, had 8643 tests in 1124 s, and every test passed.
`build/coverage/commit.txt` names `c90bd84b` and `clean`, so the next
batch can take the run.

## Suites

- Before each commit of code or tests, `./c test changed` ran the tests
  the change selects. It ran 380 in 56 s for `4b1c8b8c`, 381 in 52 s for
  `eb8b53c9`, the test of its line of `tests/known-failures.txt` among
  them, and 1163 in 67 s for `c169fc36`, whose change of `src/anti/`
  selects the areas `repo`, `tool` and `unit`. Every test passed.
- The host suite ran once before the push, in the parts `-I 1,2100`,
  `-I 2101,4300` and `-I 4301,8655`: 376 s, 280 s and 412 s. Every test
  passed.
- Both sanitizer suites ran once before the push, in the six parts of
  `asan`, up to test 8653. `asan` took 246 s, 184 s, 276 s, 167 s,
  113 s and 673 s, and `ubsan` 252 s, 185 s, 276 s, 166 s, 120 s and
  699 s. Every test passed.
- The host runs 8655 tests and each sanitizer tree 8653.
  `tests/known-failures.txt` holds the lines of T136, T138 and T432, as
  before.

## Pinned outputs

The fix changes the reader of JSON of `anti` alone. antic and the runtime
stand as they were, so `tests/emit-identity/programs.sha256` and
`tests/link-identity/return42.macos-arm64.sha256` stand as they were.

## Questions for Eddie

None.
