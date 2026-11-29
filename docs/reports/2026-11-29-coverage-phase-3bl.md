# Batch 3bl of the third phase of coverage

By answer 5 of "Answers of 2026-11-17" in `docs/decisions.md`, this batch
is chosen by the branches the suite misses, and it runs the fuzzer.
`build/coverage/commit.txt` named `4fa96abb` and `clean`, and the two
commands of "Reusing a coverage run" in `docs/notes/hosts-and-harness.md`
printed nothing, since the commits after it change texts alone. The batch
therefore took the "after" run of batch 3bk as its "before" run. Every file
that misses more than 10 branches was read by an earlier batch chosen by
branches, apart from `src/antic/platform.c` and `src/rt/platform_posix.c`,
which batch 3bi passed over. `src/antic/whole_tables.c` misses 48 of its
560, and batch 3af read its trampolines alone, against the reflection
runtime. The batch read the rest of it: the registry, the parse of a
signature, the slots, the providers of injection and their cycles, and the
versions of a provided interface. It read as well `src/rt/object.c`, the
walks of the runtime, which missed 9 of its 488 and which no batch had
named. It read both against "Object model", "Injection", "Versions" and
"Generics and collections" in `docs/decisions.md` and the DESIGN comments
of both files. The batch found T457 and T458 and fixed both. The next free
id is T459. The phase goes on.

## Findings

- T457, minor, fixed. Every trampoline of `reflect.call` compared the count
  of the arguments with the result type `i64`, where a comparison of the IR
  gives an `i8`. The verifier refused every trampoline after the pass over
  the whole program, and `antic --dump-opt` of any program that calls
  `reflect.call` stopped with an internal error. A program ran as it
  should, since the LLVM text stored the bit as an `i64` and read its low
  byte. `unit_whole` now runs the verifier after the pass.
- T458, major, fixed. `to_text` of a collection wrote a slice of arrays as
  `[]`, with no element, as the element of a `List` and as a field of a
  struct in one. `show_row` of `src/rt/object.c` took the size of one
  element from the type id that `anti_rt_pointee_type` gives an array of
  levels, which names no scalar. A slice of arrays now writes each array
  through the levels of its descriptor, as a pointer to one does.

## Commits

- `0c6bd7b3` tests the sides of the providers and the versions: a provider
  that gives no pointer, an entry of `--inject` whose interface name is the
  start of another, a chain of default providers without a cycle, four
  damaged descriptors in `unit_whole`, enums whose names start with the
  names of other types, and own arrays of an enum through `serialize`.
- `86943008` lists T457, and `597fd9de` fixes it.
- `6a7ca524` tests an enum whose name starts with another enum and a dot,
  in `modules_reflect_enum_names`, and lets `run_modules.cmake` make the
  directories of a library module below `com/example`.
- `f306e3c4` tests an exported singleton against the registry, an enum
  over `i64` through `reflect.call`, a pointer to an array of 17 levels
  through `serialize`, nine damaged signatures and function lists, and a
  descriptor cut before its size.
- `131272b5` lists T458, and `3b2edbb5` fixes it.
- `72c3d2bf` tests the chain of providers in the other order, whose search
  finds a walk that ended.
- `2a3f1e46` names the guards of both files in the section of batch 3bl of
  `docs/notes/unreached-guards.md`.
- The docs commit of the records and this report.

## Choices

- Of the 48 sides of `whole_tables.c`, the batch reached 24. Most of the other
  24 guard records that lowering writes in one shape alone. The rest guard
  a flag that both callers pass and a third function of one provider path.
  One guards a descriptor that holds a record without the items before it. The note
  names each.
- Only a library file written by hand carries a damaged descriptor or
  signature. The batch therefore damages them in the unit test of the
  pass, as the earlier cases of `provides_from_library` and
  `skips_signatures` do.
- Of the 9 sides of `object.c`, the batch reached 3. The other 6 guard a
  descriptor that lowering always writes, an array length below 1 and an
  element of no size.

## Fuzzer

`cmake -DFIRST=50801 -DCOUNT=200 -P tools/fuzz/run.cmake` ran 50801 to
51000 at the default size in 158 s. No seed showed a find.

## Coverage

| | Before | After |
|---|---|---|
| Branches | 93.95%, 3537 missed of 58446 | 94.00%, 3507 missed of 58452 |
| Regions | 98.55%, 1279 missed of 88178 | 98.56%, 1274 missed of 88188 |
| Functions | 99.88%, 6 missed of 4813 | 99.88%, 6 missed of 4813 |
| Lines | 98.74%, 1245 missed of 98823 | 98.74%, 1241 missed of 98832 |

| File | Branches missed before | after |
|---|---|---|
| `src/antic/whole_tables.c` | 48 of 560 | 24 of 560 |
| `src/rt/object.c` | 9 of 488 | 6 of 494 |

The run before, at `4fa96abb`, was that of batch 3bk. A first run after,
at `3b2edbb5`, had 8660 tests in 1133 s and showed one side of the search
for a cycle still missed, which `72c3d2bf` reaches. The run after, at
`72c3d2bf`, had 8662 tests in 1127 s, and every test passed.
`build/coverage/commit.txt` names `72c3d2bf` and `clean`, so the next
batch can take the run.

## Suites

- Before each commit of code or tests, `./c test changed` ran the tests
  the change selects. It ran 705 in 76 s for `0c6bd7b3`, after a first run
  in which `emit_identity` failed on the new program until its manifest
  stood written, 128 in 35 s for `86943008`, 128 in 38 s for `597fd9de`,
  8668 in 1114 s for `6a7ca524`, whose change of `tests/runners/` selects
  every test, 208 in 47 s for `f306e3c4`, 206 in 43 s for `131272b5`, 207
  in 41 s for `3b2edbb5` and 242 in 59 s for `72c3d2bf`. Every test
  passed.
- The host suite ran once before the push, in the parts `-I 1,2100`,
  `-I 2101,4300` and `-I 4301,8674`: 378 s, 280 s and 422 s. Every test
  passed.
- Both sanitizer suites ran once before the push, in the six parts of
  `asan`, up to test 8672. `asan` took 248 s, 185 s, 279 s, 168 s,
  112 s and 675 s, and `ubsan` 257 s, 188 s, 278 s, 167 s, 120 s and
  709 s. Every test passed.
- The host runs 8674 tests and each sanitizer tree 8672.
  `tests/known-failures.txt` holds the lines of T136, T138 and T432, as
  before.

## Pinned outputs

`tests/emit-identity/programs.sha256` gained the six texts of each of the
two new programs `inject_chain` and `inject_chain_ended`, and no digest
moved: no program of `tests/programs/` calls `reflect.call`, so the fix of
T457 moves none. The fix of T458 changes the runtime, so
`tests/link-identity/return42.macos-arm64.sha256` holds the digest of
return42 that the Mac writes now.

## Questions for Eddie

- A nested type `console` of a class `app` of module `com.example` has
  the symbol `com.example.app.console`, which is that of a class `console`
  of module `com.example.app`. A program that imports both modules gets
  "out/com/example/app.antl is damaged at byte 2610", though neither file
  is damaged. Should antic refuse such a pair with a message that names
  the two types, or give the nested type a symbol of its own? The batch
  gave it no id, since the specifications are silent on which.
