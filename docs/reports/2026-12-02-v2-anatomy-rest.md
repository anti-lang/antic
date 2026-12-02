# Anatomy of the code outside the compiler

A map of `src/rt/`, `src/std/`, `src/anti/`, `src/native/`, `tools/` and
`tests/` at 9a576236, for the choice of what v2 reuses. It judges code. The
features themselves are the designer's to judge.

## Method and terms

- Lines come from `wc -l` over `git ls-files`, headers and licence files
  included.
- Findings are rows of `docs/audit/tests-findings.md` that name the file by
  path or by bare name. 467 of the 469 rows are fixed or closed. The two open
  rows are T136 and T138.
- Test counts come from the 8738 names that `ctest -N` lists for
  `build/host`. Each test was mapped to its source file where the name allows
  it. A source was then sorted by the first feature its text uses.
- A row is FEATURE-NEUTRAL when no row of the feature review removes or cuts
  it. It is FEATURE-SPECIFIC when it exists for one feature alone. MIXED rows
  hold both.
- The rows of the review are R1 to R15, S1 to S10 and D1 to D9 of
  `docs/reports/2026-12-01-feature-review.md`. Eddie keeps `re"..."`, so R6
  does not apply here.

## Totals

| Area | Lines | Keep as is | Keep after cutting | Remove or rewrite |
|---|---|---|---|---|
| `src/rt/` | 20,922 | 13,443 | 2,995 | 4,484 |
| `src/std/` | 19,307 | 11,811 | 4,188 | 3,308 |
| `src/anti/` | 23,363 | 11,988 | 11,375 | 0 |
| `src/native/` | 1,752 | 1,529 | 223, Eddie's call | 0 |
| `tools/` | 9,835 | 7,716 | 2,119 | 0 |
| `tests/runners/` | 29,029 | 28,169 | 0 | 860 |
| `tests/` root files | 13,066 | 3,404 | 9,662 | 0 |
| `tests/unit/` | 39,915 | 9,678 | 26,752, the compiler's review | 3,485 |
| Sum | 157,189 | 87,738 | 57,314 | 12,137 |

"Keep after cutting" in `src/anti/` is mostly small: the options of
injection and plugins in five files, and `anti fmt` and `anti doc`, which
call the parser of antic and follow its API. The 26,752 lines of
`tests/unit/` test the compiler and go with the compiler's review.

## The runtime, `src/rt/`

| Group | Files | Lines | Kind | Findings | Verdict |
|---|---|---|---|---|---|
| Platform layer | `platform_*.c`, `platform.h` | 3,437 | NEUTRAL | 1 minor | Keep as is |
| Start and failure | `start.c`, `init.c`, `assert.c`, `fail.h`, `check.c`, `cast.c`, `cpu.c`, `cpu_level.h` | 768 | NEUTRAL | none | Keep as is |
| Memory, files, signals | `mem.c`, `fs.c`, `io.c`, `errno.c`, `signal.c`, `signals.h` | 508 | NEUTRAL | `fs.c` 1 severe, fixed | Keep as is |
| Text | `text.c`, `utf.c`, `utf.h`, `str.h`, `std.h`, `grow.h` | 1,473 | NEUTRAL | `text.c` 3, 1 severe, fixed | Keep as is |
| Threads and atomics | `threads.c`, `threads.h`, `atomic.c`, `atomic.h` | 632 | NEUTRAL | `threads.c` 1 severe, T387, fixed | Keep, drop the two hook calls |
| Stack traces and symbol readers | `trace.c`, `trace.h`, `symbols.c`, `symbols.h`, `backtrace.c` | 2,097 | NEUTRAL | `trace.c` 1 severe | Keep as is |
| TOML and JSON | `toml.c`, `toml.h`, `json.c`, `json.h` | 1,350 | NEUTRAL | `toml.c` 1 severe | Keep. `anti` reads both |
| Maths, hash, digest, licence | `libm.c`, `libm.h`, `hash.c`, `hash.h`, `digest.c`, `digest.h`, `license*.c`, `license.h`, `rt.h` | 699 | NEUTRAL | none | Keep as is |
| Fault seam | `fault.c`, `fault.h` | 497 | NEUTRAL, tests only | `fault.h` 8 minor | Keep as is |
| Regular expressions | `regex.c`, `regex.h`, `patterns.c` | 1,982 | patterns | `patterns.c` 4, all severe, fixed | Keep. Eddie keeps `re"..."` |
| Object root and serialize | `object.c`, `object.h` | 1,744 | MIXED | `object.c` 8, 5 severe, all serialize | Keep after cutting the registry and hook entries |
| Mutex and lock order | `lock.c` | 373 | MIXED | none | Keep. Drop the hidden lock of R8, about 100 lines |
| Runtime configuration | `conf.c`, `conf.h`, `conf_include.h` | 878 | conf | `conf.c` 2 | Cut to `--anti.<key>` and `rt.get` by S9 |
| Plugins and versions | `plugin.c`, `plugin.h`, `plugin_index.h`, `loaded.c` | 1,772 | plugins | `plugin.c` 6, 2 severe | Remove, R1 |
| Class registry | `registry.c`, `registry.h` | 1,076 | registry and deserialize | 4, 1 severe | Remove, R5 |
| Reflection | `reflect.c`, `reflect.h`, `call.c` | 461 | reflection | `reflect.c` 7, 4 severe | Remove, R4 |
| Channels | `sync.c`, `sync.h` | 392 | channels | none | D4. A library `Channel<T>` replaces it |
| Injection | `inject.c`, `inject.h`, `tables_stub.c` | 336 | injection | 1 | Remove, R2 |
| Hooks | `hooks.c`, `hooks.h` | 230 | hooks and trace | none | Remove, R3 |
| Heap snapshots | `snapshot.c`, `snapshot.h` | 99 | `snapshot fn` | none | Remove, R7 |
| `f16` | `f16.c`, `f16.h` | 118 | `f16` | 1 | Remove, R10 |

The neutral part of the runtime carries 5 severe findings in 11,461 lines,
outside the regex files. The removed part carries 7 severe findings in 4,484
lines, and the serialize walk of `object.c` 5 more. All 17 are fixed. The DESIGN comments of the neutral files record
choices, not reversals. The one recorded workaround of the area sits in
`src/native/raylib.cmake`: the Objective-C stubs that ld64.lld 23.1.1 does
not write.

`trace.c` is the stack trace of `fail`, and the hooks of R3 do not use it.
`regex.c` compiles into antic as well, through `tools/sources.cmake`, so the
compiler's check of a literal and the run time share one PCRE2 wrapper.

## The standard library, `src/std/`

| Module | Lines | Kind | Verdict |
|---|---|---|---|
| `lang` | 588 | MIXED | Keep. Drop `TraceHandler` and `Trace` |
| `io`, `text`, `error`, `license`, `debug`, `os`, `fs`, `time`, `random`, `math`, `mem` | 2,092 | NEUTRAL | Keep as is |
| `args`, `json`, `toml`, `config`, `log` | 1,379 | NEUTRAL | Keep. Their `default()` providers need no injection |
| `regex` | 1,055 | patterns | Keep. 1 finding |
| `collection` and List, Deque, Grid, Map, Set, Sorted, Pool, Tree, Queue | 7,271 | NEUTRAL on kept generics | Keep as is |
| `collection.concurrent` | 1,339 | MIXED | Keep ConcurrentMap. `SpscRing` takes a capacity by R11 |
| `collection.ring` | 98 | `N: int` | Keep after R11 |
| `graphics` | 2,113 | NEUTRAL, uses injection | Keep after cutting its `inject` fields |
| `runtime` | 50 | conf | Cut by S9 |
| `trace` | 1,372 | hooks | Remove, R3 |
| `collection.synchronized` | 1,469 | synchronized | Remove, R8 |
| `reflect` | 318 | reflection | Remove, R4 |
| `plugin` | 141 | plugins | Remove, R1 |
| `simd` | 8 | simd | D2 |

The 23 findings of `std_*` tests hold 16 severe rows. Of the 16, 13 sit in
serialize, deserialize and reflection. One sits in text, one in regex and
one in a collection.

## Graphics and audio

### What a program has today

| Piece | State |
|---|---|
| `anti.graphics`, 2,113 lines | Window, frame loop, canvas with `move`, `turn` and `scale`, shapes, text, textures, fonts, keys, mouse, touch, gamepad, time. Units of the largest square in the window |
| `anti.raylib` | Written at build time by `anti bind --clang` over `raylib.h`, `rlgl.h`, `raymath.h` and `rcamera.h`. 3,012 lines and 921 functions. No file of it stands in the tree |
| raylib library | `src/native/raylib.cmake`, 332 lines. Seven modules, `raudio` among them, one archive per target |
| miniaudio library | `src/native/miniaudio.cmake`, 99 lines. One archive per target. No module binds it |
| Audio for a program | Through `anti.raylib` alone: `InitAudioDevice`, `LoadSound`, `PlaySound`, `LoadMusicStream` and `UpdateMusicStream`, raw C names and raylib types |

A program writes `import anti.graphics;` and nothing else. `anti build` reads
the `link framework` lines of the library files and passes them to antic.
`anti.graphics` imports `anti.raylib`, and the link takes `libraylib` and
`libminiaudio` of the runtime archive. raylib's `raudio` takes its `ma_`
functions from `libminiaudio`, so one copy of miniaudio links.

`graphics_link_<target>` links both examples of `docs/notes/graphics.md` for
every target. `raylib_module_symbols` shows that every function of the
binding resolves on every target. The run tests use `Recorder`, which opens
no window.

### Zero allocation per frame

`frames`, `Canvas`, `say` and every shape allocate nothing after the window
opens. `std_graphics_allocations_memory_checks` counts the allocations under
`--memory-checks`. `Say` holds a fixed buffer for a score line. `Recorder`
takes its capacity when it is made.

### Gaps against "no setup, every target"

1. Audio has no module. `anti.audio` and `anti.miniaudio` were never started.
   `anti bind --clang` never ran over the full `miniaudio.h`. The test
   `anti_bind_miniaudio` binds a small JSON fixture alone.
2. A macOS link of a graphics program needs the framework stubs of Apple's
   SDK. The package never ships them, by `docs/decisions.md` line 338. A Mac
   without the Command Line Tools cannot link the program.
3. antic alone takes no framework from a library file, by line 1124. A
   graphics program built with antic and not with `anti` names four
   frameworks by hand.
4. `Window`, `Texture` and `Font` hold `inject display` fields, and tests
   choose `Recorder` through `[inject.test]`. R2 removes both. A setter such
   as `graphics.use(display)` keeps the seam in about 30 lines.
5. A `graphics` program on some targets links dynamically against system
   windowing libraries, by line 379. The package carries their stubs. The
   machine that runs the program needs the libraries themselves.

### Audio options, by code cost

| Option | Code | Risk |
|---|---|---|
| `anti.audio` over raylib's `raudio` | Library code over functions already bound and linked | `UpdateMusicStream` runs once per frame. raylib's mixer limits what a program controls |
| `anti.audio` over miniaudio | A full binding of `miniaudio.h`, then classes over it | Header never bound. Callbacks run on the audio thread, which calls back into Anti |

## Regular expressions

| Part | Where | Lines | Library or compiler |
|---|---|---|---|
| PCRE2 recipe | `src/native/pcre2*.cmake` | 209 | Library, one archive per target |
| Compile wrapper | `src/rt/regex.c`, `regex.h` | 957 | Shared. The runtime links it, and antic links it to check a literal |
| Searches, replace, patch, literals before `main` | `src/rt/patterns.c` | 1,025 | Library |
| `anti.regex` | `src/std/anti/regex.anti` | 1,055 | Library: `compile`, `compile_bytes`, iterators, failures |
| Literal check, groups, `exponential-pattern` | `src/antic/pattern.c`, `pattern.h` | 1,504 | Compiler alone |
| Methods of `str`, groups as fields, `if let` | `src/antic/sema_pattern.c` | 1,128 | Compiler alone. Holds `if let` on any `none` as well |
| Literal as a global | `src/antic/lower_pattern.c` | 80 | Compiler alone |

The library half is 3,246 lines and works without the compiler half. The
compiler half is 2,712 lines. The run-time functions with the suffix
`_literal` cannot fail and serve literals alone. `patterns.c` carries 4
severe findings, T331, T430, T432 and one more, all fixed.

## The `anti` tool, `src/anti/`

| Command | Files | Lines | Tests | Finding rows | Verdict |
|---|---|---|---|---|---|
| `build`, `run`, `new` | `build.c`, `deps.c`, `manifest.c`, `repo.c`, `cache.c`, `files.c`, `units.c`, `project.c`, `platform.c`, `zip.c`, `memreport.c`, `cursor.c` | 8,432 | 274 build, 36 reuse | 16, none severe | Solid, NEUTRAL. Cut `[inject]` and the `plugin:` providers |
| `license` | `licensing.c` | 812 | 6 by name | 1 | Solid, NEUTRAL |
| `bind` | `bind*.c`, `bind*.h`, `jsontree.*` | 6,266 | 180 | 34, 7 severe, all fixed | Solid now, NEUTRAL. The road to raylib and miniaudio |
| `check` | `check.c`, `check.h` | 587 | 42 | 6 | NEUTRAL. Runs the front end |
| `test` | `test.c`, `test.h` | 751 | 64 | 3 | NEUTRAL. Cut `[inject.test]` |
| `symbols` | `syms.c`, `symmap.c` | 1,555 | 70 | 5 | NEUTRAL. Cut the reads of plugins and `[injections]` |
| `sdk export`, `sdk import` | `sdk.c` | 319 | few | 1 | NEUTRAL. Carries Apple's stubs between machines |
| `fmt` | `fmt.c`, `fmt.h` | 2,425 | 34 | 18, none severe | Follows the lexer and parser of antic |
| `doc` | `doc.c`, `doc.h` | 1,026 | 55 | 12 | Follows the library file and the syntax tree |
| Dispatch | `main.c` | 1,190 | 160 messages, options and usage | 3 | Keep after cutting |

`build`, `license`, `bind`, `symbols` and `sdk` touch no language rule.
`fmt` and `doc` change when the syntax changes. Eddie keeps the syntax, so
they change little.

## Native libraries and tools

| Group | Lines | Kind | Verdict |
|---|---|---|---|
| `src/native/`: raylib, miniaudio, media, PCRE2, mimalloc, libm, warnings, sources | 1,529 | NEUTRAL | Keep as is |
| `src/native/sqlite.cmake`, `mbedtls.cmake` | 223 | NEUTRAL, unused | Built for every target and shipped. No module binds either |
| Pinned toolchain: `get-clang`, `get-llvm`, `get-sysroot`, the pins, `pinned-tools`, `pinned-compiler`, `download`, `check-llvm`, `copy-llvm`, `macos-sdk` | about 1,700 | NEUTRAL | Keep as is |
| Build glue: `compile.sh`, `sources`, `std-modules`, `target-compile`, the host compile files, `cpu-levels`, `warnings` | about 900 | NEUTRAL | Keep. `sources.cmake` lists files that R1 to R5 remove |
| Packaging and release: `release.sh`, `pack-anti`, the installers and uninstallers, `upstream-sources`, the `check-*.cmake` files, `fetch-release` | about 3,800 | NEUTRAL | Keep as is |
| Coverage and faults | 672 | NEUTRAL | Keep as is |
| Docs checker and pre-commit hook | 754 | NEUTRAL | Keep as is |
| Fuzzer, `tools/fuzz/` | 2,119 | MIXED | Keep after cutting. `generate.cmake` writes the saturating operators of R13 |

## The test machinery, `tests/`

### Tests by kind

| Kind | Tests | Feature tests by source | Survive the R and S rows |
|---|---|---|---|
| `matrix_*` | 4,892 | 1,545: `undo` 277, variants 204, channels 117, `snapshot fn` 111, simd 110, `implements` 108, synchronized 105, `Flags` 105, guarded fields 84, nested 75, `N: int` 71, `f16` 61, others 117 | about 3,890 |
| `program_*` | 628 | 220 | about 475 |
| `error_*` | 404 | 84 | about 345 |
| `std_*` | 355 | 102, most of them reflect and deserialize | about 255 |
| `asm_*`, `atomics_*`, `unwind_*` | 158 | few | about 155 |
| `modules_*` | 141 | not sorted | most |
| `dump_*` | 121 | not sorted | most, with new expected text |
| `check_*` traps | 80 | 6 | 74 |
| `conf_*` | 76 | the file and its includes, by S9 | about 35 |
| `plugin_*`, `inject_*`, `trace_*` | 60 | 40 | 20, the stack traces |
| `anti_*`, `antic_*` | 1,081 | 59 by name | about 1,020 |
| `unit_*` | 67 | 8 of dropped features | 59 |
| Guards, per-target links, packaging and the rest | 675 | about 40 | about 635 |

The R and S rows drop about 1,500 tests. D1 to D4 drop about 640 more. Of
8,738 tests, 6,600 to 7,200 survive, 76 to 83 percent. These are lower
bounds on what goes: a source was sorted by the syntax it names, and some
features leave no mark in the text.

A rewritten front end changes the bytes of every message. About 2,400 of the
surviving tests hold compiler text: 1,803 matrix refusals, about 345
`error_*` tests, 99 `antic_message_*` and 121 `dump_*`. They survive as
specifications, and their expected files are written again. About 4,500
tests survive with no change.

### The machinery

| Part | Lines | Verdict |
|---|---|---|
| `tests/runners/`, 260 runners | 29,029 | 28,169 NEUTRAL. 8 runners of plugins, versions, conf, simd and variants hold 860 |
| `tests/CMakeLists.txt` | 9,662 | Keep after cutting the lists of the feature tests |
| Matrix registration by file name, `matrix_files` | in the two above | Keep as is |
| Known failures: list, table check, `WILL_FAIL` | 115 | Keep as is |
| Test selection, `./c test changed` and `test-areas.txt` | 1,041 | Keep as is |
| Message tables of `anti` and antic | 1,345 | Keep. The cases of dropped options go |
| Guards: `repo_layout`, `source_tree`, `warning_set`, `pinned_tools`, `no_workflows`, `diagnostics_covered`, `options_covered`, `emit_identity`, `link_identity` | in runners | Keep. The lists they read start again for v2 |

The test machinery is NEUTRAL apart from 860 runner lines and the feature lists of
`tests/CMakeLists.txt`. It needs no rewrite for a smaller language.

## Recommendation

1. Keep the neutral runtime, 13,443 lines with the regex files, as it
   stands. Outside the regex files it held 5 severe findings, all fixed. The
   removed groups held 7, and the serialize walk 5 more.
2. Remove the runtime and library halves of R1 to R5, R7, R8 and R10 in the
   order of the review, plugins first. `plugin.c`, `registry.c`,
   `reflect.c`, `inject.c` and `hooks.c` share state, so they go together or
   in that order.
3. Keep the library half of regular expressions whole. It runs without the
   compiler half, and it is already the engine behind `re"..."`.
4. Keep `anti build`, `run`, `test`, `check`, `symbols`, `license`, `sdk` and
   `bind`. `bind` writes `anti.raylib` today and is the road to an audio
   binding. Treat `fmt` and `doc` as followers of the front end.
5. For graphics, keep `anti.graphics` and replace its `inject` fields with a
   setter. For audio, the shortest code path is a module over raylib's
   `raudio`, which is already bound and linked on every target.
6. Keep the test machinery. Cut the feature tests with their features, and write
   the expected text of the compiler again when the front end changes.

## Questions for Eddie

1. SQLite and Mbed TLS are built for every target and shipped, and no module
   binds them. Do they stay in the v2 package?
2. Audio: a module over raylib's `raudio`, or a binding of miniaudio itself?
3. A macOS graphics program needs Apple's framework stubs from the Command
   Line Tools. Does that count as "no setup"?
4. Should antic alone take the frameworks of a library file, so a graphics
   program needs no flag without `anti`?
5. Channels: does `sync.c` go with D4, replaced by a library `Channel<T>`?
