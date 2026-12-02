# Reuse map of the compiler

What v2 does with each file of `src/antic/`, judged against
`build/v2/anti-v2-spec.md`, `build/v2/feature-ledger.md` and
`docs/v2-decisions.md`. The line counts and finding counts come from
`build/v2/anatomy-compiler.md`.

## Verdict and its change from the anatomy

The anatomy proposed a new checker and new lowering against the same IR.
Against the specification, the verdict changes to cutting the v1 front end
in place, then rewriting the parts whose model the specification replaces.
Three facts carry the change:

- The ledger gives 43 of its 98 core rows the reason "Unchanged" and 11
  more the reason "Machinery". The checker and lowering of structs, enums,
  tuples, `?T`, loops, `switch`, `defer`, errors, closures and generics
  stay valid code.
- About 167 of the 290 findings whose fix touched the front end name a
  construct the specification drops. The count comes from a keyword match
  over the rows, so it is rough. Cutting removes the code those fixes bent.
- Every step must end with a green suite. A cut keeps the compiler working
  after each step. A new checker passes no test of the kept suite until it
  covers most of the language.

The hot functions stay after the cuts: `check_expr_inner`,
`check_stmt_kind`, `lower_expr_value` and `lower_stmt_kind`. Each cut step
splits a function it leaves above 150 lines.

## Groups with line totals

| Group | Lines in v1 | Lines that go | Files |
|---|---:|---:|---|
| Keep as is | 9,874 | 0 | utilities, diagnostics, the LLVM writer apart from two files, debug info, targets, CPU levels, COFF, `ir_fold.c`, `arith.c`, `reach.c`, `antic.c`, `lower_pattern.c`, `modpath.c`, `userdirs.c`, `applesdk.c`, `notice.c` |
| Keep after cutting, back end | 13,503 | about 2,600 | `ir.c`, `ir.h`, `ir_print.c`, `ir_verify.c`, `optimize.c`, `memcheck.c`, `whole.c`, `llvm_emit.c`, `llvm_emit_function.c`, `layout.c`, `abi.c`, `rt_abi.*`, `linker.*` |
| Keep after cutting, driver and tools | 8,279 | about 2,000 | `main.c`, `driver.c`, `driver_link.c`, `driver_library.c`, `driver_search.c`, `header.c`, `docpage.c` |
| Keep after cutting, front end | 64,633 | about 19,000 | lexer, parser, AST, types, checker, generics, library files, lowering |
| Rewrite | 3,136 | 3,136 | `lower_desc.c`, `sema_value.c` |
| Delete | 13,448 | 13,448 | the 16 files of the last table |

After the cuts about 72,000 lines remain. The new code of the next section
adds about 11,000.

## Files, by stage

A row names what goes by its v1 feature, and what changes because of the
specification.

### Driver, lexer, parser, AST, types

| File | Verdict | What goes, what changes |
|---|---|---|
| `main.c` | cut | `--trace`, `--no-trace`, `--no-hooks`, `--inject`, `--no-runtime`, `--closed`, `--no-reflect`, `--bundle-runtime`, `--soname`, the profile options, `--doc-warnings`, `--warn-undocumented` |
| `driver.c` | cut | plugins, trace patterns, injection, reflection, interface versions, the bundled runtime |
| `driver_library.c` | cut | plugin libraries and the marker member of the bundled runtime. `--lib static` and `--lib shared` stay |
| `driver_link.c`, `driver_search.c` | cut | plugin host exports, `link linux` lines |
| `driver_index.c` | delete | plugins |
| `lexer.c` | cut | type names as keywords, tokens `?.`, `<<%`, `+|`. New: `as?`, the messages of `L-1`, `L-9`, `L-13`, `L-14` |
| `parser*.c` | cut | variants, nested types, `synchronized`, `concurrent`, `inject`, `provides`, `trace`, `compatible`, static fields, `atomic`, `use`, `final`, `protected`, `internal`, `chan`, `sync`, `select`, `undo`, `try { }`, `do while`, `fallthrough`, `parallel`, `dispatch`, `join`, `snapshot fn`, `?.`, `x in lo..hi`, `catch none`, `here`, `alloc(T, n)`, `free`, `dup`, `take`, `destroy`, `constraint`, `type`, `N: int`, `fixtures`, `unchecked` |
| `parser*.c` | new | `implements` in the class header, module `let`, functions in struct and enum bodies, `keep` on every pointer parameter, `alloc [n]T`, `as?` |
| `ast.h`, `ast_dump.c`, `ast_walk.c` | cut | 10 expression kinds, 6 statement kinds, `ITEM_VARIANT`, `ITEM_CONSTRAINT`, `ITEM_TYPE` |
| `types.c` | cut | `f16`, variants, thread safety, `Regex` methods on `str`, nested types, `atomic` |
| `types.c` | changed | an interface pointer becomes a type of two words, `Format` a type of two words, type names become names of `anti.lang` |

### Checker

| File | Verdict | What goes, what changes |
|---|---|---|
| `sema.c`, `sema_declare.c` | cut | nested types, four visibility levels, singletons, static fields, `inject`, `provides`, `compatible`, simd, variants |
| `sema_call.c` | cut | plugin calls, injection, `mul_high`, `reflect.call`, failing calls inside operands, the str methods of patterns |
| `sema_call.c` | changed | `T(args)` against `T { }` by `C-9`, inference up the bases by `G-9`, the `keep` check at an argument |
| `sema_class.c` | cut | hooks, `final`, `use`, sub-objects of interfaces, singletons |
| `sema_class.c` | changed | interfaces hold functions alone, `implements` in the header, a struct implements an interface by `C-14` |
| `sema_expr.c` | cut | snapshots, variants, singletons, change watches, `f16`, `?.`, `x in`, `collect`, `is`, the checked `as` of a class |
| `sema_expr.c` | changed | `f"..."` is a `Format` argument, so the format checks move to new code. `as?` arrives |
| `sema_stmt.c` | cut | `sync`, `select`, the flags form, variant arms, `undo`, `try` blocks, `do while`, `fallthrough`, `fixtures` |
| `sema_operator.c` | cut | module-level operators, flags, the three iteration hooks become two |
| `sema_hash.c` | cut | the default hash of a class and of a synchronized class |
| `sema_closure.c` | cut | snapshots, `own fn`, `keep own`. A literal stands as an argument alone by `F-6` |
| `sema_const.c`, `sema_export.c`, `sema_chain.c`, `warnings.c` | cut | Mutex constants, variants and nested types in the header, `constraint` and `type` chains, the dropped warnings |
| `sema_value.c` | rewrite | moves, `own` parameters, `dup`, `take`, `destroy`, the copy refusals. What remains is `M-8` and `M-9`, about 300 lines |
| `sema_escape.c` | cut, then extend | closures and workers. Kept by answer 1 of 2026-12-02. The anatomy's "rewrite" changes to the base of the `keep` check |
| `sema_free.c`, `sema_uninit.c`, `sema_index.c` | delete | the ledger drops the three checks, and dev mode checks the rest. The anatomy kept the last two |
| `sema_lock.c`, `sema_safety.c`, `sema_simd.c` | delete | lock order, thread-safe classes, simd |
| `sema_thread.c` | delete | atomics, Mutex and channels become `anti.thread`. About 250 lines of worker checks move into the sendable check |
| `sema_pattern.c` | delete | methods on `str`, groups as fields, `limit`, `patch`. `R-4` puts the methods in the library |
| `sema_doc.c` | delete | doc warnings are on the later list |

### Generics, patterns, library files

| File | Verdict | What goes, what changes |
|---|---|---|
| `sema_generic.c`, `sema_copies.c` | cut | `constraint` sets, `Number`, `type` aliases, `N: int`, type parameters of class functions, generic workers, nested types in generics |
| `sema_generic.c` | changed | constraints name the new interfaces, copies call their functions directly by `G-5`, the in-place flag of `G-7` |
| `pattern.c` | cut | the tree for `exponential-pattern` and the least match length |
| `antl_read.c`, `antl_write.c`, `antl_tree.c`, `antl_verify.c` | cut | every dropped node kind, injection, singletons, simd, variants |
| `antl_*.c` | new | `keep` marks, `G-7` flags, module variables, interface tables, shapes |
| `antl_read_ir.c` | cut | plugin and injection records. The cross-module table and digest checks stay, for a base of another module and for `G-10` |
| `antl_locks.c` | delete | lock order |

### Lowering

| File | Verdict | What goes, what changes |
|---|---|---|
| `lower.c`, `lower_place.c`, `lower_check.c` | cut | trace, singletons, the checks of `+|` and `<<%` |
| `lower_class.c` | cut | interface and promoted-field thunks, the `get` of a singleton, injection. Init and `construct` stay |
| `lower_desc.c` | rewrite | reflection records, version chains, the descriptors of variants. It becomes the shapes of `J-1` and the class and interface tables with a type id |
| `lower_expr.c` | cut | `lower_format`, the flags form, carry, variants, `collect`, atomics |
| `lower_stmt.c` | cut | `undo`, the flags `let`, variant arms, `select`, the iteration hook `value` |
| `lower_function.c` | cut | snapshots, trace, the hidden lock |
| `lower_owning.c` | cut | the copy and clear of owning values, since values own nothing. The teardown of `M-7` stays |
| `lower_eq.c`, `lower_hash.c` | cut | the defaults of classes and synchronized classes. `T-17` keeps plain data |
| `lower_error.c` | cut | the guard of `catch` on a `?*T`, `catch none`, `try` blocks |
| `lower_hook.c`, `lower_simd.c`, `lower_sync.c`, `lower_worker.c` | delete | hooks, simd, Mutex and channels, `parallel` and `dispatch` |

### Back end, header, whole program

| File | Verdict | What goes, what changes |
|---|---|---|
| `ir.h`, `ir.c`, `ir_print.c`, `ir_verify.c`, `optimize.c`, `memcheck.c` | cut | the operations of the next section but one |
| `llvm_emit_function.c` | cut | simd 345, flags 200, saturation 70, `mul_high` 50, `f16` 10 lines |
| `llvm_emit.c`, `linker.c` | cut | COFF plugin imports, plugin links |
| `layout.c`, `abi.c` | cut | simd alignment and vector passing |
| `rt_abi.*` | cut | the rows of hooks, snapshots, Mutex, the object lock, channels, `dispatch`, change walks and `f16`, about 45 of 71 |
| `whole.c` | cut | sub-object conversion, the singleton check, plugin symbol checks. New: devirtualisation through interface tables, the types below a type for `J-1` |
| `whole_tables.c` | delete | reflection trampolines, injection slots, plugin provides, slot bitmaps. Its class registry, about 100 lines, moves to the shapes |
| `header.c` | cut | variants, simd, flags, nested types, snapshots, `f16` |
| `docpage.c` | cut | variants, nested types, injection |

## New compiler code

| Rules | Work | Lines |
|---|---|---:|
| `C-13` to `C-16` | interface pointer type, conversion from a class or struct pointer, call through entry, `delete` through entry 0, `==` of objects, one table per type and interface, tables of generic copies, the library-file records | 2,300 |
| `C-17` | `as?` through the type id of a class table or an interface table | 300 |
| `C-19` | `type_name` and `to_text` of `Object` | 200 |
| `M-11` to `M-17` | `keep` marks in signatures, the body check of `M-14`, refusal at a `keep` argument, marks of interface functions and of `extern fn`, marks in the library file and its digest | 1,100 |
| `M-3`, `M-5` | `alloc [n]T`, arrays of class values made in place | 400 |
| `M-8` | `own` on `List`, `Map` and `Set` fields deletes their elements | 300 |
| `W-1` to `W-8` | `Format` as a code and a context, the argument rules of `W-1` and `W-2`, lowering of the parts as a function literal that writes into a `*Sink`, `str` to `Format`, the specifications as library calls | 1,200 |
| `J-1`, `J-4` | shapes per copy of `json.write`, `json.read` and `lang.shape_of`, the types below a class or an interface, the refusal that names the field path | 1,600 |
| `K-1` to `K-3` | sendable types, the arguments and result of a worker, the values sent on a channel, no module variable in a worker body | 500 |
| `G-7` | the in-place analysis to a fixed point, the class type argument check, the flag in the library file | 800 |
| `G-2`, `G-4`, `G-5` | interfaces of the new form as constraints, `*C` meeting the interfaces of `C` | 500 |
| `P-5` | module variables with `pub`, constant initial values and the pointer rule | 600 |
| `L-12`, `P-9` | type names as identifiers of `anti.lang`, the C types of `anti.c` | 500 |
| `T-6`, `T-7`, `T-10` | struct field defaults, functions in struct and enum bodies | 600 |
| `E-3`, `R-1` | failing calls in four places, a literal of type `*Regex` | 250 |
| | Total | 11,150 |

## The IR

Operations and records that go:

| Element | Dropped feature |
|---|---|
| `IR_ADD_FL`, `IR_SUB_FL`, `IR_MUL_FL`, `IR_SHL_FL`, `IR_SHR_S_FL`, `IR_SHR_U_FL`, `IR_NEG_FL`, `IR_FLAG`, `enum ir_flag` | the `Flags` form |
| `IR_ADD_SAT_S`, `IR_ADD_SAT_U`, `IR_SUB_SAT_S`, `IR_SUB_SAT_U`, `IR_MUL_SAT_S`, `IR_MUL_SAT_U` | saturating operators |
| `IR_MULH_S`, `IR_MULH_U` | `mul_high` |
| `IR_VBINARY`, `IR_VUNARY`, `IR_VSPLAT`, `IR_VSELECT`, `IR_VSHUFFLE`, `IR_VREDUCE`, `ir_aggtype.simd` | simd structs, on the later list |
| `IR_HEXT`, `IR_HTRUNC` | `f16` |
| `ir_class.injects`, `ir_inject` | injection |
| `ir_class.provides`, `ir_provides`, `ir_module.plugin`, `ir_module.hosts` | plugins |
| `ir_subtable` | interface sub-objects |
| `IR_CLASS_SINGLETON`, `IR_CLASS_FINAL`, `mutable_fields` | singletons, `final` |
| `IR_FORM_VARIANT` | variants |

Operations and records that stay: the core operations, `IR_ADD_OV` with
`IR_BRANCH_OV`, bitfields, lifetimes, `IR_ACCESS_TABLE` and
`IR_ACCESS_ENTRY`, `ir_table_read`, `ir_table_write` and
`ir_generic_copy`. `IR_LOCK` and `ir_field.atomic` stay if the runtime map
builds `Locked<T>` and `Atomic<T>` on them. `ir_function.worker` stays for
the one-word worker value of `F-5`.

New records, and no new operation:

| Record | Rules | Shape |
|---|---|---|
| `ir_itable` | `C-15` | the interface, the type and the global of the table. Entry 0 the teardown, entry 1 the type id, then the functions. A class record and a new struct record list them |
| the interface slot of `IR_CALL` | `C-16`, `B-10` | `c` names the interface and `field` the slot, as for a class table, so the whole-program pass devirtualises it |
| `ir_shape` | `J-1` | the global of a shape and the type it describes. The whole-program pass reads them to add the types below |

Module variables use mutable globals, and format values use the two-word
function value with `IR_CALL_CONTEXT`. Neither needs an IR change.

## Order of work

Each step is one coder in one worktree. It removes the tests of what it
drops, changes the tests of what it changes and ends with the host suite
and both sanitizer suites green. The driver merges one step at a time and
runs the suite after each merge. `tests/CMakeLists.txt`,
`docs/notes/source-tree.md`, `tests/diagnostics-open.txt` and `rt_abi.h`
take a line from nearly every step, so the merge resolves them by hand.

### Wave 1, cuts with few shared files, in parallel

| Step | Work | Main files |
|---|---|---|
| A1 | plugins, injection, interface versions, the runtime configuration hooks | driver, `whole_tables.c`, `linker.c`, `llvm_emit.c`, `antl_read_ir.c` |
| A2 | hooks, tracing, reflection, `--no-reflect` | `lower_hook.c`, `lower_class.c`, `lower_desc.c`, `sema_class.c` |
| A3 | simd, `f16`, flags, saturation, `mul_high`, `<<%` and their IR | `sema_simd.c`, `lower_simd.c`, `ir.*`, `llvm_emit_function.c`, `layout.c`, `abi.c` |
| A4 | the checks `use-after-free`, `uninitialized-read`, `index-out-of-range`, `exponential-pattern` and `unchecked` | `sema_free.c`, `sema_uninit.c`, `sema_index.c`, `pattern.c`, `parser_clause.c` |
| A5 | doc warnings of `anti check`, `//#`, `fixtures` | `sema_doc.c`, `parser.c` |

### Wave 2, cuts in the checker, in parallel after wave 1

| Step | Work | Depends on |
|---|---|---|
| A6 | `synchronized`, `concurrent`, `sync`, Mutex syntax, atomic locals, lock order | A4 |
| A7 | `chan`, `select`, `parallel`, `dispatch`, `join`. `worker fn` stays | A6 for `lower_sync.c` |
| A8 | variants and nested types | A2 |
| A9 | `?.`, `catch none`, `catch` on a `?*T`, `here`, `do while`, `fallthrough`, `undo`, `try` blocks, `x in lo..hi` | none |

### Wave 3, the value model, one after another

| Step | Work | Depends on |
|---|---|---|
| A10 | `snapshot fn`, `own fn`, `keep own`, `lent`, `transient`, `Shared` | A7 |
| A11 | moves, `own` parameters and locals, `dup`, `take`, `destroy`, `=` into an `own` field that deletes. `sema_value.c` shrinks to `M-8` and `M-9` | A10 |
| A12 | `alloc(T, n)`, `free` and allocator arguments give way to `alloc [n]T`, arrays of class values in place | A11 |

### Wave 4, changes and new rules

| Step | Work | Depends on | Parallel with |
|---|---|---|---|
| B1 | type names of `anti.lang`, `anti.c` types, the lexical rules | wave 1 | B2, B3, B4 |
| B2 | module variables, then the removal of static fields and singletons | A9 | B1, B3, B4 |
| B3 | two visibility levels, `final`, `use`, `constraint`, `type`, `N: int`, type parameters of class functions | A8 | B1, B2, B4 |
| B4 | struct field defaults, functions in struct and enum bodies, operator hooks to the twelve names of `C-20`, `T-17` on plain data | A8 | B1, B2, B3 |
| B5 | interfaces as two-word pointers in one module: types, checker, conversion, call, `delete`, `==`, tables | A2, B4 | B8 |
| B6 | interfaces across library files and generic copies, devirtualisation, removal of sub-objects and thunks | B5 | B8, B9 |
| B7 | `as?` through the type id, removal of `is` and the checked `as` | B6 | B9 |
| B8 | the `keep` check on `escaping-local` for functions and classes | A11 | B5, B6 |
| B9 | `G-7` in place, class type arguments | A12 | B6, B7 |
| B10 | `keep` marks of interface functions, `G-2` to `G-5` with the new interfaces | B6, B8 | B11 |
| B11 | `Format`, `Sink`, `Text` and `Object.to_text`, once the library has `Sink`, `Text` and `Builder` | B6, library | B10, B12 |
| B12 | the sendable check and the worker rules, once `anti.thread` exists | A7, library | B11 |
| B13 | `C-9` making forms, `E-3`, `R-1`, the warnings and options of `B-5` and `TOOL-12` | B7 | B12 |
| B14 | shapes and the refusal of `J-4`, once `anti.json` exists | B6, B7, B9, library | none |

A rewrite of `lower_desc.c` belongs to B6 and B14: the tables to B6, the
shapes to B14.

## Questions for Eddie

- The plan reverses the anatomy's recommendation of a new checker, by the
  three facts at the top. Is cutting in place the path.
- The plan deletes the code of later-list features, simd and variants
  among them, rather than keeping it dormant. Git keeps it for the day the
  later list reaches them.
- `TOOL-12` lists the options of antic. `anti` also passes options it
  lists nowhere: `--linker`, `--opt`, `--llc`, `--llvm-ar`, `--dependency`,
  `--license` and `--keep-llvm`. Do they stay as internal options.
