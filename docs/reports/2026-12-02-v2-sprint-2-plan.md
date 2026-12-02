# Plan of sprint 2 of Anti v2

Sprint 2 builds v2.0 by cutting v1 in place, by answer 6 of the fourth set
of 2026-12-02 in `docs/v2-decisions.md`. This plan merges the orders of work
of `docs/reports/2026-12-02-v2-reuse-compiler.md` (steps A and B) and
`docs/reports/2026-12-02-v2-reuse-rest.md` (steps 1 to 18) into one list. A
deletion takes its compiler half and its runtime and library half in one
step, so the suite stays green.

## How a step runs

- The coordinating session makes a worktree under `build/wt/<step>` on the
  branch `v2-<step>` from `v2`, and gives one coder a brief.
- The coder works in that worktree alone. It follows `CLAUDE.md`: a failing
  test first, `./c test changed` before each commit, a report. It commits
  to its branch and never pushes.
- A code expert of the team reviews each finished branch before the merge,
  against the specification, the brief and `CLAUDE.md`, by Eddie's rule of
  2026-12-02. A branch merges only once the expert accepts it. Changes the
  expert asks for go back to the coder, and the expert reviews again.
- Two steps run at a time, more if Eddie scales the team up. The
  coordinating session rebases each accepted branch on `v2` and merges it. It runs the host suite and both sanitizer
  suites once for the pair, pushes `v2` and removes the worktrees and
  branches.
- `tests/CMakeLists.txt`, `docs/notes/source-tree.md`, `rt_abi.h` and the
  runtime list of `CMakeLists.txt` take a line from nearly every step. The
  merge resolves them.

## Steps

| Step | Work | Needs |
|---|---|---|
| M1 | The test of the examples of the specification, and the guard that a test names every rule id | none |
| M2 | The contexts of the definition of done as matrix contexts, and their guard | none |
| M3 | Memory checks on by default in `anti run` and `anti test`. Measure the suites first and report the times to Eddie | none |
| D1 | Delete plugins, interface versions and injection, both halves. `anti.graphics` takes a setter | none |
| D2 | Delete hooks, tracing, `anti.trace` and reflection. Cut `conf.c` to `B-12` | D1 |
| D3 | Delete simd, `f16`, the flags form, saturation, `mul_high` and `<<%`, with their IR | none |
| D4 | Delete the checks `use-after-free`, `uninitialized-read`, `index-out-of-range`, `exponential-pattern` and `unchecked` | none |
| D5 | Delete the doc warnings of `anti check`, `//#` notes, `fixtures`, `--probe`, `--header` and `doc --dev`. `anti symbols` and `anti license` stay | none |
| D6 | Delete the modules of the later list from `src/std/` | none |
| D7 | Delete `synchronized`, `concurrent`, `sync`, the Mutex syntax, atomic locals, the compile-time lock order and the synchronized collections. Keep the lock-order record of dev mode in the runtime | D4 |
| D8 | Delete `chan`, `select`, `parallel`, `dispatch` and `join`. `worker fn` stays | D7 |
| D9 | Delete variants and nested types | D2 |
| D10 | Delete `?.`, `catch none`, `here`, `do while`, `fallthrough`, `undo`, `try` blocks and `x in lo..hi` | none |
| D11 | Delete `snapshot fn`, `own fn`, `keep own`, `lent`, `transient` and `Shared` | D8 |
| D12 | Delete moves, `own` parameters and locals, `dup`, `take` and `destroy` | D11 |
| D13 | `alloc [n]T` replaces `alloc(T, n)`, `free` and allocator arguments | D12 |
| B1 | Type names, the `c.int` types and the lexical rules | D1 to D6 |
| B2 | Module variables, then no static fields and no singletons | D10 |
| B3 | Two visibility levels, and the removal of `final`, `use`, `constraint`, `type`, `N: int` and class functions with their own type parameters | D9 |
| B4 | Struct field defaults, functions in struct and enum bodies, the twelve operator hooks | D9 |
| L1 | Handles in the runtime and `anti.lang.Handle` | B2 |
| B5 | Interfaces as two-word pointers within one module | D2, B4 |
| B6 | Interfaces across library files and in generic copies, and the removal of sub-objects and thunks | B5 |
| B7 | `as?` through the type id, and the removal of `is` and the checked `as` | B6 |
| B8 | The declared `keep` and `escaping-local` | D12 |
| B9 | Class type arguments in place, `G-7` | D13 |
| B10 | `keep` on interface functions, and the constraints `G-2` to `G-5` | B6, B8 |
| L2 | `Sink`, `Text`, `Format`, `anti.io` and `text.Builder`, with B11 | L1 |
| B11 | `f"..."` as a `Format` value, and `Object.to_text` | B6, L2 |
| L3 | The text functions, `anti.fs`, `anti.os`, `time`, `random`, `mem.Arena` | L2 |
| L4 | `List`, `Map`, `Set`, `sort`, `sort_by`, `delete_all` | B8, B9, L2 |
| L5 | `anti.regex` on `Regex`, and the cut of `patterns.c` | L2 |
| L6 | `anti.thread`, with B12 | L1, D8 |
| B12 | The sendable check and the rules of workers | L6 |
| B13 | The making forms of `C-9`, `E-3`, `R-1`, the options of `B-5` and `TOOL-12`, and the program arguments after `--` of `TOOL-4` | B7 |
| L7 | `anti.json` with the shapes of B14, and the rewrite of `object.c` and `registry.c` | L4, B7, B9 |
| B14 | The shapes and the refusals of `J-4` | L7 |
| L8 | `anti.graphics` to `LIB-16` to `LIB-26` | L1, L2 |
| L9 | `anti.audio` | L8 |
| F1 | The fuzzer and the remaining tests in the syntax of v2 | B1 to B14 |
| Z1 | The manuals, the overview, the guide and the notes rewritten for v2 | every step |

Steps whose needs are met run two at a time, the smaller ones first. M1 and
M2 open the sprint, and M3 follows once Eddie has the measured times.
