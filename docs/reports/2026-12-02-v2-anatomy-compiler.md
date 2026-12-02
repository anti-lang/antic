# Anatomy of the v1 compiler

A map of `src/antic/` at commit 9a576236, for the choice of what v2 reuses.
It judges code, not features. The designer judges the features.

## Method

- Lines: `wc -l` of each file. The 161 files hold 112,873 lines.
- Class: N is feature-neutral, F serves one feature, M mixes features into
  shared code. An M row names the features and their rough share.
- Fixes: the findings of `docs/audit/tests-findings.md` whose fix commit
  changed the file, with the severe ones in brackets. 341 of the 469
  findings changed `src/antic/`. A finding whose fix spans two files
  counts in both.
- Max: the longest function body of the file, in lines.
- Tref: comments of the file that cite a finding id, a sign of a rule
  bent by a fix.

## Totals by stage

| Stage | Lines | Findings (severe) | Per 1,000 lines | Class |
|---|---:|---:|---:|---|
| Driver and options | 6,798 | 21 (4) | 3.1 | M |
| Lexer | 1,843 | 1 (0) | 0.5 | M, light |
| Parser | 5,391 | 25 (1) | 4.6 | M |
| AST | 2,681 | 12 (8) | 4.5 | M |
| Types | 3,632 | 15 (8) | 4.1 | M |
| Checker | 24,825 | 161 (37) | 6.5 | M |
| Safety analyses | 7,517 | 26 (1) | 3.5 | M |
| Generics and copies | 4,951 | 32 (10) | 6.5 | F |
| Patterns | 2,712 | 10 (3) | 3.7 | F, wanted in v2 |
| Doc warnings and pages | 1,579 | 11 (0) | 7.0 | F, tooling |
| Library files | 9,095 | 30 (13) | 3.3 | M |
| Lowering | 16,425 | 76 (59) | 4.6 | M |
| IR and verifier | 4,426 | 10 (9) | 2.3 | N |
| Optimizer and memory checks | 2,392 | 6 (5) | 2.5 | N |
| Whole-program pass | 2,991 | 3 (1) | 1.0 | M |
| LLVM emission | 5,688 | 4 (3) | 0.7 | N |
| Debug info | 431 | 0 | 0 | N |
| Layout, ABI, targets | 2,384 | 8 (6) | 3.4 | N |
| C header writer | 2,064 | 8 (2) | 3.9 | M |
| Linker and object formats | 2,831 | 3 (0) | 1.1 | N |
| Utilities | 2,217 | 8 (0) | 3.6 | N |

The back end, from the IR to the linker, holds 21,143 lines and 34
findings, 1.6 per 1,000 lines. Ten of the 34 came from features: seven
cross-module table checks in `ir.c` (T243 to T251), and one each from
plugins, f16 and reflection. The front end, from the lexer to lowering,
holds 76,360 lines and about 5 findings per 1,000 lines. Lowering carries
59 severe findings, the most of any stage.

## Files by stage

Headers sit in the stage totals. A header row appears where its fixes
stand out.

### Driver, options, lexer, parser, AST, types

| File | Lines | Purpose | Class | Fixes | Max |
|---|---:|---|---|---:|---:|
| main.c | 622 | command line, 54 options | M: 15 options serve hooks, trace, injection, plugins, reflection | 2 (0) | 340 |
| driver.c | 2,237 | runs one compilation end to end | M: plugins, trace patterns, package versions, about 25% | 11 (3) | 196 |
| driver_index.c | 231 | `anti-plugins.toml` | F: plugins | 0 | 30 |
| driver_library.c | 633 | library for C, plugin, bundled runtime | M: plugins, about 100 lines | 5 (0) | 63 |
| driver_link.c | 890 | inputs of a link, SDK, native libraries | N, plugin host exports 80 lines | 5 (1) | 95 |
| driver_search.c | 418 | library files of the imports | N | 2 (0) | 81 |
| antic.c | 222 | walks for `anti` commands | N | 0 | 43 |
| modpath, userdirs, applesdk, notice, say | 826 | paths, install, SDK, licence text | N | 1 (0) | 52 |
| lexer.c | 1,626 | tokens, literals, nested `f"..."` | M: `re"..."`, f-strings, v1 keyword table | 1 (0) | 90 |
| parser.c | 932 | token stream, imports, recovery | M: `provides`, `tests` blocks | 8 (0) | 128 |
| parser_clause.c | 191 | `allow` and `unchecked` clauses | N | 0 | 61 |
| parser_decl.c | 817 | signatures, members, type parameters | M: `atomic`, nested types, `compatible` | 4 (0) | 133 |
| parser_expr.c | 1,168 | expressions by precedence | M: `parallel`, `dispatch`, `snapshot fn` | 8 (1) | 203 |
| parser_item.c | 732 | items, class bodies | M: variants, `inject`, nested, `synchronized` | 7 (0) | 226 |
| parser_stmt.c | 876 | statements and blocks | M: `sync`, `select`, `catch`, `undo` | 7 (1) | 179 |
| parser_type.c | 472 | types, `<` scan | M: channels, `atomic` | 0 | 181 |
| ast.h | 1,207 | the syntax tree | M: 9 of 39 expression kinds and 4 of 22 statements serve one feature | 12 (8) | |
| ast_dump.c | 1,161 | `--dump-ast`, `--dump-types` | M, follows every node | 1 (1) | 321 |
| ast_walk.c | 294 | one walk of a body | N | 1 (1) | 129 |
| types.c | 2,542 | interned checked types, predicates | M: thread safety, `Regex`, simd, flags, `?T` | 12 (7) | 95 |

### Checker and safety analyses

| File | Lines | Purpose | Class | Fixes | Max | Tref |
|---|---:|---|---|---:|---:|---:|
| sema.c | 1,545 | scopes, lookup, narrowing | M: nested types, f16, generics | 24 (4) | 118 | 5 |
| sema_call.c | 3,183 | calls, members, handlers | M, about 40%: errors, generics, plugin calls, `inject`, `mul_high`, reflection | 27 (6) | 119 | 14 |
| sema_chain.c | 105 | chains of constants and aliases | N | 0 | 62 | 0 |
| sema_class.c | 2,000 | class model, tables, `construct` | M: hooks, contracts, nested types, singletons | 19 (5) | 138 | 8 |
| sema_closure.c | 565 | anonymous functions, captures | F: closures, snapshots | 2 (0) | 89 | 2 |
| sema_const.c | 1,933 | constant evaluation | M, mostly core: flags, Mutex | 24 (7) | 117 | 10 |
| sema_declare.c | 1,885 | declaration passes | M: singletons, variants, simd, `inject`, `provides` | 10 (1) | 83 | 12 |
| sema_export.c | 834 | what crosses to C | M: variants, nested types, atomics | 8 (0) | 183 | 2 |
| sema_expr.c | 3,151 | expressions | M, about 60%: `?T`, snapshots, variants, change watches, f16 | 39 (7) | 347 | 18 |
| sema_hash.c | 739 | `x.hash()` | F: hashing | 4 (1) | 58 | 3 |
| sema_operator.c | 1,065 | operators, `operator fn` | M: language hooks, flags | 16 (1) | 86 | 14 |
| sema_simd.c | 632 | simd structs | F: simd | 2 (0) | 94 | 1 |
| sema_stmt.c | 3,123 | statements, paths, `switch` | M, about 55%: `sync`, `select`, handlers, variants, flags | 25 (8) | 308 | 6 |
| sema_thread.c | 988 | atomics, Mutex, channels, workers | F: threads | 11 (8) | 105 | 1 |
| sema_value.c | 1,019 | ownership and moves | M: core value rules, `take`, `own` fields | 8 (4) | 80 | 7 |
| sema_checker.h | 1,145 | checker state, 70 fields | M | 40 (11) | | |
| warnings.c, diagnostic.c | 326 | warning table, message list | N | 2 (0) | 24 | 1 |
| sema_escape.c | 1,563 | `escaping-local` | M: closures, workers | 8 (0) | 81 | 2 |
| sema_free.c | 1,330 | `use-after-free` | M: error paths | 9 (1) | 165 | 4 |
| sema_index.c | 993 | `index-out-of-range` | N | 3 (0) | 59 | 3 |
| sema_uninit.c | 1,309 | `uninitialized-read` | N | 6 (1) | 159 | 2 |
| sema_lock.c | 1,382 | `lock-order`, `blocking-under-lock` | F: locks | 1 (0) | 53 | 1 |
| sema_safety.c | 940 | thread-safe classes | F: `synchronized`, `concurrent` | 2 (0) | 72 | 3 |

### Generics, patterns, doc, library files

| File | Lines | Purpose | Class | Fixes | Max |
|---|---:|---|---|---:|---:|
| sema_generic.c | 3,113 | parameters, constraints, inference | F: generics, with language hooks and nested types | 24 (3) | 139 |
| sema_copies.c | 1,838 | clones the checked tree per use | F: generics, touches every node kind | 11 (8) | 186 |
| pattern.c | 1,431 | checks `re"..."` through PCRE2 | F: patterns | 4 (0) | 94 |
| sema_pattern.c | 1,128 | pattern methods, `Match` | F: patterns | 6 (3) | 97 |
| lower_pattern.c | 80 | literal compiled before `main` | F: patterns | 0 | 29 |
| sema_doc.c | 651 | doc warnings of `anti check` | F: tooling | 5 (0) | 116 |
| docpage.c | 928 | pages of `anti doc` | F: tooling | 6 (0) | 91 |
| antl.c, antl_io.c | 436 | format header, primitives | N | 6 (5) | 48 |
| antl_locks.c | 126 | lock orders of a module | F: locks | 0 | 52 |
| antl_read.c | 1,469 | types and items of a file | M: generics a third, singletons, `inject` | 13 (7) | 128 |
| antl_read_ir.c | 1,888 | IR of a file | M, mostly N: cross-version checks of tables, signatures, copies | 12 (9) | 125 |
| antl_tree.c | 2,307 | checked trees of generics | F: generics, one walker per node kind | 9 (8) | 202 |
| antl_verify.c | 1,239 | rules of a read tree | M: simd, variants, workers | 5 (1) | 163 |
| antl_write.c | 1,263 | the writer | M: generics 40%, `inject` 15% | 16 (9) | 235 |
| antl.h | 73 | records of the format | M | 16 (11) | |

### Lowering

| File | Lines | Purpose | Class | Fixes | Max | Tref |
|---|---:|---|---|---:|---:|---:|
| lower.c | 1,539 | helpers, `lower_module` | M: pattern constructor, trace, singletons | 12 (10) | 147 | 3 |
| lower_check.c | 545 | dev-mode checks | N | 1 (0) | 98 | 1 |
| lower_class.c | 696 | init, `construct`, thunks | M: hooks, `inject`, singletons | 6 (5) | 74 | 1 |
| lower_desc.c | 2,117 | descriptors and tables | M, mostly F: reflection, serialize, versions | 20 (16) | 138 | 9 |
| lower_eq.c | 742 | default `==` | F: default equality | 1 (1) | 62 | 1 |
| lower_error.c | 411 | error channel | F: `may fail` | 4 (4) | 80 | 0 |
| lower_expr.c | 2,377 | expressions, calls, casts | M, about 35%: flags, variants, `?T`, views | 23 (20) | 275 | 6 |
| lower_function.c | 674 | bodies, closure contexts | M: closures, snapshots, trace, hidden lock | 4 (4) | 67 | 0 |
| lower_hash.c | 554 | default hash | F: hashing | 1 (1) | 55 | 0 |
| lower_hook.c | 231 | hook sites | F: hooks, trace | 3 (2) | 44 | 2 |
| lower_owning.c | 1,008 | teardown, copy, clear | M, mostly core: variants, snapshots | 5 (5) | 73 | 1 |
| lower_place.c | 719 | places and addresses | N | 7 (4) | 86 | 2 |
| lower_simd.c | 580 | simd operations | F: simd, f16 | 0 | 143 | 0 |
| lower_stmt.c | 2,181 | statements, loops, exits | M, about 45%: handlers, `undo`, iteration hooks, flags | 16 (12) | 250 | 5 |
| lower_sync.c | 443 | Mutex, channels, `select` | F: threads | 0 | 76 | 0 |
| lower_worker.c | 624 | `parallel`, `dispatch` | F: workers | 8 (8) | 52 | 1 |
| lower_lowerer.h | 945 | lowerer state, 51 fields | M: 18 fields serve one feature | 18 (16) | | |

### Back end, header, utilities

| File | Lines | Purpose | Class | Fixes | Max |
|---|---:|---|---|---:|---:|
| ir.c | 1,302 | module, tables, appenders | N | 7 (7) | 34 |
| ir.h | 1,189 | the IR | N, with feature operations, see question 2 | 10 (9) | |
| ir_fold.c, arith.c | 344 | constant folding of n bits | N | 0 | 63 |
| ir_print.c | 631 | `--dump-ir` | N | 1 (1) | 184 |
| ir_verify.c | 856 | structure, types, assignment | N | 0 | 174 |
| `optimize.c` | 1,767 | passes over a function | N | 1 (1) | 77 |
| reach.c | 211 | what the entries reach | N | 1 (1) | 46 |
| memcheck.c | 276 | `--memory-checks` | N | 1 (0) | 51 |
| whole.c | 985 | class model, devirtualisation, merge of copies | M: classes, generics, singletons, plugin symbols | 2 (1) | 91 |
| whole_tables.c | 1,860 | runtime tables | F: reflection, injection, plugins, versions | 1 (0) | 125 |
| llvm_emit.c | 946 | module text, globals, roots | N, COFF plugin imports 100 lines | 2 (1) | 113 |
| llvm_emit_call.c | 941 | C convention, atomics | N | 2 (2) | 105 |
| llvm_emit_facts.c | 467 | ranges, tbaa, weights | N | 0 | 51 |
| llvm_emit_function.c | 2,000 | instructions | M: simd 345, flags 200, saturation 70, `mul_high` 50 lines | 1 (1) | 140 |
| llvm_emit_nan.c | 541 | one NaN on every target | N | 0 | 43 |
| llvm_run.c, llvm_target.c | 423 | opt and llc, triples | N | 0 | 64 |
| llvm_debug.c | 312 | debug metadata | N | 0 | 47 |
| layout.c | 804 | layout per target, folding | N | 4 (3) | 161 |
| abi.c | 390 | C convention classes | N | 2 (2) | 56 |
| rt_abi.c, rt_abi.h | 634 | runtime contract, 71 functions | M: about 50 functions serve one feature | 2 (1) | 19 |
| target.c, cpu.c | 243 | targets, CPU levels | N | 0 | 20 |
| header.c | 2,031 | C header | M: variants, simd, flags, nested, snapshots, f16 | 8 (2) | 69 |
| linker.c | 1,321 | lld and platform linkers | N, plugin links 150 lines | 3 (0) | 56 |
| coff.c | 1,219 | join of COFF objects | N | 0 | 100 |
| platform.c | 1,204 | host layer for antic and anti | N | 6 (0) | 57 |
| `alloc.c`, `arena.c`, `text.c`, `ptrset.c`, `sha256.c` | 671 | allocation, buffers, sets, digest | N | 0 | 31 |

### Coupling

The back end includes `ir.h`, `rt_abi.h`, `target.h` and `cpu.h` alone.
No back-end file includes `ast.h`, `sema.h` or `types.h`. The unit tests
`test_ir.c` and `test_llvm_emit.c` build their IR by hand, with about 100
calls each, so the back end has tests of its own. Of the runtime
functions, the LLVM writer names the atomics and the two f16 conversions
alone.

Lowering includes `sema.h`, `types.h` and `ast.h`, so it belongs to the
front end. The library file reaches both sides: `antl_read_ir.c` reads the
IR, while `antl_read.c`, `antl_write.c` and `antl_tree.c` serialize the
checker's types and trees. `header.c` reads `sema.h`.

| Feature | Reaches into |
|---|---|
| hooks, trace | main, driver, parser, sema_class, sema_generic, lower_class, lower_hook, lower_stmt, rt_abi |
| injection | main, parser_item, sema_call, sema_declare, antl_write, lower_class, ir.h class record, whole_tables |
| plugins | main, driver, driver_index, driver_library, driver_link, parser, sema_call, ir.h module flags, whole, whole_tables, llvm_emit, linker, reach |
| reflection | sema_call, lower_desc, whole_tables, main |
| versions | parser_decl, sema_declare, lower_desc, antl_read_ir, ir.h table records, whole_tables |
| patterns | lexer, types, sema_pattern, pattern, lower, lower_pattern, driver link of PCRE2 |
| simd | parser, sema_simd, types, lower_simd, ir.h, ir_verify, `optimize.c`, layout, abi, llvm_emit_function, memcheck, header |
| flags, saturation | sema_stmt, sema_operator, lower_expr, lower_stmt, ir.h, ir_verify, layout, llvm_emit_function, header |
| variants | parser_item, sema_declare, sema_expr, sema_stmt, sema_export, lower_desc, lower_expr, lower_owning, antl_verify, header |
| nested types | parser, sema, sema_class, sema_declare, sema_generic, antl_read_ir, header |
| snapshots | parser_expr, sema_closure, sema_expr, lower_function, lower_owning, header, rt_abi |
| synchronized, concurrent | parser_item, parser_type, types, sema_stmt, sema_safety, sema_lock, lower_function, lower_sync, rt_abi |
| workers, channels | parser_expr, parser_stmt, sema_thread, sema_escape, sema_lock, lower_worker, lower_sync, ir.h function flag, rt_abi |

## Question 1: keep, trim or rewrite

| Group | Lines | Files |
|---|---:|---|
| Keep as they are | 23,414 | IR, optimizer, memory checks, LLVM emission, debug info, layout, ABI, targets, linker, COFF, utilities, diagnostics and warnings, the neutral driver files |
| Keep after removing features | 32,415 | lexer, parser, AST, types, `main.c`, `driver.c`, `driver_library.c`, `whole.c`, `header.c`, library-file IR side, patterns, doc tooling, `lower_check.c`, `lower_place.c`, `lower_owning.c`, `sema_chain.c`, `sema_index.c`, `sema_uninit.c` |
| Rewrite | 46,407 | the checker core, `sema_escape.c`, `sema_free.c`, generics, `antl_read.c`, `antl_write.c`, `antl_tree.c`, `antl_verify.c`, `lower.c`, `lower_class.c`, `lower_desc.c`, `lower_error.c`, `lower_expr.c`, `lower_function.c`, `lower_stmt.c` |
| Delete with the feature | 10,637 | `driver_index.c`, `whole_tables.c`, `sema_closure.c`, `sema_hash.c`, `sema_simd.c`, `sema_thread.c`, `sema_lock.c`, `sema_safety.c`, `antl_locks.c`, `lower_eq.c`, `lower_hash.c`, `lower_hook.c`, `lower_simd.c`, `lower_sync.c`, `lower_worker.c` |

The first group runs unchanged when the front end never emits a feature.
Its feature code then lies idle: about 680 lines of `llvm_emit_function.c`,
350 lines of plugin links and about 50 rows of `rt_abi.h`. Each can go
later without touching the rest. A feature the designer keeps moves its
files from the last group into the rewrite group.

## Question 2: is the IR free of the features

Mostly. The core operations are neutral: arithmetic, comparisons,
conversions, the overflow pair `IR_ADD_OV` with `IR_BRANCH_OV`, memory,
bitfields, lifetimes, calls and terminators. Sizes stay symbolic, so a
library file is the same on every host. A smaller front end can lower into
this IR and reuse the back end unchanged.

| IR element | Exists for |
|---|---|
| `IR_ADD_FL`, `IR_SUB_FL`, `IR_MUL_FL`, `IR_SHL_FL`, `IR_SHR_S_FL`, `IR_SHR_U_FL`, `IR_NEG_FL`, `IR_FLAG` | the `Flags` form |
| `IR_ADD_SAT_S`, `IR_ADD_SAT_U`, `IR_SUB_SAT_S`, `IR_SUB_SAT_U`, `IR_MUL_SAT_S`, `IR_MUL_SAT_U` | saturating operators |
| `IR_MULH_S`, `IR_MULH_U` | `mul_high` |
| `IR_VBINARY`, `IR_VUNARY`, `IR_VSPLAT`, `IR_VSELECT`, `IR_VSHUFFLE`, `IR_VREDUCE`, `ir_aggtype.simd` | simd structs |
| `IR_HEXT`, `IR_HTRUNC` | `f16` |
| `IR_LOCK` scalar type | Mutex |
| `ir_field.atomic`, `ir_function.worker` | atomics, workers |
| `ir_class.injects` | injection |
| `ir_class.provides`, `ir_module.plugin`, `ir_module.hosts` | plugins |
| `ir_table_read`, `ir_table_write`, `ir_generic_copy` | cross-module checks of tables and generic copies |
| `IR_CLASS_SINGLETON`, `mutable_fields` | singletons |
| `IR_ACCESS_TABLE`, `IR_ACCESS_ENTRY`, the slot of a table call | classes and interfaces |

Two couplings remain outside the IR. `whole_program` writes the class
registry, the slots of injection and the reflection trampolines, which the
runtime reads. Most of them stay unwritten when the program does not reach
them. The other is the runtime contract of `rt_abi.h`, which trims together
with the runtime.

## Question 3: cut the front end or write a new one

Cutting features out of the v1 front end costs this:

- Features sit inside the longest functions: `check_expr_inner` 347 lines,
  `check_stmt_kind` 308, `lower_expr_value` 275, `lower_stmt_kind` 250,
  `put_type` 235, `item_level` 226, `io_expr_body` 202.
- State is shared. `struct checker` holds 70 fields and `struct lowerer`
  51, of which 18 serve hooks, trace, patterns, reflection, versions or
  the error channel.
- Rules bent by fixes stay behind. The checker, parser and types carry 164
  comments that cite a finding, lowering 32, the library file 9. The back
  end carries 12.
- The library file serializes every node kind and every feature's facts.
  `antl_tree.c` and `antl_write.c` change with each feature removed.
- The density stays. The checker and generics hold 6.5 findings per 1,000
  lines, lowering 59 severe findings in 16,425 lines.

Cutting keeps a working compiler at each step, and the suite of about
8,700 tests checks each step. A step that removes a feature also removes
its tests, so interactions among the kept features keep the coverage they
had.

Writing a new checker and lowering against the same IR costs this:

- The rewrite group holds 46,407 lines in v1. A core with fewer features
  needs fewer lines, but the size depends on the v2 specification.
- Defects fixed once can return. The kept tests of `tests/matrix/` and
  `tests/programs/` guard each construct that v2 keeps, with their pinned
  outputs.
- `ir_verify.c` checks every function at the boundary, and the back-end
  unit tests stay as they are, so a lowering defect shows at the IR.

Recommendation: keep the back end and the plumbing unchanged, 23,414
lines. Trim the lexer, parser, AST and types. They keep the v1 syntax and
show 0.5 to 4.6 findings per 1,000 lines. Write a new checker, lowering
and library-file writer against `ir.h`, one construct at a time, porting
each rule from v1 with its tests. The new work then lands where v1 shows
the most findings and the most bent rules. The part with the fewest, the
back end, stays.

## Questions for Eddie

- Do classes with tables stay in v2. The answer decides `whole.c`,
  `lower_class.c`, `lower_desc.c` and `sema_class.c`, about 5,800 lines.
- Do generics stay as copies made from checked trees in library files.
  That mechanism spans `sema_copies.c`, `antl_tree.c` and part of
  `antl_read_ir.c`. T247 to T251, all severe, came from its digests and
  the signatures beside them.
- Do the idle feature operations of the IR and the LLVM writer stay
  dormant, or go in the first trim.
