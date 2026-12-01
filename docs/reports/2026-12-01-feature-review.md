# Feature review of 2026-12-01

Eddie asked which features of the language to remove, which to make smaller
and which to keep. He prefers a smaller language over a complete one. This
report is the plan for that decision. Each row has an id, so an answer can
name it: `R3 yes`, `S5 no`.

## Method

Six read-only passes over the tree at 9bef9677 gave the numbers.

- Defects: the 469 rows of `docs/audit/tests-findings.md`, sorted by feature,
  with the chains where one fix caused or reopened another.
- Weight: lines of `src/antic/`, `src/rt/` and `src/std/` per feature,
  measured with `wc` on whole files and by function boundaries elsewhere.
- Use: what `src/std/` uses outside the module that implements a feature.
- Four dossiers: origin, users, cost, options, removal cost and prior art in
  Zig, Odin, C3, Rust, Go, Swift and C++.

File sizes, the counts of findings and every zero count of use were checked
again by hand. Scattered line counts carry about 40 percent of error. Use in
`src/std/` undercounts features meant for programs, such as simd or workers.
A zero alone decides nothing.

A feature goes when it meets two of these four tests:

1. No ordinary program needs it, and the standard library does not use it.
2. It is a second way to do what another feature does.
3. Its rules kept changing: a chain of fixes, failed first fixes, or answers
   that replaced answers.
4. It spreads through many passes, or it pulls runtime machinery into every
   program.

## Remove

| Id | Feature | Tests met | Measured cost | What a user writes instead |
|---|---|---|---|---|
| R1 | Plugins and interface versions: `provides`, `compatible`, `--no-runtime`, `--closed`, `anti-plugins.toml` | 1, 3, 4 | 1772 runtime lines, about 800 in antic, 5 severe findings. T093 makes every host keep every function | `--lib shared` and `dlopen` through `extern fn` |
| R2 | Injection: `inject` fields, providers, `[inject]`, `[injections]`, `--anti.inject` | 1, 2, 4 | 623 lines in `whole_tables.c`, 238 in `rt/inject.c`. One user, `anti.graphics`, for its tests | A pointer passed to `construct` or a setter. The six standard interfaces and their `default()` stay as library code |
| R3 | Hooks and tracing: the nine hooks, `TraceHandler`, `--trace`, `--no-hooks`, `anti.trace` | 1, 2, 4 | Nine table entries per class, code in about 30 files, 1372 lines of `anti.trace`. No user outside it | `construct`, `destruct` and `copy`. `--memory-checks` reports leaks. A profiler measures time |
| R4 | `anti.reflect`: `call` first, then `get`, `set`, `Value` and `new` | 1, 3, 4 | `call` alone is about 1000 lines with the trampolines. Chain T363, T364, T365. 2 uses, both replaceable by `type_name()` | Code that names the field or function |
| R5 | `Object.deserialize` and the class registry. `serialize` stays | 1, 3 | 778 lines in `registry.c`, 4 of the 7 severe findings of serialize | A reader written for the format |
| R6 | Pattern literals in the language: `re"..."`, `exponential-pattern`, groups as fields, PCRE2 inside antic | 1, 2, 4 | About 2560 lines of antic, 52 provisional entries. No use outside `anti.regex` | `regex.compile(text)` of the library, which stays |
| R7 | `snapshot fn`, `own fn` and `keep own` | 1, 2, 3 | Chain T004, T181, T369, T370, T371, T377. 6 severe findings, two rounds of answers on 2026-11-21. No use | An object of a class that implements an abstract class |
| R8 | `synchronized class` and SyncList, SyncMap, SyncSet, SyncPool | 1, 2, 4 | About 600 lines in 32 files of antic, 1469 lines of the library. `Logger`, `FileConfig` and `SharedRandom` already use a `Mutex` field instead | A `Mutex` field and `sync self.lock { }` |
| R9 | Nested types | 1, 2, 3 | About 720 lines. T216 and T468 severe. The symbol question of 2026-11-30 exists only for them. No use | A type at module level without `pub` |
| R10 | `f16` | 1 | About 230 lines, two IR operations. No use | A `u16` and two conversion functions |
| R11 | Constant parameters `N: int` | 2, 3 | About 400 lines, chain T107, T160, T231. `Ring` and `SpscRing` use `N` as a count at run time alone | `Ring<T>.new(capacity)` |
| R12 | Functions of a class with type parameters of their own, generic workers, `export type` | 1, 3 | About 550 lines, T172, T235, T420, T281, T367. No use | A generic function at module level |
| R13 | The `Flags` form, carry-in, `mul_high`, `<<%` and the saturating operators. `+% -% *%` stay | 1, 4 | About 1000 lines, 680 of them for `Flags`. The 9 saturating uses guard sizes that plain operators guard as well | Plain operators and a check |
| R14 | `undo`, `catch none` and `x in lo..hi` | 1, 2 | `undo` is about 250 lines and about 280 ctests of the matrix. No use of any of the three | A flag with `defer`, `catch e { yield none; }`, two comparisons |
| R15 | Field defaults that name a function | 1, 3 | Chain T115, T239, T394, T395, T426, T427, T428. The first fix of T394 broke 45 tests | `?fn = none`, or a value in every literal |

## Make smaller

| Id | Feature | Change | Removes |
|---|---|---|---|
| S1 | Closures | Drop the `concurrent` mark of a parameter, which nothing uses | About 150 lines, about 220 ctests |
| S2 | Errors | A handled call stands as a statement, a `let` or an assignment, never inside an operand or a condition | The chain T186 to T450 |
| S3 | Workers | Refuse an owning argument at a parameter without `own`, where the job copies it today. Keep the second `join` as a trap of dev mode alone | About 420 lines and the chain T039, T128, T382, T387 |
| S4 | `concurrent class` | Keep the word as a declaration. Drop `guarded by`, `fixed` and `unguarded-field`. `compare_swap` takes atomic fields alone. No atomic locals | About 480 lines, the root of T390 |
| S5 | Checks of 2026-10-20 | Drop C1, the check of elements of `alloc`, which reads zeroed memory. Cut C2 to constant indices, since dev mode checks every index | 2302 lines |
| S6 | Generic constraints | Drop interface constraints and the unused `Number` | About 200 lines |
| S7 | Default `==` and hash | A class value compares by identity unless it writes `operator fn eq` and `hash`. Structs, tuples, `?T` and arrays keep theirs | About 650 lines |
| S8 | `packed`, `align(N)`, bitfields | On `struct` and `union` alone, the types C sees | About 200 lines, T022, T133, T150 |
| S9 | Runtime configuration | After R1 to R3, drop the file and its includes. Keep `--anti.<key>` and `rt.get` | About 400 lines |
| S10 | The specifications | Delete named arguments and the warning on a field written inside `sync`. Neither is built | No code |

## Your call

These rows have a case on both sides. A leaning is given for each.

| Id | Question | For removal | For keeping | Leaning |
|---|---|---|---|---|
| D1 | Variants | No use, about 1300 lines, a second way beside classes, `?T` and `may fail` | Stable rules, 4 findings, every modern language has them | Remove |
| D2 | Simd structs | No use, about 2000 lines in the IR, the verifier, the ABI and the header. T373 and T375 severe | Game maths. Option B keeps the operators, `splat`, `load` and `store` in 400 to 500 lines | Remove, or B for games |
| D3 | `implements` and `use` | No use, T083, T216, T244, T277 severe, 800 to 1000 lines | Your object model: "It implements what it can act as" | Remove |
| D4 | Channels and `select` | No use. With generics a library `Channel<T>` over a `Mutex` works | Familiar syntax. 2 findings | Library type |
| D5 | Lock order checked twice | C4 and C5 at compile time are 1382 lines | The record of dev mode is about 200 lines | Keep the record |
| D6 | Arithmetic `operator fn` | No use, the source of the chain T074, T176, T234, T435 | `a + b` on a vector type of a game | Keep if D2 removes simd |
| D7 | `Changes` and `Watch` | About 230 lines, and most of the `at = here` parameters of the collections | A trap of dev mode for a collection changed in a loop | Keep |
| D8 | `?.` and `try { }` blocks | No use of either | Ordinary forms of other languages | Remove `?.`, keep `try { }` |
| D9 | Closures only as arguments | Ends the rules of T369 and the closure in a tuple | A closure in a local reads well | Remove the local form |

## Keep

Classes, `inherits`, abstract classes, the four visibility levels,
singletons, `construct` and `destruct`. The error model: `may fail`, `fail`,
`try`, `catch`, `yield`. `?*T`, `?T`, `??` and `-> never`. Generics with
hooks and named sets as constraints, carried in library files. Tuples. The
ownership core: `own`, `dup`, moves, `delete`, `destroy`, `lent`, `keep`,
`take` and the move checker E2, with E1. Allocators. `parallel`, `dispatch`
and `join`. `Mutex`, `sync` and atomics. Closures by reference. The
iteration hooks and `for x in &e`. f-strings, `switch` on `str`, direct
imports, `here` and default parameter values. `tests { }` blocks, `allow`
and `unchecked`. C interop and fixed arrays. `serialize`, `anti.regex` as a
library, ConcurrentMap and SpscRing. `--memory-checks`.

## Size of the plan

The rows of Remove and Make smaller take about 20,000 of the 143,000 lines of
`src/antic/`, `src/rt/` and `src/std/`, about 14 percent. D1, D2 and D3 add
about 4,000 more. The language loses about 10 of its 93 keywords and
contextual words, and about 20 with D1 to D4. Every count here is an
estimate from the dossiers.

## Order of the steps

Each step is one feature, with its tests, `docs/decisions.md`, the
specifications and the overview in one commit, as `CLAUDE.md` asks. The
manuals follow in one step at the end, so no chapter of the guide is written
twice.

1. R1 plugins first. Hooks, injection, reflection and the configuration all
   hold parts for them.
2. R2 injection, then R3 hooks and tracing, then S9.
3. R4 and R5 together, which frees the class registry.
4. R6 pattern literals. `if let` on `none` moves out of `sema_pattern.c`.
5. R7, then R15, then S1, D9 and the error rows R14 and S2.
6. R8, then S4, S3, D5 and D4.
7. R10 before D2. Then R9, R11 after `Ring` and `SpscRing` take a capacity,
   R12, S6, D1 before S7, R13 and S8. D3 comes last.
8. S5 and S10.
9. The manuals: the stale lines of `docs/decisions.md`, the six
   contradictions of the audit of 2026-12-01, the specifications, the
   overview and the guide.

Each step changes DESIGN comments that name the rule it removes. The brief of
each step lists them, and each is your decision.

## Questions for Eddie

1. Which rows of Remove and Make smaller do you accept?
2. Your answer to each row of D1 to D9.
3. Does the feature freeze let a removal in without a defect behind it, or
   does each removal need its own answer?
