# Batch 3be of the third phase of coverage

By answer 5 of "Answers of 2026-11-17" in `docs/decisions.md`, this batch
is chosen by the branches the suite misses, and it runs the fuzzer.
`build/coverage/commit.txt` did not exist, since the last run of coverage
came before the step that writes it, so the batch could not reuse a run by
"Reusing a coverage run" in `docs/notes/hosts-and-harness.md`.
`./c coverage` at HEAD `8aec4297` gave the ranking. The batch read the two
files that missed the most branches and that no batch chosen by branches
had read: the libraries for C in `src/antic/driver_library.c`, which missed
19 of its 149 branches, and the link of a program in
`src/antic/driver_link.c`, which missed 18 of its 290. It read them against
"Build tool and distribution", "Libraries and runtime" and "CPU levels" in
`docs/decisions.md`, "Versioning" and "Runtime" in
`docs/libraries-for-c.md`, "CPU levels" in
`docs/anti-language-additions.md` and the DESIGN comments of both files.
The batch found T445 to T447 and fixed all three. The next free id is
T448. The batch before found three, and this one found three, so the
phase goes on.

## Findings

- T445, major, fixed. `--lib shared --soname --package-version 1.300.0`
  for macOS ran the link, which ld64.lld refused with `-current_version
  1.300.0: malformed version`. A version of Mach-O packs three numbers
  into 16, 8 and 8 bits, and the grammar of `anti.toml` takes up to nine
  digits a part. `soname_parts` now refuses a version of macOS that is
  not one to three numbers of at most 65535, 255 and 255 before the link.
- T446, major, fixed. The line that a static library for macOS prints
  named the frameworks of `anti.raylib` alone. A module of `link
  framework`, which `anti build` passes as `--framework`, printed a line
  without it, and the C program the line links lacked the symbols of the
  framework. `build_static` now names each framework once after the
  runtime, through `link_line_frameworks` of `src/antic/linker.c`.
- T447, major, fixed. A static library of `anti.regex` below the default
  level of its target was written, and its line named PCRE2 of the
  default level, where a shared library of the same module is refused.
  `build_static` now asks `driver_natives_fit` of `driver_link.c` first,
  the check of `driver_native_inputs`, and refuses with its message.

## Commits

- `80d53f6b` lists T445 to T447, with a case of
  `tests/antic_messages.cmake` for T445 and T447 and the case
  `framework_static` of `tests/runners/run_antic_options.cmake` for T446.
- `1a411cb7` fixes T445, `819259e3` T446 and `71b78eb3` T447.
- `3a558e31` tests the sides of `driver_library.c` that the suite
  missed. Two put a header and a list of the exported names in place of
  a directory. One builds a shared library of an archive without
  `ld64.lld`. One injects a fault into the compile of the copy of the
  package header. One gives the marker a package name with capitals,
  digits and a byte past `z`.
- `264ec807` tests the sides of the fixes of T445 and T446.
  `7d1e6697` tests the side of a byte past `9` that the first run of
  coverage after the batch named.
- `83ec3529` records the times, the counts, the hashes of the fixes and
  the section "The sides of batch 3be" of
  `docs/notes/unreached-guards.md`.
- The docs commit of this report.

## Choices

- T445 is a gap of the specification, which names the two options of
  macOS and no bound. The smallest option refuses the version, since a
  number that is cut names another version. One `[provisional]` line
  under "Build tool and distribution" of `docs/decisions.md` records it.
  The fix needs its message: without it the build reaches the link,
  which is the defect.
- The line of T446 names the frameworks of `--framework` first and then
  those of the library files, each once. They stand after the runtime and
  the native libraries, as the link of a program takes them. A second
  `[provisional]` line records the order.
- The fix of T447 adds no message. A static library takes the message of
  a shared library and of a program.

## Fuzzer

`cmake -DFIRST=49401 -DCOUNT=200 -P tools/fuzz/run.cmake` ran 49401 to
49600 at the default size in 154 s. No seed showed a find.

## Coverage

| | Before | After |
|---|---|---|
| Branches | 93.80%, 3620 missed of 58374 | 93.82%, 3607 missed of 58408 |
| Regions | 98.52%, 1305 missed of 88085 | 98.52%, 1305 missed of 88140 |
| Functions | 99.88%, 6 missed of 4803 | 99.88%, 6 missed of 4808 |
| Lines | 98.72%, 1264 missed of 98705 | 98.72%, 1264 missed of 98775 |

| File | Branches missed before | after |
|---|---|---|
| `src/antic/driver_library.c` | 19 of 149 | 9 of 179 |
| `src/antic/driver_link.c` | 18 of 290 | 18 of 292 |

The run before had 8570 tests in 1320 s, and the run after, at
`7d1e6697`, 8584 in 1146 s. Every test passed in both. The fixes added 30
branches to `driver_library.c` and two to `driver_link.c`, and the suite
takes each of the new ones. `src/rt/mem.c` misses one fewer,
`src/rt/platform_posix.c` three fewer and `src/rt/plugin.c` one more.
The batch changed none of the three. The sides of the two files that the
suite still misses are the guards of "The sides of batch 3be" and of the
earlier sections of `docs/notes/unreached-guards.md`, and the sides that
the line in "Not in this note" names. `build/coverage/commit.txt` names
`7d1e6697` and `clean`, so the next batch can take the run.

## Suites

- Before each commit of code, `./c test changed` ran the tests the change
  selects, and `CLAUDE.md` holds each count and time. Every test passed
  in each.
- The host suite ran once before the push, in the parts `-I 1,2100`,
  `-I 2101,4300` and `-I 4301,8596`: 385 s, 283 s and 416 s. Every test
  passed.
- Both sanitizer suites ran once before the push, in the six parts of
  `asan`, up to test 8594. `asan` took 247 s, 183 s, 278 s, 171 s,
  111 s and 664 s, and `ubsan` 260 s, 186 s, 278 s, 171 s, 122 s and
  731 s. Every test passed.
- The host runs 8596 tests and each sanitizer tree 8594.
  `tests/known-failures.txt` holds the lines of T136, T138 and T432.

## Pinned outputs

No fix moves an output, so `tests/emit-identity/programs.sha256` and
`tests/link-identity/return42.macos-arm64.sha256` stand as they were.

## Questions for Eddie

None. The two `[provisional]` lines of T445 and T446 wait for the review
of the tag, as every such line does.
