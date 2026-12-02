# Reuse map of the code outside the compiler

A map of `src/rt/`, `src/std/`, `src/anti/`, `src/native/`, `tools/` and
`tests/` against `build/v2/anti-v2-spec.md`, its ledger
`build/v2/feature-ledger.md` and `docs/v2-decisions.md`. The groups and
lines come from `build/v2/anatomy-rest.md`. Rule ids name rules of the
specification.

## Terms

- Keep as is: the code stays. A pass for the syntax of v2 may touch it.
- Keep after cutting: the code stays, and the named parts go.
- Rewrite: the purpose stays, and the code changes shape. The v1 code is the
  reference.
- Delete: the feature is dropped or stands on the later list. Git keeps the
  code on `main`.

## Totals

| Area | Lines | Keep as is | Keep after cutting | Rewrite | Delete |
|---|---|---|---|---|---|
| `src/rt/` | 20,922 | 10,029 | 4,938 | 2,820 | 3,135 |
| `src/std/` | 19,307 | 783 | 5,081 | 4,411 | 9,032 |
| `src/anti/` | 23,363 | 9,428 | 13,935 | 0 | 0 |
| `src/native/` | 1,752 | 1,752 | 0 | 0 | 0 |
| `tools/` | 9,835 | 7,549 | 2,286 | 0 | 0 |
| `tests/runners/` | 29,029 | 23,112 | 4,176 | 0 | 1,741 |
| `tests/` root files | 13,066 | 2,059 | 11,007 | 0 | 0 |
| `tests/unit/`, runtime and `anti` | 13,163 | 9,678 | 0 | 0 | 3,485 |
| Sum | 130,437 | 64,390 | 41,423 | 7,231 | 17,393 |

The C unit tests of the compiler, 26,752 lines, go with the compiler's
review. Of the 9,032 deleted lines of `src/std/`, 5,660 are modules on the
later list.

## The runtime, `src/rt/`

| Group | Lines | Verdict | What goes or changes |
|---|---|---|---|
| Platform layer, `platform_*.c`, `platform.h` | 3,437 | Keep as is | The routing of signals, which `LIB-10` drops |
| Text, `text.c`, `utf.c`, `std.h`, `grow.h` | 1,473 | Keep as is | The writers of `W-6` and `W-7` exist here |
| Stack traces and symbol readers | 2,097 | Keep as is | |
| Start and failure, `start.c` to `cpu_level.h` | 768 | Keep as is | `start.c` reads the three options of `B-12` alone |
| Memory, files, output | 424 | Keep as is | |
| Maths, hash, digest, licence | 699 | Keep as is | |
| JSON scanner, `json.c` | 496 | Keep as is | The base of `json.read` and of `anti bind` |
| Fault seam, atomics | 635 | Keep as is | |
| Regular expressions, `regex.c`, `patterns.c` | 1,982 | Keep after cutting | Byte patterns, `patch`, the methods of `str` and the failure at the match limit go. `R-6` gives no match |
| Worker pool, `threads.c` | 494 | Keep after cutting | The hook calls go. A job becomes a handle of `LIB-2` |
| Mutex, `lock.c` | 373 | Keep after cutting | The hidden lock and the lock-order record go. A held-lock trap for `K-7` comes in |
| Channels, `sync.c` | 392 | Keep after cutting | `select` goes, later item 3. The closed-send trap of `K-8` comes in |
| Configuration, `conf.c` | 843 | Keep after cutting | The file, the includes and the layers go. The three options and the message of `B-12` stay, about 150 lines |
| TOML, `toml.c` | 854 | Keep after cutting | Leaves the runtime archive. `anti` reads `anti.toml` with it |
| Object root, `object.c`, `object.h` | 1,744 | Rewrite | `C-19` gives four members. The walk of serialize is the model for the writer of `J-2` over shapes |
| Registry, `registry.c` | 1,076 | Rewrite | Becomes the lookup of `$type` among the types below a type, `J-5` |
| Plugins, injection, hooks, reflection, snapshots, `f16`, signals, includes | 3,135 | Delete | R1, R2, R3, R4, R7, R10, `LIB-10` |

## The standard library, `src/std/`

| Module | Lines | Verdict | What goes or changes |
|---|---|---|---|
| `math`, `args` | 769 | Keep as is | Both match `LIB-9` and `LIB-15` |
| `lang` | 588 | Keep after cutting | `Trace`, `TraceHandler` and `NoneDereference` go. `Handle`, `Sink`, `Text` and `Shape` come in |
| `text` | 473 | Keep after cutting | The `append_*` calls give way to `add(f: Format)`. `Builder` implements `Sink` |
| `io`, `fs`, `os`, `time`, `random`, `error` | 852 | Keep after cutting | `FileSystem`, `Clock`, `Source`, `SharedRandom` and signals go. `SystemError` moves to `anti.os` |
| `regex` | 1,055 | Keep after cutting | `ByteRegex` and the methods of `str` go. The methods of `Regex` of `R-4` stay |
| `graphics` | 2,113 | Keep after cutting | `Display`, `RaylibDisplay`, injection and the singleton go. `Window` becomes a struct with a handle |
| `collection` with List, Map, Set | 3,990 | Rewrite | The v2 API of `LIB-14`, no `own` parameter and no allocator. The hash table and `sort_stable` stay |
| `mem`, `json` | 421 | Rewrite | `Arena` alone, and save and load of `J-1` to `J-7` |
| `trace`, `reflect`, `plugin`, `simd`, `runtime`, `debug`, `collection.synchronized` | 3,372 | Delete | Dropped features |
| `toml`, `config`, `log`, `license`, the other collections, `collection.concurrent` | 5,660 | Delete | Later items 4, 5, 6 and 11 |

## The `anti` tool, `src/anti/`

| Group | Lines | Verdict | What goes |
|---|---|---|---|
| Repository, cache, files, units, project, platform, zip, `jsontree` | 4,167 | Keep as is | |
| `anti bind` readers and model | 4,693 | Keep as is | |
| `anti sdk`, memory report | 568 | Keep as is | |
| `build.c`, `deps.c`, `manifest.c` | 4,428 | Keep after cutting | `[inject]`, the `plugin:` providers, `--bundle-runtime`, `--soname` and the profile options. The memory checks turn on by default in `anti run` |
| `test.c` | 751 | Keep after cutting | `[inject.test]` and fixtures go. The runner it writes takes the syntax of v2 and the memory checks |
| `check.c`, `doc.c` | 1,613 | Keep after cutting | The doc classes of `anti check`, `anti doc --dev` and `--private` |
| `bind.c`, `bindwrite.c` | 1,161 | Keep after cutting | `--probe` and `--header` |
| `syms.c`, `symmap.c`, `licensing.c` | 2,367 | Keep after cutting | The commands `anti symbols` and `anti license` go. `NOTICE.txt` stays, and the resolver stays for the memory report |
| `fmt.c` | 2,425 | Keep after cutting | Follows the lexer and parser of the new front end |
| `main.c` | 1,190 | Keep after cutting | The usage of the removed commands and options |

About 2,700 lines leave the cut files. No command needs a rewrite.

## Native libraries and tools

All of `src/native/` stays as is. The ledger keeps SQLite, Mbed TLS and
miniaudio in the archive, and their modules are later. In `tools/`, the
fuzzer, 2,119 lines, writes the syntax of v2 after a cut: no saturating
operators and no `own` parameters, with `thread.Atomic` for its sink.
`tools/sources.cmake` loses the deleted runtime files. Every other tool
stays as is.

## What the specification needs that does not exist

Lines are code. Tests are counted apart.

| Item | Rules | Reuse | New code | New tests |
|---|---|---|---|---|
| Handles: `anti.lang.Handle`, the runtime table, the stale trap, close at exit, the report of open files and jobs | `LIB-2`, `LIB-3` | none | 300 C, 100 Anti | 25 |
| `anti.io`: `out`, `err`, print of a `Format`, `read_line`, `read_all` | `LIB-6`, `W-4` | `io.c` | 150 | 15 |
| `Format`, `Sink`, `Text` in `anti.lang` and `anti.text` | `W-1` to `W-8` | the writers of `text.c` and `Align` | 300 library, the lowering is the compiler's | 40 |
| The text functions: `format`, `copy`, `to_c`, `split`, `trim`, `starts_with`, `ends_with`, `join`, `lower`, `upper`, `chars`, `parse_float`, `find` | `LIB-7` | `parse_int`, `from_c`, `equal` | 400 | 30 |
| `anti.fs` file as a handle and a `Sink` | `LIB-8` | `fs.c` | 150 | 15 |
| `anti.os` `args`, `env`, `program_dir` | `LIB-10` | `start.c` | 100 | 6 |
| `mem.Arena` with `copy` and `slice` | `LIB-13` | `ArenaAllocator` | 150 | 8 |
| `List`, `Map`, `Set` in the v2 API, the change count | `LIB-14` | the three classes | 1,500 | 60 |
| `sort`, `sort_by`, `delete_all` | `LIB-14` | `sort_stable` | 120 | 10 |
| `anti.thread`: `Atomic<T>` | `K-6` | `atomic.c` | 120 | 10 |
| `anti.thread`: `Locked<T>` with the held-lock trap | `K-7` | `lock.c` | 150 | 10 |
| `anti.thread`: `Channel<T>` | `K-8` | `sync.c` | 150 | 12 |
| `anti.thread`: `parallel`, `start`, `Job<R>` | `K-4`, `K-5`, `K-10` | `threads.c` | 250 | 15 |
| `anti.json`: `write`, `read`, `Writer`, `Reader`, `Custom`, `ReadError` | `J-2` to `J-7` | `json.c`, the walk of `object.c`, the lookup of `registry.c` | 1,300 | 70 |
| `anti.regex` methods of `Regex`, the limit of `R-6` | `R-4` to `R-7` | `patterns.c` | 200 | 25 |
| `anti.graphics`: `Window` as a struct and a handle, the 2/3 default size, Escape | `LIB-17` to `LIB-19` | `Window`, `RaylibDisplay` | 300 | 15 |
| `anti.graphics`: textures and fonts as handles with `unload` | `LIB-24` | `Texture`, `Font` | 120 | 8 |
| `anti.graphics`: `text` of a `Format`, the recorder under `anti test`, `recorded`, `count` | `LIB-22`, `LIB-26` | `Say`, `Recorder` | 250 | 12 |
| `anti.audio`: `Sound`, `Music`, `tone`, `update`, silent without a device | `LIB-27` to `LIB-30` | the binding `anti.raylib` | 450 | 20 |
| `anti.audio` recorder and the update of music in `frames` | `LIB-20`, `LIB-31` | none | 150 | 8 |
| The memory checks on by default in `anti run` and `anti test`, `--no-memory-checks`, the refusal with `--release` | `B-7`, `TOOL-4`, `TOOL-6` | `memreport.c` | 80 | 8 |
| The three runtime options and the unknown-option message | `B-12` | `conf.c` | 150 after the cut | 6 |
| A flag that tells the library it runs under `anti test` | `LIB-26`, `LIB-31` | none | 40 | 2 |
| The audit of functions one target cannot give | `LIB-32` | the per-target links | 0, a test | 1 |
| Sum | | | about 7,000 | about 430 |

The compiler side of `Format`, the shapes of `J-1`, `worker` and the
sendable check of `K-1` belong to the compiler's map. The library rows that
depend on them say so in the order below.

## The tests against the specification

### Survival by kind

A source was sorted by the syntax it holds. "Library form" means the feature
moves to a module, so the source is written again. Counts are within about
15 percent.

| Kind | Tests | Go | Same expected output | Source rewritten | New expected text |
|---|---|---|---|---|---|
| Matrix programs | 2,592 | 1,257 | 1,101 | 234 | 0 |
| Matrix refusals | 2,274 | 862 | 0 | 0 | 1,412 |
| `program_*` | 628 | 285 | 294 | 49 | 0 |
| `error_*` | 404 | 159 | 0 | 0 | 245 |
| `std_*` | 355 | 200 | 155 | 0 | 0 |
| `anti_*`, `antic_*` | 1,081 | 220 | 861 | 0 | 0 |
| `conf_*`, `plugin_*`, `inject_*` | 114 | 109 | 0 | 5 | 0 |
| `dump_*` | 121 | 0 | 0 | 0 | 121 |
| `check_*` traps | 80 | 10 | 0 | 0 | 70 |
| `modules_*`, `clib_*`, `asm_*`, `trace_*`, `unit_*` | 437 | 48 | 389 | 0 | 0 |
| Guards, per-target links, packaging | 652 | 40 | 612 | 0 | 0 |
| Sum | 8,738 | 3,190 | 3,412 | 288 | 1,848 |

- Go: dropped features, the later list, `own` parameters, `lent`, `take`,
  `dup`, `destroy`, the visibility levels, `try { }`, `do { } while`, `?.`,
  singletons and the tool commands `anti symbols` and `anti license`.
- Same expected output: most need a mechanical edit, such as `c_int` to
  `c.int`, `alloc(T, n)` to `alloc [n]T` and `free` to `delete`. 1,059 of the
  1,101 matrix programs need one. 42 need none.
- New expected text: refusals whose rule stays, and the dumps of the front
  end. The new front end writes their messages.

### The test machinery for v2

| Need | Rule | Reuse |
|---|---|---|
| Matrix contexts of the definition of done: across a library file, in a generic, the C header and JSON, beside dev, release and the memory checks | Definition of done | `run_matrix` registers by file name. A suffix names each context: `<name>.lib.anti`, `<name>.h.expected`, `<name>.json.expected` |
| A guard that holds every row and context of the table: a matrix cell or an `n/a` line | Definition of done | `matrix_files` and `docs/notes/test-matrix.md` |
| A guard that every rule id of the specification is named by a test | every rule | `diagnostics_covered`, with an open list that starts full and empties |
| The examples of the specification compile and print their `text` blocks | every example | `run_document_examples.cmake` |
| The suite time with the memory checks on in every `anti run` and `anti test` case | `B-7` | measure in the first step that turns them on |
| A new findings file and an empty known-failures list | rule 4 of the team | `known_failures.cmake` |
| The areas of `./c test changed` for the new modules | | `test-areas.txt` |

## Order of work

Each step is one coder, one commit series and a green suite: `./c test
changed` per commit, then the host, `asan` and `ubsan` suites before the
push. Parallel steps run in separate worktrees of a driver. They meet on
`tests/CMakeLists.txt`, `docs/notes/source-tree.md` and the runtime list of
`CMakeLists.txt`, where a merge adds and removes lines alone.

| Step | Content | Needs | Parallel with |
|---|---|---|---|
| 1 | The spec-examples test and the rule-coverage guard, with the full open list | none | 2, 3 |
| 2 | Matrix contexts and the definition-of-done guard | none | 1, 3 |
| 3 | Memory checks on by default in `anti run` and `anti test`, with the suite time measured | none | 1, 2 |
| 4 | Delete plugins and versions, runtime and library halves, with the compiler's part of R1 | compiler R1 | 7 |
| 5 | Delete injection. `anti.graphics` takes a setter until step 16 | 4 | 7 |
| 6 | Delete hooks and `anti.trace`, and cut `conf.c` to `B-12` | 5 | 7 |
| 7 | Delete the later-list modules and the commands `anti symbols` and `anti license`, `--probe`, `--header`, `doc --dev` and the doc classes of `anti check` | none | 4, 5, 6 |
| 8 | Delete reflection, snapshots, `f16`, signals and the synchronized collections | compiler R4, R7, R10, R8 | 9 |
| 9 | Handles in the runtime and `anti.lang.Handle` | compiler: module variables | 8 |
| 10 | `Sink`, `Text`, `Format`, `anti.io` and `text.Builder` | compiler `W-1` to `W-3`, 9 | none |
| 11 | The text functions, `anti.fs`, `anti.os`, `time`, `random`, `mem.Arena` | 10 | 12, 13, 14 |
| 12 | `List`, `Map`, `Set`, `sort`, `sort_by`, `delete_all` | compiler `keep` and `G-7`, 10 | 11, 13, 14 |
| 13 | `anti.regex` on `Regex`, and the cut of `patterns.c` | compiler `R-1` to `R-5`, 10 | 11, 12, 14 |
| 14 | `anti.thread` | compiler `K-1` to `K-3`, 9 | 11, 12, 13 |
| 15 | `anti.json`, and the rewrite of `object.c` and `registry.c` | compiler `J-1`, 12 | 16 |
| 16 | `anti.graphics` to `LIB-16` to `LIB-26` | 9, 10 | 15 |
| 17 | `anti.audio` | 16 | 15 |
| 18 | The fuzzer and the remaining tests in the syntax of v2 | the new front end | none |

Steps 4 to 8 delete. Each removes its tests in the same commit, so the suite
stays green. Steps 9 to 17 add, and each brings the tests of its rules and
of its row in the table of the definition of done.

## Questions for Eddie

1. Later items leave the v2 tree, and `main` keeps them. Is that the form
   you want, or should they stay in the tree unbuilt?
2. The memory checks in every `anti run` and `anti test` case of the suite
   add time under the 9-minute budget. Measure first in step 3, or accept a
   larger budget now?
