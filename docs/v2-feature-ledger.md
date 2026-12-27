# Feature ledger of Anti v2

Every feature of Anti v1 and its place in v2.0. The rows come from the
table of `docs/reports/2026-12-01-feature-review.md`, the section "State" of
`CLAUDE.md` and the table of v1 features of `build/v2/design-core.md`.
The rule ids name rules of `build/v2/anti-v2-spec.md`.

The status is one of four:

- core: the language or the build machinery of v2.0 holds it.
- library: a module of the standard library of v2.0 holds it.
- later: the later list of the specification names it. Its code is
  deleted from the v2 tree now and may come back from the history of git.
- dropped: v2 has no form of it.

## Language

| v1 feature | v2 status | Rules | Reason |
|---|---|---|---|
| Lexer, parser and checker across modules | core | `P-1` to `P-7` | The front end is cut down to the specification |
| IR without sizes, layout per target, LLVM back end, lld, full LTO | core | `B-10` | Machinery of answer 1 of 2026-12-01 |
| Comments `///`, `//!` and their block forms | core | `L-3` | Unchanged |
| Developer notes `//#` and `//#!` | later | `L-3` | With `anti doc --dev`. Until then they are comments |
| Integer, float, char and string literals, prefixes `r b br x`, `#"..."#` | core | `L-5` to `L-9` | Unchanged |
| Type names as keywords | core, changed | `L-12` | Type names are identifiers of `anti.lang` |
| C types `c_int` and kin | core, changed | `P-9` | `c.int` of `anti.c` |
| `uint` and `float` | dropped | `T-1` | One name per type, `int` and `byte` the stated exception |
| `f16`, R10 | dropped | | No use |
| Structs with C layout | core | `T-6` | Unchanged |
| Field defaults on structs | core, new | `T-6`, `T-15` | Defaults give every struct a literal with fewer names |
| Method sugar for free functions of a struct | dropped | `T-7`, `F-12` | Functions in the body replace it |
| Bound functions `c.area` | dropped | `F-12` | A bound function is a closure that outlives its statement |
| `packed`, `align`, bitfields, S8 | core | `T-8` | On struct and union alone |
| Unions | core | `T-9` | Unchanged |
| Enums with functions and constants | core | `T-10` | `k.f()` now reaches them |
| Tuples | core | `T-11`, `S-11` | Unchanged |
| `*T`, `?*T`, `?T`, `??T`, narrowing | core | `T-12`, `S-14` | Unchanged |
| `??` | core | `S-7` | Unchanged |
| `?.`, D8 | dropped | | No use |
| `catch` on a `?*T` and `NoneDereference` | dropped | `S-12` | `let ... else` covers it |
| `-> never` | core | `F-3` | Unchanged |
| Default `==` and hash, S7 | core, smaller | `T-17`, `C-21` | Plain data alone, a class by identity |
| `x.hash()`, the hash seed | core | `T-17`, `LIB-14` | Unchanged |
| `+% -% *%` | core | `S-4` | Hashing and random numbers |
| `<<%`, saturating operators, `Flags`, carry-in, `mul_high`, R13 | dropped | | Plain operators and a check |
| `x in lo..hi`, R14 | dropped | | Two comparisons |
| Dev checks and the ARM64 results of release | core | `B-1` to `B-3` | Unchanged |
| Constant results out of range refused | core | `B-4`, `S-10` | Unchanged |
| Pointer views `p as *U` | core | `T-13` | C interop needs them |
| `undefined`, `show`, `unreachable`, `embed`, `target.os` | dropped | | Never built |
| Wire formats, script mode | dropped | | Never started |
| `let`, shadowing | core | `S-9` | Unchanged |
| Atomic locals `let x: atomic int` | dropped | `K-6` | `thread.Atomic<T>` |
| `const` | core | `S-10` | Unchanged |
| Module variables | core, new | `P-5` | Answer 8 of 2026-12-02 |
| Static fields and singletons | dropped | `P-5` | Answer 8 of 2026-12-02 |
| `if let`, `let ... else` | core | `S-12`, `S-13` | Unchanged |
| `switch` on integer, enum, `char`, `str` | core | `S-15`, `S-16` | Unchanged |
| `switch` on a variant | later | | Variants are later |
| `fallthrough` | dropped | `S-15` | No use, Eddie's confirmation of 2026-12-02 |
| `while cond do { }` | core | `S-17` | Unchanged |
| `do { } while` | dropped | `S-17` | One use, Eddie's confirmation of 2026-12-02 |
| `for` over ranges with `by` | core | `S-18` | Unchanged |
| `for x in e`, `for x in &e` | core, changed | `S-19`, `S-20` | `&e` over slices and arrays alone. An iterator lends through `refs()` |
| Labels on loops | later | | Never built |
| Three iteration hooks and `to_slice` | core, changed | `S-20`, `C-20` | Two hooks, `iter` and `next` |
| `Changes` and `Watch`, D7 | library | `LIB-14` | A change count per collection |
| `defer` | core | `S-21`, `S-22` | The order against teardown is stated |
| `undo`, R14 | dropped | | A flag with `defer` |
| `assert` | core | `S-23` | Unchanged |
| `allow` | core | `S-25`, `B-5` | Unchanged |
| `unchecked` and the safety checks `exponential-pattern`, `unguarded-field`, `lock-order`, `use-after-free`, `uninitialized-read`, `index-out-of-range` | dropped | | Their features go, and dev mode checks the rest |
| Named warnings | core, smaller | `B-5` | Six warnings of kept features |
| `here` | dropped | `E-9` | `fail` writes `at` without it |
| Default parameter values | core | `F-2` | Constant expressions alone |
| Named arguments, S10 | dropped | `F-2` | Never built |
| `main` and its three signatures | core | `F-4` | Unchanged |

## Functions and memory

| v1 feature | v2 status | Rules | Reason |
|---|---|---|---|
| Function values of two words | core | `F-5` | Unchanged |
| Closures by reference, D9 | core, smaller | `F-6`, `F-7` | A literal stands as an argument alone |
| `fn(A) -> R may fail` | core | `E-11`, `F-6` | A `try` inside a literal |
| The `concurrent` mark of a parameter, S1 | dropped | | No use |
| `snapshot fn`, `own fn`, `keep own`, R7 | dropped | `M-15` | An object of a class that implements an interface |
| `keep` | core, changed | `M-13` to `M-17` | Declared on the parameter, answer 1 of the second set |
| `lent`, `transient` | dropped | `M-14` | Every parameter without `keep` is lent |
| `own` on fields | core | `M-8`, `M-9` | Answer 1 of 2026-12-02 |
| `own` on parameters and locals, moves, the move checker, `dup`, `take`, `destroy` | dropped | `M-1`, `M-2` | Values own nothing, and a class value stays in place |
| `alloc` and `delete` | core | `M-5`, `M-6` | Answer 1 of 2026-12-02 |
| `alloc(T, n)` and `free` | dropped | `M-5` | `alloc [n]T` |
| Recursive `delete` through owned objects | core | `M-7` | One teardown per class |
| `=` into an `own` field deletes the old value | dropped | `M-9` | Answer 1 lets `delete` alone free |
| `escaping-local` | core | `M-11`, `M-12` | Answer 1 of 2026-12-02 |
| Checks C1 and C2, S5 | dropped | `B-1` | Dev mode checks every index |
| Allocators, `LibcAllocator`, `ArenaAllocator`, allocator arguments | library, smaller | `LIB-13` | `mem.Arena` alone |
| `Shared<T>` | dropped | | Values own nothing |
| The memory checks | core | `B-7` | On for `anti run` and `anti test`, answer 9 |

## Classes and interfaces

| v1 feature | v2 status | Rules | Reason |
|---|---|---|---|
| Classes, `inherits`, a base of another module | core | `C-1`, `C-2` | Answer 2 of 2026-12-02 |
| Abstract classes, `concrete fn` | core | `C-6`, `C-7` | Unchanged |
| `final` | dropped | | No measured need |
| Four visibility levels, `protected`, `internal` | dropped | `C-4` | Two levels, answer 10 |
| `construct`, `destruct`, `self.super.construct` | core | `C-9` to `C-12` | One way to make each class |
| Teardown of a `construct` that fails | core | `C-11` | Unchanged |
| Static functions of a class | core | `C-5` | Unchanged |
| Interfaces as abstract classes with sub-objects and thunks | core, changed | `C-13` to `C-16` | Functions alone and two-word pointers, answer 2 |
| `implements name: I` in the body | core, changed | `C-1`, `C-14` | `implements` in the header |
| `use` composition, D3 | dropped | | No use |
| `is` and the checked `as` of a class | dropped | `C-17` | `as?` alone |
| `as?` | core | `C-17` | A type id in every table |
| The functions of `Object` | core, smaller | `C-19` | Four members |
| `operator fn`, module-level operators | core, changed | `C-20` | In the body, twelve names |
| Arithmetic operators of a type, D6 | core | `C-20` | On structs, for game maths |
| Nested types, R9 | dropped | | A private type at module level |
| One descriptor per class and per struct | core | `J-1` | The compiler writes the shapes, internal to `anti.json` and the runtime |
| `anti.reflect`, R4 | dropped | | Code that names the field |
| `serialize` | library | `J-2`, `J-3` | `json.write` |
| `Object.deserialize` and the class registry, R5 | library | `J-1`, `J-5` | `json.read`. The shapes and the types below a type are a scoped registry, which returns |
| Hooks and tracing, `anti.trace`, R3 | dropped | | No user outside them |
| Injection, R2 | dropped | | A pointer passed to `construct` |
| Plugins and interface versions, R1 | dropped | | `--lib shared` and `extern fn` |
| The six standard interfaces with providers | dropped | | Injection goes |
| The whole-program pass | core, smaller | `B-10`, `J-1` | Devirtualization and the shapes. The singleton check and the slot bitmaps go |
| Runtime configuration file, S9 | dropped | `B-12` | The `--anti.` options stay |

## Errors and generics

| v1 feature | v2 status | Rules | Reason |
|---|---|---|---|
| `may fail`, `fail`, `try`, `catch`, `yield` | core | `E-1` to `E-7` | Unchanged forms |
| A failing call inside an operand, S2 | dropped | `E-3` | Four places alone |
| `try { }` blocks, D8 | dropped | `E-4` | Eddie's confirmation of 2026-12-02 |
| `catch none` | dropped | | `catch e { yield none; }` |
| `Error`, origins, traces, `StackTrace` | core | `E-8`, `E-9`, `B-8` | Unchanged |
| The C form `?*Error f(args, R *out)` | core | `E-10` | Unchanged |
| `anti.error` | dropped | `LIB-5`, `LIB-10` | `SystemError` stands in `anti.os`, `on_fatal` and `check` go |
| Generic syntax and copies | core | `G-1`, `G-8` | Unchanged |
| Hooks and interfaces as constraints, S6 | core | `G-2`, `G-4` | Answer 2 keeps interface constraints |
| `Float` | core | `G-4` | `anti.math` needs it |
| Named `constraint` sets, `Number`, `type` aliases | dropped | `G-2` | `+` writes the same |
| `export type` | later | | With `export class` |
| `N: int`, R11 | dropped | | A capacity at run time |
| Functions of a class with type parameters, generic workers, R12 | dropped | `G-11` | No use |
| Generics in library files with digests | core | `G-10` | Unchanged |
| A class as a type argument | core, changed | `G-7` | Held in place, answer 2 of the second set |
| Function types as type arguments | dropped | `F-10` | A closure would leave its frame |

## Modules and C

| v1 feature | v2 status | Rules | Reason |
|---|---|---|---|
| Modules, imports, cycles refused | core | `P-1` to `P-3` | Unchanged |
| Direct imports | core | `P-2` | Unchanged |
| Library files | core | `P-6`, `P-7` | Unchanged |
| `extern fn` | core | `P-8`, `M-17` | Unchanged |
| `export` and the C header | core | `P-10`, `P-11` | Without classes |
| `export class` | later | | The header of a class |
| `export variant` | later | | Variants are later |
| `link framework` | core | `P-12` | Unchanged |
| `link` of a system library of the glibc sysroot | later | `P-13` | The build links the system libraries of raylib itself |
| The link against the glibc sysroot for raylib | core | `P-13` | Machinery that `anti.graphics` needs on every target |
| `anti bind` | core | `TOOL-10` | Unchanged |
| `anti bind --probe` and `--header` | later | | `--lib` writes the header |

## Concurrency

| v1 feature | v2 status | Rules | Reason |
|---|---|---|---|
| `worker fn` | core | `K-2`, `K-3` | Contextual, with the sendable check |
| `parallel`, `dispatch`, `join` as words | library | `K-4`, `K-5` | `anti.thread` |
| `Mutex`, `sync`, atomics | library | `K-6`, `K-7` | `Atomic<T>` and `Locked<T>` |
| `chan`, `send`, `recv` | library | `K-8` | `Channel<T>` |
| `select`, D4 | later | | Over `Channel<T>` |
| `synchronized class` and the Sync collections, R8 | dropped | | `Locked<T>` |
| `concurrent class`, S4 | dropped | | `Atomic<T>` and `Locked<T>` |
| Lock order checked at compile time, C4 and C5 of D5 | dropped | `K-7` | `with` holds one lock per call |
| The lock-order record of dev mode, D5 | library | `K-11` | Kept for `thread.Locked<T>`, answer (e) of 2026-12-02, in the runtime alone |
| The sendable check | core, new | `K-1` | Answer 5 of 2026-12-02 |

## Text and patterns

| v1 feature | v2 status | Rules | Reason |
|---|---|---|---|
| Pattern literals `re"..."`, R6 | core, smaller | `R-1` to `R-7` | Answer 2 of 2026-12-01 |
| Groups as fields, methods on `str`, `limit`, `patch` | dropped | `R-4`, `R-5` | Methods of `Regex` |
| `exponential-pattern` | dropped | `R-6` | The match limit holds in every mode |
| The check of group names | later | `R-5` | Eddie's confirmation of 2026-12-02 |
| `ByteRegex` | later | | No use |
| `regex.compile` | library | `R-7` | Unchanged |
| `f"..."` as allocated text | core, changed | `W-1` to `W-3` | A format value, answer 4 |
| `rf"..."` and format specifications | core | `W-1`, `W-7` | On numbers and `str` |
| `to_text` of a class | core | `W-5`, `C-19` | Through `Text` |
| `text.Builder` and `take_in` | library, smaller | `LIB-7` | `Builder` implements `Sink` |

## Standard library

| v1 feature | v2 status | Rules | Reason |
|---|---|---|---|
| `anti.lang` | library | `LIB-5` | Smaller root |
| `anti.io` | library | `LIB-6` | Format values and `Sink` |
| `anti.text` | library | `LIB-7` | Unchanged purpose |
| `anti.fs`, `FileSystem` | library, smaller | `LIB-8` | No interface, `close` cannot fail |
| `anti.os`, signals | library, smaller | `LIB-10` | Signals go |
| `anti.time`, `Clock` | library, smaller | `LIB-11` | No interface |
| `anti.random`, `Source`, `SharedRandom` | library, smaller | `LIB-12` | `Random` with an explicit seed |
| `anti.math` | library | `LIB-9` | Unchanged |
| One NaN on every target | core | `T-2`, `B-9` | Machinery |
| The libm of musl | core | `B-9`, `LIB-9` | Machinery |
| `anti.json` of v1 | library, changed | `J-2` to `J-7` | Save and load, answer 3 |
| `anti.args` | library | `LIB-15` | Unchanged |
| `anti.mem` | library, smaller | `LIB-13` | `Arena` alone |
| `List`, `Map`, `Set`, `sort`, `sort_by` | library | `LIB-14` | Unchanged purpose |
| The criteria forms `_all`, `_first`, `_one`, `read`, `modify` | dropped | | Loops write the same |
| `HashMap`, `HashSet`, `BitSet`, the sorted collections, `Pool`, `Tree`, `PriorityQueue`, `Deque`, `Ring`, `Grid` | later | | After the core |
| `ConcurrentMap` and `SpscRing` | later | | After the core |
| `anti.toml`, `anti.config`, `anti.log` and its thresholds | later | | After the core |
| `anti.graphics` | library | `LIB-16` to `LIB-26`, `LIB-34` to `LIB-36` | Answer 2 of 2026-12-01, answers 1 and 2 of 2026-12-27 |
| The window and monitor queries | library | `LIB-17`, `LIB-19` | Answers of 2026-11-09 |
| `Display`, `RaylibDisplay`, `Recorder` | library, changed | `LIB-26` | A recorder under `anti test`, without injection |
| `anti.audio` | library, new | `LIB-27` to `LIB-31` | Answer 6 of 2026-12-02 |
| `anti.raylib` | library | `LIB-33` | Unchanged |
| Handles of a slot and a generation | library | `LIB-2`, `LIB-3` | Every handle of the library |
| The native libraries SQLite, Mbed TLS and miniaudio in the archive | core | `TOOL-14` | Machinery. Their modules are later |
| `anti.reflect`, `anti.trace`, `anti.plugin`, `anti.runtime`, `anti.simd`, `anti.debug` | dropped | | Their features go |
| `anti.license` | core | `TOOL-16` | Kept as is, Eddie's answer of 2026-12-02 |
| Simd structs, D2 | later | | If `operator fn` proves too slow in a measured game |
| Variants, D1 | later | | Answer 7 of 2026-12-02 |

## Tooling and distribution

| v1 feature | v2 status | Rules | Reason |
|---|---|---|---|
| `anti new` | core | `TOOL-1` | Unchanged |
| `anti build` and its cache | core | `TOOL-2`, `TOOL-3` | Unchanged |
| C code of the project in `anti build` | core, new | `TOOL-17` | Answer 6 of 2026-12-24 |
| `anti run` | core | `TOOL-4` | Memory checks by default |
| `anti test`, `tests { }` | core | `TOOL-5`, `TOOL-6` | Memory checks by default |
| `fixtures`, `setup`, `teardown` | dropped | `TOOL-5` | A helper is a private function |
| `anti fmt` | core | `TOOL-7` | Unchanged |
| `anti check` front end and formatting | core | `TOOL-8` | Unchanged |
| The doc examples and doc warnings of `anti check`, `--warn-undocumented` | later | | After the core |
| `anti doc` | core | `TOOL-9` | From library files |
| `anti doc --dev` and `--private` | later | | After the core |
| `anti sdk export` and `import` | core | `TOOL-11` | Unchanged |
| `anti symbols` | core | `TOOL-15` | Kept as is, Eddie's answer of 2026-12-02 |
| `anti license` | core | `TOOL-16` | Kept as is, in its five forms, Eddie's answer of 2026-12-02 |
| `-g` lines | core | `B-6` | Unchanged |
| The variables of `-g` | later | | Never built |
| Processor levels and the check at start | core | `B-11` | Unchanged |
| The symbols archive, the dSYM, PDB files | core | `B-6`, `TOOL-3` | Machinery |
| `--bundle-runtime`, `--soname`, the profile options | later | | After the core |
| `--trace`, `--no-hooks`, `--inject`, `--no-runtime`, `--closed`, `--no-reflect` | dropped | | Their features go |
| `--package-name`, `--package-version` | dropped | `TOOL-12` | They served the interface versions of R1 |
| `--checks`, `--no-checks`, `--asserts`, `--no-asserts` | dropped | `TOOL-12` | The mode chooses the checks, and no rule needs a second way |
| Six packages with the pinned tools, the runtime of every target and level, the sysroots and the licence texts | core | `TOOL-14` | Machinery of answer 1 of 2026-12-01 |
| The mingw-w64 sysroot and the glibc sysroots | core | `TOOL-14` | Machinery |
| The record of upstream sources | core | `TOOL-14` | Machinery |
| The installers, `SHA256SUMS` and its signature | core | `TOOL-14` | Machinery |
| The release script `./r` | core | | Machinery outside the language |

## Counts

| Status | Rows |
|---|---|
| core | 102 |
| library | 29 |
| later | 20 |
| dropped | 55 |
