# The source tree

This note lists every file of the root, `src/`, `tests/unit/`, `tools/` and
`tests/runners/`, every file and `.cmake` script of `tests/` and every
directory of `tests/`, one row each, with the purpose its code shows. The
test `source_tree` refuses a file without a row, a path with two rows and a
row of a path that is gone. A commit that adds, moves or removes a file
changes its row in the same commit.

The choices that split a part of antic into its files stand under "Files of
the parser" and the sections after it in `docs/decisions.md`. The third
audit wrote the first form of these sentences, under "The sentence of each
file" of `docs/audit/summary.md`, beside what each header said at the time.

## The root

The files that the top level holds by "Repository layout" in `CLAUDE.md`.

| File | Purpose |
|---|---|
| `.editorconfig` | The whitespace, the line ends and the indent of every file for an editor. |
| `.gitattributes` | Checks every file out with line feeds, since a test compares the bytes of an output with its expected file. |
| `.gitignore` | Keeps `build/`, the private keys and the files a build or an editor writes out of git. |
| `CHANGELOG.md` | One entry per released version, the newest first, which the release script reads. |
| `CLAUDE.md` | The handover of the repository: the order of authority, the rules, the build, the layout, the tests and the state. |
| `CMakeLists.txt` | Builds antic, `anti`, the runtime of every target and level and the standard library, and lays out the runtime archive with its `bin/`. |
| `CMakePresets.json` | The five build trees `host`, `release`, `asan`, `ubsan` and `coverage`, with the test presets of each. |
| `LICENSE` | The MIT licence of the compiler and the tools. |
| `README.md` | What Anti is, how to install it and how to build this tree. |
| `c` | The link `./c` to `tools/compile.sh`. |
| `r` | The link `./r` to `tools/release.sh`. |

## The compiler, `src/antic/`

antic reads Anti sources and library files and writes LLVM IR text. opt
and llc of the pinned release turn it into objects, which lld links. A `.h` file whose row says "The interface of" declares what the `.c`
file of its name defines.

### The front end

The lexer, the parser, the syntax tree, the checked types and the checker.

| File | Purpose |
|---|---|
| `src/antic/ast.h` | The syntax tree of one module, the fields the checker adds to it, and the entry points of the dump and the walk. |
| `src/antic/ast_dump.c` | Writes the tree, untyped or with the checked types, one node per line for `--dump-ast` and `--dump-types`. |
| `src/antic/ast_walk.c` | The one walk over a body that every analysis searching a whole body or expression for a kind of node uses. |
| `src/antic/diagnostic.c` | Appends a formatted error, warning or safety check to a growable list. |
| `src/antic/diagnostic.h` | The record of one diagnostic with its stable name, and the list of one compilation. |
| `src/antic/lexer.c` | Splits a validated UTF-8 source into tokens under caps on size, nesting and errors, decodes literals and doc comments, and lexes each `{expr}` with a nested lexer. |
| `src/antic/lexer.h` | The token kinds, the token and format-piece records, the entry points of the lexer, its three caps and the depth limit of the parser. |
| `src/antic/modpath.c` | Derives a module path and a root-relative file name from a source path, and reads the segments of a module path. |
| `src/antic/modpath.h` | The interface of `modpath.c`. |
| `src/antic/parser.c` | The helpers every parser file shares, and `parser_parse`, which reads the lines at module level. |
| `src/antic/parser.h` | The one entry point of the parser. |
| `src/antic/parser_clause.c` | Reads `allow` and records the source it covers. |
| `src/antic/parser_decl.c` | The parts of a signature and of a body: marks, parameters, result, `may fail`, type parameters, members and the refusal of a type in a body. |
| `src/antic/parser_expr.c` | Expressions, from the primary forms through postfix, unary, casts and precedence climbing, with `f"..."` and anonymous functions. |
| `src/antic/parser_item.c` | The items of a module, a class with its body and the header clauses. |
| `src/antic/parser_parser.h` | The state of the parser and the functions its files share, each under the file that defines it. |
| `src/antic/parser_stmt.c` | Statements and blocks, the handlers of `catch` included. |
| `src/antic/parser_type.c` | Types, and the scan that tells type arguments after `<` from a comparison. |
| `src/antic/pattern.c` | Checks a pattern literal: compiles it through the PCRE2 wrapper of the runtime. |
| `src/antic/pattern.h` | The interface of `pattern.c`. |
| `src/antic/sema.c` | The shared helpers of the checker, the resolution of types and signatures, the passes over the function bodies and over what crosses to C, and `sema_check`, which runs every pass in order. |
| `src/antic/sema.h` | The interface of the checker to the driver, lowering and the header: symbols, constants, the interface of a module, `sema_check` and the queries of the later passes. |
| `src/antic/sema_call.c` | Checks calls and members: fields and their visibility, the functions of a class, `construct`, errors and their handlers. |
| `src/antic/sema_chain.c` | Takes a chain of declarations that name each other apart and resolves them leaves first. |
| `src/antic/sema_checker.h` | The state of the checker and the functions its files share, each under the file that defines it. |
| `src/antic/sema_class.c` | Checks the class model of every type with fields once the module is declared, with the fields a `construct` sets, and gives lowering and the C header the primary table. |
| `src/antic/sema_changes.c` | Finds the ways a part of a function gives a name another value, for the narrowing after a check for `none`. |
| `src/antic/sema_closure.c` | Checks an anonymous function as a function of its own, with its type from the target and what it captures. Refuses a literal outside an argument, and a function parameter that is neither called nor passed on. |
| `src/antic/sema_const.c` | Evaluates constant expressions and gives each constant symbol its value once, in dependency order. |
| `src/antic/sema_copies.c` | The compiled copies: clones the checked tree of a generic per use, rechecks the open nodes, and rewrites the calls that name the copies. |
| `src/antic/sema_declare.c` | Every pass that declares the items of a module, with the checks of `link`. |
| `src/antic/sema_escape.c` | The safety check `escaping-local`: a walk of a checked body that follows each reference to a local and each parameter without `keep`, and refuses one that is stored where it would outlive the call. |
| `src/antic/sema_export.c` | The checks of what crosses to C, export items and the pointers of an `extern fn`, and the interface of a checked module. |
| `src/antic/sema_expr.c` | Checks expressions and the conversions a value makes where it stands, and dispatches over the kinds of expression. |
| `src/antic/sema_facts.c` | What every run of a body does with its parameters: where its result holds one, and which part of one it stores past the call. For a `next` it is what each element holds. A library file carries it. The same walk finds the references to a local that a caller loses by it, and `sema_escape.c` reports them. |
| `src/antic/sema_json.c` | The types that `json.write` and `json.read` refuse. |
| `src/antic/sema_place.c` | How each generic uses its type parameters, in place or by copy, by `G-7`. |
| `src/antic/sema_generic.c` | The generics of the checker: type parameters, constraints, the copies of generic types, substitution and inference, and the strip of generics before the later passes. |
| `src/antic/sema_hash.c` | The checker's part of hashing and of the default `==`. |
| `src/antic/sema_operator.c` | Checks the binary operators and `??` through the operator table, and finds the `operator fn` functions and language hooks of a type. |
| `src/antic/sema_pattern.c` | The check of a pattern literal, the names `Regex` and `Match`, and the call of `group` by a name. |
| `src/antic/sema_stmt.c` | Checks statements and function bodies, and walks the functions a worker reaches. |
| `src/antic/sema_thread.c` | The atomic operations. |
| `src/antic/sema_value.c` | The value rules: which class value needs a teardown, and the refusal of a class value where `=`, `let`, a literal, a call or a type would copy one. |
| `src/antic/types.c` | Builds and interns the checked types of a compilation, answers the predicates on them, declares the types of `anti.lang` the compiler knows, names types and measures how deep values nest. |
| `src/antic/types.h` | The interface of `types.c`, with the names of the library modules the compiler knows. |
| `src/antic/warnings.c` | The one table of warning and safety-check names, the application of `allow`, and the promotion of warnings to errors. |
| `src/antic/warnings.h` | The interface of `warnings.c`. |

### The middle

The IR, lowering from the checked tree into it, the optimizer, the layout
and the pass over the whole program.

| File | Purpose |
|---|---|
| `src/antic/arith.c` | The arithmetic on constants of n bits that the checker, the optimizer and the layout share. |
| `src/antic/arith.h` | The interface of `arith.c`. |
| `src/antic/ir.c` | The construction of a module of the IR, its tables, and the appenders of instructions. |
| `src/antic/ir.h` | The typed three-address IR: its types, instructions, functions, globals and class records, and the builders that append to it. |
| `src/antic/ir_fold.c` | The one rule that folds an integer operation on constants, and the three cases that have no value. |
| `src/antic/ir_fold.h` | The interface of `ir_fold.c`. |
| `src/antic/ir_print.c` | The text form of a module of the IR, which `--dump-ir`, `--dump-opt` and the tests read. |
| `src/antic/ir_verify.c` | The check of the structural and type rules of a module, with definite assignment, the facts and the class records. |
| `src/antic/layout.c` | The layout of the aggregates of the IR for one target and the folding of its symbolic values, with the units of bitfields, the resolution of a function and the bytes of a constant global. |
| `src/antic/layout.h` | The interface of `layout.c`. |
| `src/antic/lower.c` | The helpers every file of lowering uses, the declarations of C and runtime functions, and `lower_module`. |
| `src/antic/lower.h` | The entry of lowering, a checked module into a module of the IR, and its options. |
| `src/antic/lower_check.c` | The text of a failed check, the checks of the integer operators and the check of an index against its length. |
| `src/antic/lower_class.c` | The functions written for a class: its init, the `construct` for C and the tables of a new object. |
| `src/antic/lower_desc.c` | The descriptors, field and function records, tables and class records of classes, structs, tuples, arrays and `?T`. |
| `src/antic/lower_eq.c` | The default `==` of a value. |
| `src/antic/lower_error.c` | The error channel: a handled call, its handler and `fail`. |
| `src/antic/lower_expr.c` | Expressions: a literal built in place, the operators, the conversions with their checks, and calls with their targets. |
| `src/antic/lower_function.c` | A function body with its parameters and lock, an anonymous function, and a closure with its context. |
| `src/antic/lower_hash.c` | The default hash of a value and the `hash` of a class. |
| `src/antic/lower_interface.c` | A pointer to an interface: its conversion, its tables and the parts of a call through it. |
| `src/antic/lower_lowerer.h` | The state of lowering and the functions its files share, each under the file that defines it. |
| `src/antic/lower_shape.c` | The shapes of the types for `anti.json`. |
| `src/antic/lower_owning.c` | The one teardown and clear of a value, the teardown of a class, and the preparation of a new object. |
| `src/antic/lower_pattern.c` | Pattern literals and the constructor that compiles them. |
| `src/antic/lower_place.c` | Places and addresses, the type an access reads memory as, constant data and `here`. |
| `src/antic/lower_stmt.c` | Statements, loops, `switch`, the exit actions of a block and the slots of a function. |
| `src/antic/memcheck.c` | The checks of AddressSanitizer that `--memory-checks` puts before every load, store and copy, their declarations and their insertion. |
| `src/antic/memcheck.h` | The interface of `memcheck.c`. |
| `src/antic/optimize.c` | The passes over one function, and the removal of what the entry cannot reach. |
| `src/antic/optimize.h` | The optimizer of the IR over a program, a module or one function, and the drop of the failure arms. |
| `src/antic/reach.c` | What the entries of a program reach, by one rule, and the walk that computes it. |
| `src/antic/reach.h` | The interface of `reach.c`. |
| `src/antic/rt_abi.c` | The tables behind `rt_abi.h`: the functions of the runtime that generated code calls and the records it writes. |
| `src/antic/rt_abi.h` | The contract with the runtime: the functions generated code calls and the records it writes. |
| `src/antic/rt_memory.c` | The end of a run whose memory ran out in `src/rt/regex.c` or `src/anti/toml.c`, for antic and anti. |
| `src/antic/whole.c` | The class model, devirtualisation, the merge of copies, the table facts and `whole_program`, which runs the passes. |
| `src/antic/whole.h` | The passes over the IR of the whole program and the class model they share. |
| `src/antic/whole_parts.h` | What the two files of the pass over the whole program share, each under the file that defines it. |
| `src/antic/whole_shapes.c` | The types that a text of `anti.json` may name. |
| `src/antic/whole_tables.c` | The default of the backtraces, which the runtime reads. |

### The back end and the driver

The LLVM text, the runs of opt and llc, the links, the targets, the C header
and the driver that runs a compilation.

| File | Purpose |
|---|---|
| `src/antic/abi.c` | The classification of the parameters and the result of a function for the C convention of a target. |
| `src/antic/abi.h` | The interface of `abi.c`. |
| `src/antic/antic.c` | The walks over a source and a library file that `anti` asks for through `antic.h`. |
| `src/antic/antic.h` | What the `anti` tool may use of antic. |
| `src/antic/applesdk.c` | The newest SDK of the Command Line Tools that ld64.lld reads. |
| `src/antic/applesdk.h` | The interface of `applesdk.c`. |
| `src/antic/attributes.h` | The format attribute of antic, so that clang checks the arguments of every function that formats like printf. |
| `src/antic/cpu.c` | The table of the processor levels, their features, their clang arch and the default of each target. |
| `src/antic/cpu.h` | The interface of `cpu.c`. |
| `src/antic/docpage.c` | The records of the page of `anti doc`, built from the interface or the syntax tree of a module. |
| `src/antic/driver.c` | The files of a compilation and the run of it through the front end, lowering, the passes and the back end, ending with the text, the library file or the header. |
| `src/antic/driver.h` | The options and the entry points of the driver, which `anti` compiles through. |
| `src/antic/driver_library.c` | A library for C: the archive with its package header, or the shared library with its exports. |
| `src/antic/driver_link.c` | The link of a program: its facts, inputs, Windows paths and native libraries. |
| `src/antic/driver_parts.h` | What the files of the driver share, each under the file that defines it. |
| `src/antic/driver_search.c` | The library files of a compilation, found under the roots and loaded in dependency order, with the link lines they carry. |
| `src/antic/header.c` | The C header of a library for C, written from the interfaces of the module and its libraries. |
| `src/antic/header.h` | The interface of `header.c`. |
| `src/antic/linker.c` | The command lines of lld, the platform linkers and llvm-ar for a program, a shared library, an archive and a relocatable object of each target. |
| `src/antic/linker.h` | The interface of `linker.c`. |
| `src/antic/llvm_debug.c` | The debug metadata of the LLVM text: the compile unit, the files, the subprograms and the locations, and the spans the build id leaves out. |
| `src/antic/llvm_debug.h` | The interface of `llvm_debug.c`. |
| `src/antic/llvm_emit.c` | The module of LLVM IR text: the names of the symbols, the globals, the declarations, the metadata, the roots and the constructors, with the small texts of a package header and a notice. |
| `src/antic/llvm_emit.h` | The interface of the translation of a laid-out module of the IR into LLVM IR text, which `llvm_emit.c` and its three files beside it define. |
| `src/antic/llvm_emit_call.c` | The C convention of the LLVM text: the classification, the parameters and the prologue of a function, the arguments and the result of a call, the atomic calls, the signature and the linkage. |
| `src/antic/llvm_emit_facts.c` | The facts for opt: the ranges of the loads, the `!tbaa` tree, the facts of the tables, the weights of a cold branch and the functions whose frame a stack trace keeps. |
| `src/antic/llvm_emit_function.c` | The text of a function: the operands and constants, the scalar and memory operations, the overflow of the arithmetic, each instruction and the definition. |
| `src/antic/llvm_emit_nan.c` | One NaN on every target: the slots no view reaches, the floats that need no canonical NaN, the functions code outside Anti calls and the select of the canonical NaN. |
| `src/antic/llvm_emit_parts.h` | What the files of the LLVM text share, `struct emitter` and the functions of more than one file, each under the file that defines it. |
| `src/antic/llvm_run.c` | The runs of opt and llc on the text, with the options of each mode. |
| `src/antic/llvm_run.h` | The interface of `llvm_run.c`. |
| `src/antic/llvm_target.c` | The triple, the data layout, the relocation model and the processor attributes the text carries per target and level. |
| `src/antic/llvm_target.h` | The interface of `llvm_target.c`. |
| `src/antic/main.c` | The command line of antic and the run it asks the driver for, on a thread with a stack of its own. |
| `src/antic/notice.c` | The licence notice of a set of packages, and the identifier of a component of the runtime archive. |
| `src/antic/notice.h` | The interface of `notice.c`. |
| `src/antic/platform.c` | The platform layer of antic and `anti`: files, environment, arguments, paths, processes and the work thread, once per host. |
| `src/antic/platform.h` | The interface of `platform.c`. |
| `src/antic/target.c` | The table of the six targets, their names and the symbols of functions and of C names per object format. |
| `src/antic/target.h` | The interface of `target.c`. |
| `src/antic/userdirs.c` | The directories of a user-local install on each platform, and the runtime archive of the machine. |
| `src/antic/userdirs.h` | The interface of `userdirs.c`. |

### The library file and the leaf code

The library file, and the code that every part of antic and `anti` uses.

| File | Purpose |
|---|---|
| `src/antic/alloc.c` | The checked allocation of antic, which ends the run on a failure or an overflow. |
| `src/antic/alloc.h` | The interface of `alloc.c`. |
| `src/antic/antl.c` | The magic, the checks of the enums the tables store, two shared helpers and the top of the reader, `antl_header` and `antl_read`. |
| `src/antic/antl.h` | The public face of the library file: its version, the depth limit of a tree and the five entry points. |
| `src/antic/antl_digest.c` | The digest of a generic: the bytes, the names of the types and the definitions of the types it names. |
| `src/antic/antl_io.c` | The primitives that write and read an integer, a count, a name and a C string, each with its check. |
| `src/antic/antl_io.h` | The inside of the library file: the writer, the reader and the functions its files share, each under the file that defines it. |
| `src/antic/antl_read.c` | The reader of the type table, the constants and the items, with the checks of each record. |
| `src/antic/antl_read_ir.c` | The reader of the IR, which moves each record to the indices of the program and merges the copies it has. |
| `src/antic/antl_tree.c` | The section of the generics, written, collected and read by one walker per kind of record. |
| `src/antic/antl_verify.c` | The rules of a tree the reader built, with the type of an IR constant. |
| `src/antic/antl_verify_types.c` | The rules of the types in a tree the reader built, and of the items of an aggregate constant of the IR. |
| `src/antic/antl_write.c` | The writer of the header, the type table, the constants, the items and the IR. |
| `src/antic/arena.c` | Memory handed out from blocks and freed all at once. |
| `src/antic/arena.h` | The interface of `arena.c`. |
| `src/antic/ptrset.c` | A set of pointers, a map from a pointer to a pointer and one to an index, over one table. |
| `src/antic/ptrset.h` | The interface of `ptrset.c`. |
| `src/antic/shared.h` | The names and the records that more than one part of antic shares, and `anti` through `antic.h`: the suffixes of its files, the layout of the runtime archive, the linker, the mode of LTO, the package record and the paths of the modules the compiler names. |
| `src/antic/say.c` | The one writer per tool of a message about a file, a tool or an option, with the name of the tool before it. |
| `src/antic/say.h` | The interface of `say.c`. |
| `src/antic/sha256.c` | The SHA-256 digest of a file, by the hash of the runtime. |
| `src/antic/sha256.h` | The interface of `sha256.c`. |
| `src/antic/text.c` | A byte buffer that grows and stays NUL-terminated, and the formatting of a message into a fixed buffer. |
| `src/antic/text.h` | The interface of `text.c`. |

## The `anti` tool, `src/anti/`

One file per command, and the code the commands share. Every file but
`main.c` is the static library `anti_core`, which the unit tests link.

| File | Purpose |
|---|---|
| `src/anti/bind.c` | `anti bind`. |
| `src/anti/bind.h` | The interface of `bind.c`. |
| `src/anti/bindapi.c` | The reader of an API description into the model. |
| `src/anti/bindclang.c` | The run of clang on a header, and the reader of its AST and its preprocessed text into the model. |
| `src/anti/bindexpr.c` | The evaluator of a constant expression of C, and the constant it adds to the model. |
| `src/anti/bindexpr.h` | The interface of `bindexpr.c`. |
| `src/anti/bindmodel.c` | The model of a binding, with its memory, its warnings, the keyword test and the tables of what a bundled library links. |
| `src/anti/bindmodel.h` | The model of a binding, and the functions the files of `anti bind` give each other. |
| `src/anti/bindtype.c` | The fixed C types and the parser of a C type spelling. |
| `src/anti/bindwrite.c` | The choice of what a module holds, and the writer of the module and the shim. |
| `src/anti/build.c` | `anti build` and `anti run`: a manifest into the files of `build/` and the deliverable of `dist/`. |
| `src/anti/build.h` | The interface of `build.c`. |
| `src/anti/cache.c` | The keys of the files that `anti build` and `anti test` keep in the build directory of a mode between runs. |
| `src/anti/cache.h` | The interface of `cache.c`. |
| `src/anti/ccode.c` | The C code of a project: the run of its compiler for each source of `[c]`, the key of each object and the objects that the project brings. |
| `src/anti/ccode.h` | The interface of `ccode.c`. |
| `src/anti/check.c` | `anti check`, the front end and the formatting, which write no artifact of a program. |
| `src/anti/check.h` | The interface of `check.c`. |
| `src/anti/cursor.c` | The cursor over one line of text from another machine. |
| `src/anti/cursor.h` | The interface of `cursor.c`. |
| `src/anti/deps.c` | The dependency graph of a project: the lock file, the index, the walk and the comparison of versions. |
| `src/anti/deps.h` | The interface of `deps.c`. |
| `src/anti/doc.c` | `anti doc`, the pages of HTML and Markdown from the records antic fills. |
| `src/anti/doc.h` | The interface of `doc.c`. |
| `src/anti/files.c` | The allocation helpers and the file helpers of the tool. |
| `src/anti/files.h` | The interface of `files.c`. |
| `src/anti/fmt.c` | `anti fmt`, the canonical form of a source and the run over the files. |
| `src/anti/fmt.h` | The interface of `fmt.c`. |
| `src/anti/jsontree.c` | A tree of a JSON document in a memory pool, built over the scanner of the runtime. |
| `src/anti/jsontree.h` | The interface of `jsontree.c`. |
| `src/anti/licensing.c` | `anti license` over the runtime archive, a project and a static archive, with the reader of an `ar` archive. |
| `src/anti/licensing.h` | The interface of `licensing.c`. |
| `src/anti/inputs.c` | The files a key names, looked at again after the compile that read them. |
| `src/anti/inputs.h` | The interface of `inputs.c`. |
| `src/anti/linked.c` | The link of a program in a directory of the process, and the move of its files to their places. |
| `src/anti/linked.h` | The interface of `linked.c`. |
| `src/anti/main.c` | The command line of `anti`, its usage text and one function per command. |
| `src/anti/manifest.c` | The reader of `anti.toml`, and the grammar of a name, a version and a digest. |
| `src/anti/manifest.h` | The interface of `manifest.c`. |
| `src/anti/memreport.c` | The run of a program with the memory checks whose report names its frames through Anti's symbolizer. |
| `src/anti/memreport.h` | The interface of `memreport.c`. |
| `src/anti/platform.c` | The calls that differ by host and that antic does not make. |
| `src/anti/platform.h` | The interface of `platform.c`. |
| `src/anti/project.c` | `anti new`, a project of the default layout. |
| `src/anti/project.h` | The interface of `project.c`. |
| `src/anti/repo.c` | The fetch from a repository into the cache of the user. |
| `src/anti/repo.h` | The interface of `repo.c`. |
| `src/anti/sdk.c` | `anti sdk export` and `import`: the stubs of Apple's SDK into a bundle and out of one. |
| `src/anti/sdk.h` | The interface of `sdk.c`. |
| `src/anti/symmap.c` | The text map of a symbols archive, written with the readers of `src/rt/symbols.c`, and the build id of a program. |
| `src/anti/symmap.h` | The interface of `symmap.c`. |
| `src/anti/syms.c` | `anti symbols inventory`, `check` and `resolve`. |
| `src/anti/syms.h` | The interface of `syms.c`. |
| `src/anti/test.c` | `anti test`, the runner of the `tests` block of each module. |
| `src/anti/test.h` | The interface of `test.c`. |
| `src/anti/toml.c` | One pass over a subset of TOML that gives a flat list of dotted keys. |
| `src/anti/toml.h` | A read of the TOML subset every TOML file of Anti needs. |
| `src/anti/units.c` | The modules of a run in the order of their imports, the options every compile starts from, the reader of a library header and the links of the library files. |
| `src/anti/units.h` | The interface of `units.c`. |
| `src/anti/zip.c` | The writer and the reader of a zip archive, with a decoder of deflate. |
| `src/anti/zip.h` | The interface of `zip.c`. |

## The runtime, `src/rt/`

anti_rt, the runtime every program links. A header that antic or `anti`
reads as well says so in its row.

| File | Purpose |
|---|---|
| `src/rt/LICENSE` | The 0BSD text of the runtime, which the build copies to `licenses/anti_rt.txt` of the runtime archive. |
| `src/rt/assert.c` | The failure routine: one line to standard error, then exit, abort or return, the line of a trap and the name of the running test. |
| `src/rt/atomic.c` | The atomic operations at a width that comes with the address, by the builtins of the compiler. |
| `src/rt/atomic.h` | The calls of `atomic.c`. |
| `src/rt/backtrace.c` | Whether `fail` captures frames, alone so a program that never fails links no default. |
| `src/rt/check.c` | The traps of the checks that antic writes: a value out of range, an assertion, an object without a table, an abstract function without a body and a collection changed during a walk. |
| `src/rt/conf.c` | The three options under `--anti.` that the runtime takes from the command line. |
| `src/rt/conf.h` | The call that takes an option, and the count of `--anti.threads`. |
| `src/rt/cpu.c` | The table of processor levels, and the check of the machine against the level of the runtime. |
| `src/rt/cpu_level.h` | The processor levels, shared by antic and the runtime. |
| `src/rt/digest.c` | SHA-256 for antic and `anti`. |
| `src/rt/digest.h` | The calls of `digest.c`, in pieces and over a stream. |
| `src/rt/errno.c` | The value of `errno` for an `extern fn`. |
| `src/rt/fail.h` | The failure routines: the one form of every failure the runtime reports, and the failed assertions and checks of a program. |
| `src/rt/fault.c` | The seam of fault injection, which the copies of `tools/faults.cmake` alone compile: the count of each kind of call and the error that `ANTI_FAULT` names. |
| `src/rt/fault.h` | The seam through which a call of the system goes in the runtime, `anti` and antic, and the macros that compile to the call itself without `ANTI_FAULTS`. |
| `src/rt/fs.c` | The C side of `anti.fs`: open, size, read whole, list, remove, rename, and make and remove a directory. |
| `src/rt/grow.h` | The one growth rule of a block of the C library. |
| `src/rt/handle.c` | The table of the handles of the library: open, read, take, the end of the program at a stale handle and the close at exit. |
| `src/rt/handle.h` | The calls of `handle.c`, behind `Handle` and `HandleKind` of `anti.lang`. |
| `src/rt/hash.c` | The hash of bytes and the seed of the hashing collections. |
| `src/rt/hash.h` | The constants and the last step of a hash, shared with antic. |
| `src/rt/init.c` | The start flag of the runtime and the option of the backtrace. |
| `src/rt/io.c` | The write and the exit of `anti.io` through the C streams, the reading of the standard input, and the two stream objects. |
| `src/rt/json.c` | A scanner of JSON text at the level of tokens, which builds nothing. |
| `src/rt/json.h` | A scanner of JSON text at the level of tokens and positions. |
| `src/rt/json_read.c` | The reader of `anti.json` over the shapes of a program. |
| `src/rt/json_write.c` | The writer of `anti.json` over the shapes of a program. |
| `src/rt/leaks.c` | The leak check at exit of a program of `--memory-checks`, which ends it with status 1 after a report. |
| `src/rt/libm.c` | The exact functions of `anti.math`, one instruction where the level has it and the libm of musl where it does not. |
| `src/rt/libm.h` | The exact functions of `anti.math` and the four roundings of musl that they call. |
| `src/rt/license.c` | The licence text and the runtime version, read from the notice of the program. |
| `src/rt/license.h` | The markers of the notice and its build id line, shared with antic and `anti`. |
| `src/rt/license_stub.c` | The empty licence text and version of a static library. |
| `src/rt/lock.c` | The locks and the lock orders of a dev build. |
| `src/rt/lock.h` | The calls of `lock.c`, which `thread.Locked<T>` will make. |
| `src/rt/mem.c` | The aligned memory of `alloc [n]T`, the out-of-memory end. |
| `src/rt/object.c` | The C behind `anti.lang.Object`: the functions of the root, the walk that writes JSON and text, and `delete`. |
| `src/rt/object.h` | The layout of descriptors, field records and tables, and the calls of `object.c`. |
| `src/rt/patterns.c` | The run-time side of `anti.regex`: literals, searches, groups and replace. |
| `src/rt/platform.h` | What the runtime asks of the system, apart from the clocks, the error texts and the kept block. |
| `src/rt/platform_entry.c` | The entry point of a Windows program, in an object only the link of a program pulls in. |
| `src/rt/platform_posix.c` | The platform layer on macOS and Linux. |
| `src/rt/platform_stdio.c` | The printf and scanf families and `atexit` of a Windows target, weak and never bitcode. |
| `src/rt/platform_windows.c` | The platform layer on Windows, and the static part of the C runtime. |
| `src/rt/process.c` | The arguments of the program and the directory of its executable, for `anti.os`. |
| `src/rt/raylib_core.c` | `rcore.c` of raylib as released, with the function that takes the flags of a closed window away, which `src/native/raylib.cmake` compiles for libraylib. |
| `src/rt/regex.c` | The compile of a pattern with PCRE2, the words of a refusal and the pieces of a template. |
| `src/rt/regex.h` | What `regex.c` and `patterns.c` share with antic: the compile, the refusal, the template pieces, the literals and the layouts of `Match` and `Matches`. |
| `src/rt/rt.h` | The start of the runtime in `init.c`, and the option of the backtrace. |
| `src/rt/shape.h` | The shapes that the compiler writes for `anti.json`, the writer and the reader. |
| `src/rt/start.c` | The C `main`: the processor check, init, the arguments, the option pass, the program and its status. |
| `src/rt/std.h` | The C functions behind `anti.io`, `anti.text`, `anti.license` and `anti.fs`, with `struct anti_text` and the value of `errno`. |
| `src/rt/str.h` | The layout of a `str` as a function of the runtime takes and gives it: the bytes and their count. |
| `src/rt/symbols.c` | Bounds-checked readers of ELF and Mach-O symbol tables, the debug map and DWARF line tables. |
| `src/rt/symbols.h` | The calls of `symbols.c`. |
| `src/rt/sync.c` | The channels of the runtime, for `thread.Channel<T>`. |
| `src/rt/sync.h` | The functions of a channel. |
| `src/rt/table.c` | The traps of an object whose table is not set, in `delete` and in a teardown, and of a call that reaches an abstract function. |
| `src/rt/text.c` | The C behind `anti.text`: text helpers, the buffer of a Builder, floats to text and text to floats. |
| `src/rt/threads.c` | The worker pool of the runtime, for `thread.parallel` and `thread.start`. |
| `src/rt/threads.h` | The functions of the pool. |
| `src/rt/trace.c` | The module and the build id of a frame, the text of a trace and the choice of a symbol reader. |
| `src/rt/trap.c` | The one trap of a failed check, of a program or of the runtime, with its frames in a dev build. |
| `src/rt/trace.h` | The layouts and the calls behind `anti.lang.StackTrace`. |
| `src/rt/utf.c` | UTF-8 and UTF-16 conversion and the split of a Windows command line. |
| `src/rt/utf.h` | The calls of `utf.c`. |

## The standard library, `src/std/`

The modules of the standard library, in Anti. The header of a module is its
`//!` comment.

| File | Purpose |
|---|---|
| `src/std/LICENSE` | The 0BSD text of the library. |
| `src/std/anti/args.anti` | A command line declared once, parsed and read by name. |
| `src/std/anti/audio.anti` | Sounds and music over raylib: the device, the tones, the files, the update of the music and the record of the plays under `anti test`. |
| `src/std/anti/collection.anti` | `List<T>`, `Map<K, V>` and `Set<T>`, whose set stands on the table of the map, their walks, and the stable `sort` and `sort_by` over a slice. |
| `src/std/anti/fs.anti` | Files by handle and by whole file. |
| `src/std/anti/graphics.anti` | Drawing in a window over raylib in units of a square: the window, the canvas, the textures, the sprites with the transparent index of a palette, the images that a program paints, the fonts and the record of a frame under `anti test`. |
| `src/std/anti/io.anti` | Console output, the standard streams as sinks, the reading of the standard input and the exit of a program. |
| `src/std/anti/json.anti` | `json.write` and `json.read`, with the `Writer` and the `Reader` of a form of its own. |
| `src/std/anti/lang.anti` | The root that imports nothing: the types the compiler knows by name, `Sink` and `Format` with what writes each value, `Error` with its text, the trace of a stack and the hash seed. |
| `src/std/anti/license.anti` | The licence notice of the program. |
| `src/std/anti/math.anti` | The functions of the C library, the scalar helpers of raymath and five constants, generic over `Float`. |
| `src/std/anti/mem.anti` | `Arena`, whose copies of texts and slices go together, and `slice`. |
| `src/std/anti/os.anti` | Signals, and the three per-user directories of the platform. |
| `src/std/anti/random.anti` | The generator `Random`. |
| `src/std/anti/regex.anti` | `Regex`, `Match`, `Matches`, `compile` and `BadPattern`. |
| `src/std/anti/text.anti` | `Builder`, a sink that keeps the bytes, `format`, and the functions that copy, view, search, split and read a `str`. |
| `src/std/anti/thread.anti` | `parallel`, `start` and `Job`, and `Atomic`, `Locked` and `Channel`. |
| `src/std/anti/time.anti` | `Duration` and the two clocks. |

## The recipes of the native libraries, `src/native/`

The recipes that build the third-party C libraries of the runtime archive.
The sources are downloaded under `build/deps/` and never tracked.

| File | Purpose |
|---|---|
| `src/native/CMakeLists.txt` | Builds the third-party libraries of the runtime archive for every target from the pinned sources with the pinned clang, one recipe after another. |
| `src/native/get-source.cmake` | `antic_get_source`, the fetch of a pinned source of the runtime archive, checked against the digest of its pin and unpacked. |
| `src/native/libm-names.h` | The names of the libm of musl in the runtime, each with the prefix `anti_rt_libm_`. |
| `src/native/libm-types.h` | The four definitions of `bits/alltypes.h` that the libm of musl needs, copied there for its compiles. |
| `src/native/libm.cmake` | Fetches the source of musl and compiles its libm into the runtime of every target and level. |
| `src/native/mbedtls.cmake` | Builds Mbed TLS for every target, with its tests. |
| `src/native/media.cmake` | Holds the targets, the flags and the glibc link test of miniaudio and raylib. |
| `src/native/mimalloc.cmake` | Builds mimalloc for both musl targets at every level. |
| `src/native/miniaudio.cmake` | Builds miniaudio for every media target, with its tests. |
| `src/native/pcre2-files.cmake` | Lists the sources and the definitions of PCRE2 for the build and the packer. |
| `src/native/pcre2-source.cmake` | Fetches PCRE2, writes its generated files and builds the copy antic links. |
| `src/native/pcre2.cmake` | Builds PCRE2 and the regex code of the runtime for every target, with their tests. |
| `src/native/raylib-source.cmake` | Fetches the pinned raylib source as `ANTIC_RAYLIB_SOURCE` before `tests/` and `src/native/` read it. |
| `src/native/raylib.cmake` | Builds raylib for every media target and writes `anti.raylib`, `anti.audio` and `anti.graphics` into the runtime archive, with their tests and the audio link test. |
| `src/native/sqlite.cmake` | Builds SQLite for every target, with its tests. |
| `src/native/warnings.cmake` | Holds the warning flags of each third-party library. |

## The tests, `tests/`

`CLAUDE.md` says under "Tests" which directory a new test goes in.

### The shared files

The files directly under `tests/`.

| File | Purpose |
|---|---|
| `tests/CMakeLists.txt` | Builds the C programs of the tests and registers every test of the suite but those of `src/native/`, in sections by kind after the helpers they share. |
| `tests/anti_message_license_project_sources_without_a_last_newline.out` | The standard output of the case of `tests/anti_messages.cmake` whose record of sources ends without its newline, with the licence text of the standard library. |
| `tests/anti_messages.cmake` | The cases of the messages of `anti new`, `anti license` and `anti sdk`, which have no directory under `tests/`. |
| `tests/antic_messages.cmake` | The cases of the messages of the driver of antic that stand at no position of a source. |
| `tests/binary_stdio.h` | Puts the standard output and error of a C test program into binary mode on Windows before `main`. |
| `tests/build_id.cmake` | `read_build_id`, the build id of a program or of its debug link, from the line `build` of its licence notice. |
| `tests/diagnostics-open.txt` | The messages of antic and `anti` that no test expects, each with the reason it stays, which `diagnostics_covered` reads. |
| `tests/done-open.txt` | The cells of the table of the definition of done of `docs/v2-spec.md` that no test names yet, which `done_covered` reads. |
| `tests/known-failures.txt` | The tests the suite expects to fail, each with the id of its finding and one sentence. |
| `tests/known_failures.cmake` | The reader of `tests/known-failures.txt` that `tests/CMakeLists.txt` and `run_known_failures.cmake` share. |
| `tests/library-items-open.txt` | The items in which the library and the table of `LIB-5` of `docs/v2-spec.md` differ, which `library_items` reads. |
| `tests/options-open.txt` | The options of antic and the commands and options of `anti` that no test passes, which `options_covered` reads. It holds no line. |
| `tests/package_tree.cmake` | The package of the host that `package_pack` unpacked, and the runs of its programs alone, for the runners `run_package_*.cmake`. |
| `tests/pinned_clang.cmake` | Puts the pinned clang of the build first on `PATH` for a runner whose cases run `anti bind --clang`. |
| `tests/program_output.cmake` | The functions a runner includes to run antic, `anti` and a program with the output in files, to compare the status and the bytes, and to fake a release. |
| `tests/release_copy.cmake` | The clone of the tree with a bare origin and a bumped version that the tests `release_*` run `./r` on, and its first `./r --dry-run`. |
| `tests/spec-examples-open.txt` | The examples of `docs/v2-spec.md` that do not pass yet, each with the error that keeps it open, which `spec_examples` reads. |
| `tests/spec-rules-open.txt` | The rule ids of `docs/v2-spec.md` that no test names yet, which `spec_rules_named` reads. |
| `tests/test-areas.txt` | The areas of the tests, the areas that a change of each path selects and the rules that give a test its areas by its name |
| `tests/test_areas.cmake` | Gives each test its areas with `antic_test_area`, and chooses the tests of `./c test changed` and `./c test areas` when it runs as a script |

### The directories

The data files of a directory have no row of their own.

| Directory | Purpose |
|---|---|
| `tests/abi/` | C sources, Anti programs and expected outputs that compare the layouts and the calls of C with those of Anti, and the link probes of the native libraries. |
| `tests/asm/` | Sources of the tests that read the code antic writes for a target and a level: the atomics and the unwind data of Windows. |
| `tests/anti-build/` | The projects that `anti build`, `anti run` and `anti license` run over. |
| `tests/anti-symbols/` | The projects `tracer` and `moved` of `anti symbols`. |
| `tests/anti-test/` | The modules that `anti test` runs. |
| `tests/bench/` | The benchmark programs with their C twins, outside the suite, and `ablate/`, the measurement of `docs/work-order-llvm-optimization.md`. |
| `tests/bind/` | C headers, `raylib_api.json`, the expected binding modules of `anti bind` and the ABI probes of the bindings in C and in Anti. |
| `tests/check/` | The projects of `anti check`. |
| `tests/clib/` | Libraries for C, the C and C++ programs that link them, their expected outputs and, in `headers/`, the expected C headers that `antic --lib` writes. |
| `tests/conf/` | Programs that the options of the runtime reach, and the patterns their output must match. |
| `tests/doc/` | The fixture of `anti doc`, its expected pages and `antl_rename.c`. |
| `tests/dump/` | Sources and the expected dumps of the stages of antic, and the list of targets that `--print-targets` prints. |
| `tests/emit-identity/` | The manifest of the digests that `emit_identity` compares. |
| `tests/errors/` | Programs antic refuses, each with its expected messages. |
| `tests/fmt/` | Sources and their canonical form for `anti fmt`. |
| `tests/framework/` | One program that links CoreFoundation. |
| `tests/link-identity/` | The digest of one linked program and the programs of the address and dead-code tests. |
| `tests/matrix/` | The matrix of constructs and contexts: a program with its expected output or a refusal with its messages, each registered by its file name. |
| `tests/modules/` | Programs of more than one module, two library files as hex and `poke_byte.c`. |
| `tests/opt/` | Sources with their expected IR before and after the optimizer. |
| `tests/programs/` | Programs whose subject is one feature, with their expected exit status and output, and the notice that `program_licenses` expects. |
| `tests/raw/` | A C program and an Anti program that write a CR, an LF and a NUL. |
| `tests/std/` | Programs whose subject is a module of the standard library, with their expected output. |
| `tests/trace/` | Programs of stack traces with the patterns their output must match, `symbols_probe.c`, which reads the symbols of a binary of another target, and `unloaded_library.c`, which `unloaded.anti` opens and closes. |
| `tests/traps/` | Programs that must stop: the dev-mode checks and the programs of `--memory-checks`. |

### The tables of messages

Each holds one case per message of a command, which
`tests/runners/run_anti_messages.cmake` runs.

| File | Purpose |
|---|---|
| `tests/anti-build/messages.cmake` | The cases of the messages of `anti build` and `anti run`. |
| `tests/anti-symbols/messages.cmake` | The cases of the messages of `anti symbols`. |
| `tests/anti-test/messages.cmake` | The cases of the messages of `anti test`. |
| `tests/bind/messages.cmake` | The cases of the messages of `anti bind`. |
| `tests/check/messages.cmake` | The cases of the messages of `anti check`. |
| `tests/doc/messages.cmake` | The cases of the messages of `anti doc`. |
| `tests/fmt/messages.cmake` | The cases of the messages of `anti fmt`. |

### The unit tests, `tests/unit/`

`unit_<file>` runs the tests of `test_<file>.c`.

| File | Purpose |
|---|---|
| `tests/unit/` | The C unit tests that link the code of antic, `anti` and the runtime. |
| `tests/unit/body_entry.h` | A function as an entry of a table that a unit test writes. |
| `tests/unit/check.h` | The two assertion macros, which count a failure and go on. |
| `tests/unit/cpu.err` | The standard error that the group `cpu` of `test_cpu.c` writes, which `unit_cpu_messages` compares. |
| `tests/unit/interface.err` | The standard error of the doc pages that `test_interface.c` refuses, which `unit_interface_messages` compares. |
| `tests/unit/pipeline.c` | The stages that `pipeline.h` declares. |
| `tests/unit/pipeline.h` | The stages the unit tests run a source through, for one module or a compilation of more than one, and the IR print without the types of the runtime. |
| `tests/unit/syms.err` | The standard error that the group `syms` of `test_syms.c` writes, which `unit_syms_messages` compares. |
| `tests/unit/test_abi.c` | `abi_classify`, one case per rule of the calling conventions. |
| `tests/unit/shared_library.c` | A shared library with one symbol, which `test_platform.c` loads. |
| `tests/unit/test_alloc_oom.c` | A program that asks one allocation helper of antic for more memory than a host gives, for `run_alloc_oom.cmake`. |
| `tests/unit/test_arith.c` | The decimal reader, the quotient, the overflow, the shifts and the conversion to f32 of `arith.c`. |
| `tests/unit/test_bind.c` | The parser of C type spellings and the evaluator of constant expressions of `anti bind`, and a binding written from a description of rlparser. |
| `tests/unit/test_ccode.c` | The reader of the dep file of a C compiler in `src/anti/ccode.c`. |
| `tests/unit/test_channels.c` | A program that runs the channels of the runtime, one case per run, for `run_rt_channels.cmake`. |
| `tests/unit/test_commands.c` | `anti check`, `anti doc`, `anti build`, `anti run` and `anti test` in the process on the project of `anti new`. |
| `tests/unit/test_contract.c` | The layouts and the numbers that a module of the standard library and the runtime both write, read from both sides. |
| `tests/unit/test_cpu.c` | The level table of antic, the names of `--cpu` and the start-up check of the runtime. |
| `tests/unit/test_deps.c` | The manifest, the version constraints and the repository URLs of `anti build`. |
| `tests/unit/test_escape.c` | The safety check `escaping-local` and the mark `keep`, one short function for each use. |
| `tests/unit/test_files.c` | The file helpers of `anti` and the walk over a directory tree. |
| `tests/unit/test_files_oom.c` | A program that asks one allocation helper of `anti` for more memory than a host gives, for `run_files_oom.cmake`. |
| `tests/unit/test_float_read.c` | The reader and the writer of the text of a float in `src/rt/text.c`. |
| `tests/unit/test_fmt.c` | `anti fmt` over two sources the parser would refuse. |
| `tests/unit/test_fs.c` | `anti_rt_fs_read`. |
| `tests/unit/test_handle.c` | A program that runs the table of the handles, one case per run, for `run_rt_handles.cmake`. |
| `tests/unit/test_hash_seed.c` | The seed of the hashes when the system gives no random bytes. |
| `tests/unit/test_header.c` | The C header antic writes for a library, for owning structs. |
| `tests/unit/test_interface.c` | The walks of `antic.h` that the commands of `anti` call in place of the lexer, the parser and the library reader, and the doc page of `docpage.c`. |
| `tests/unit/test_ir.c` | The IR built by hand, its printed form and its verifier. |
| `tests/unit/test_json.c` | The JSON scanner on malformed input. |
| `tests/unit/test_json_read.c` | The reader and the writer of `anti.json` on damaged and hostile text. |
| `tests/unit/test_layout.c` | The sizes, alignments, bitfields and refusals of `layout.c`. |
| `tests/unit/test_lexer.c` | The tokens, the literals and the errors of the lexer. |
| `tests/unit/test_licensing.c` | The readers of the licence notice in a binary and of the record of upstream sources, of `src/anti/licensing.c`. |
| `tests/unit/test_link.c` | The command lines of the linker per target and mode, the names of an SDK, the markers of the notice and the notice between them. |
| `tests/unit/test_llvm_emit.c` | `llvm_emit_module`, by the sections of the work order of the LLVM back end. |
| `tests/unit/test_llvm_run.c` | The run of opt and llc of the runtime archive by `llvm_run.c`, in dev and release mode and on text they refuse. |
| `tests/unit/test_llvm_target.c` | The triple, the relocation model and the function attributes per target and level. |
| `tests/unit/test_lock.c` | A program that runs the record of the lock orders of a dev build, one case per run, for `run_rt_lock.cmake`. |
| `tests/unit/test_lower.c` | The IR that lowering writes for a source, and the table of the runtime functions against the prototypes of `src/rt/`. |
| `tests/unit/test_main.c` | The table of the entry functions of the unit tests by file, and the `main` that runs the files one argument names. |
| `tests/unit/test_memcheck.c` | The checks of AddressSanitizer that `--memory-checks` puts before a load, a store and the copy of an aggregate, and the declarations they need. |
| `tests/unit/test_modules.c` | The library file written, read back and damaged, the imports across modules and the module paths. |
| `tests/unit/test_nullable.c` | The rules of nullable pointers in the checker. |
| `tests/unit/test_object.c` | The walks of `src/rt/object.c` over records that antic does not write. |
| `tests/unit/test_optimize.c` | The passes of `optimize.c` over the IR of a source. |
| `tests/unit/test_parser.c` | The tree the parser builds, its errors and its depth limit. |
| `tests/unit/test_platform.c` | The platform layer of the runtime on the host. |
| `tests/unit/test_project.c` | `anti new` and the sources of a project, of `src/anti/project.c`. |
| `tests/unit/test_regex.c` | The compile of every prefix of one pattern, the words of a refusal, the pieces of a template and the walks to the end of a text. |
| `tests/unit/test_rt_bounds.c` | The growth of a block, the size of a text builder and each atomic operation of the runtime at each width. |
| `tests/unit/test_rt_oom.c` | A program that runs the text builder, the copy of an object, the copy of an owned buffer and the message of an allocation of elements out of memory, for `run_rt_oom.cmake`. |
| `tests/unit/test_sema.c` | What the checker accepts, refuses and warns of. |
| `tests/unit/test_sha256.c` | The SHA-256 of `src/rt/digest.c` over inputs given in pieces, and the digest of a file. |
| `tests/unit/test_symbols.c` | The readers of `src/rt/symbols.c`: the names of COFF, the sections and line tables of ELF and the symbols of Mach-O. |
| `tests/unit/test_syms.c` | `anti symbols` over archives and programs that name nothing. |
| `tests/unit/test_target.c` | The mangled names, the C names and the block labels of `target.c`, and the target of the host. |
| `tests/unit/test_text.c` | The text buffer of antic and the cut of a long line of a message. |
| `tests/unit/test_threads.c` | A program that runs the worker pool of the runtime, one case per run, for `run_rt_threads.cmake`. |
| `tests/unit/test_toml.c` | The TOML subset of `src/anti/toml.c`. |
| `tests/unit/test_tool_platform.c` | The platform layer of antic and `anti` on the host. |
| `tests/unit/test_types.c` | The type table and the pointer sets of `ptrset.c`. |
| `tests/unit/test_units.c` | The modules of a run of `src/anti/units.c`: the options, the file of a module, one module read and the order of the imports. |
| `tests/unit/test_userdirs.c` | The three user directories under an environment the test gives. |
| `tests/unit/test_utf.c` | The UTF-8 of `src/rt/utf.c`: the repair of bytes, the conversion from UTF-16, a Windows file name, the split of a command line and a scalar value encoded and decoded. |
| `tests/unit/test_whole.c` | The pass over the whole program. |
| `tests/unit/test_zip.c` | The zip reader of `anti symbols` on damaged archives. |
| `tests/unit/zip.err` | The standard error that the group `zip` of `test_zip.c` writes, which `unit_zip_messages` compares. |

### The runners, `tests/runners/`

Each runner runs as `cmake -P`, and its header names the values it takes.

| File | Purpose |
|---|---|
| `tests/runners/` | The runners `run_*.cmake` of the tests. |
| `tests/runners/run_address_tables.cmake` | Checks that an object and the runtime archives of a target carry the address-significance table. |
| `tests/runners/run_alloc_oom.cmake` | Runs the allocation helpers out of memory and expects status 70. |
| `tests/runners/run_added_calls.cmake` | Compares the calls of a program in a release build with the ones its source names, by `M-18`. |
| `tests/runners/run_anti_bind.cmake` | Runs one case of `anti bind`. |
| `tests/runners/run_anti_build.cmake` | Drives `anti build`, `anti run` and `anti new` over a project of two modules. |
| `tests/runners/run_anti_build_c.cmake` | Builds, runs and tests a project with C code of its own, and reads which files a build compiles. |
| `tests/runners/run_anti_build_cases.cmake` | Drives `anti build` over one case of what it delivers and caches. |
| `tests/runners/run_anti_build_deps.cmake` | Drives `anti build` over a path dependency and a `file://` repository. |
| `tests/runners/run_anti_build_framework.cmake` | Builds a project that names a framework and checks the program loads it. |
| `tests/runners/run_anti_build_inputs.cmake` | Feeds `anti build` a malformed index and lock file. |
| `tests/runners/run_anti_build_no_package.cmake` | Builds a project whose manifest names no package, as a program and as a library project, and checks the name of its program. |
| `tests/runners/run_anti_build_raylib.cmake` | Builds and runs a project that imports `anti.raylib` in both modes, with an empty manifest. |
| `tests/runners/run_anti_build_rerun.cmake` | Runs and rebuilds a program in turns on a Windows host. |
| `tests/runners/run_anti_build_resolve.cmake` | Checks the resolver and the search over more than one repository. |
| `tests/runners/run_anti_build_and_test.cmake` | Runs `anti build`, `anti run` and `anti test` of one project in turns and at once. |
| `tests/runners/run_anti_build_running.cmake` | Builds a changed program while the old one runs. |
| `tests/runners/run_anti_build_stores.cmake` | Builds again after the body of an imported function starts to store a part of its argument, and after it stops. |
| `tests/runners/run_anti_check.cmake` | Drives `anti check` over fixture projects and the standard library. |
| `tests/runners/run_anti_doc.cmake` | Drives `anti doc` over a fixture in its forms. |
| `tests/runners/run_anti_doc_page.cmake` | Writes the page of one module with `anti doc` and compares it with a file. |
| `tests/runners/run_anti_fmt.cmake` | Checks the canonical form of one file and `--check`. |
| `tests/runners/run_anti_fmt_write.cmake` | Checks that `anti fmt` leaves a source whole when a write fails. |
| `tests/runners/run_anti_interface.cmake` | Checks by its includes that anti reaches antic through the interface alone. |
| `tests/runners/run_anti_memory_checks.cmake` | Reads the reports of the memory checks of `anti run` and `anti test`. |
| `tests/runners/run_anti_memory_default.cmake` | One case per command and option that turns the memory checks on or off, by `B-7`. |
| `tests/runners/run_anti_memory_dll.cmake` | Cross builds for windows-x86_64 with memory checks and looks for the DLL. |
| `tests/runners/run_anti_input_changed.cmake` | Changes a source, or runs another anti, before each call of one kind that a run of anti makes, and compares what the next run gives. |
| `tests/runners/run_anti_messages.cmake` | Runs one case of a table of messages of `anti` or of the driver of antic, and compares the whole standard error. |
| `tests/runners/run_anti_options.cmake` | Runs `anti` with one option beside the run without it, and names what differs. |
| `tests/runners/run_anti_path_dependency.cmake` | Runs the commands of anti in a project whose path dependency has one of its own. |
| `tests/runners/run_anti_reuse.cmake` | Runs `anti build` or `anti test` twice in a copy of `tests/anti-test/project/` and reads which cached files the second run wrote. |
| `tests/runners/run_anti_sdk.cmake` | Checks `anti sdk export` and `anti sdk import`. |
| `tests/runners/run_anti_symbols.cmake` | Drives `anti symbols inventory`, `check` and `resolve`. |
| `tests/runners/run_anti_symbols_input.cmake` | Checks that `anti symbols resolve` refuses numbers beyond 64 bits. |
| `tests/runners/run_anti_test.cmake` | Drives `anti test` over fixture modules. |
| `tests/runners/run_anti_test_module.cmake` | Runs `anti test` over one module of `tests/anti-test/` in dev mode. |
| `tests/runners/run_anti_test_project.cmake` | Runs `anti test` in a copy of the project `tests/anti-test/project/` without `-I`. |
| `tests/runners/run_antic_calls.cmake` | Refuses a runner that runs antic in an `execute_process` of its own instead of `antic_run` or `antic_build`. |
| `tests/runners/run_antic_options.cmake` | Runs antic with one option beside the run without it, and names what differs. |
| `tests/runners/run_antic_many_locals.cmake` | Checks a function of 1000 locals within a time limit. |
| `tests/runners/run_antic_many_methods.cmake` | Refuses a growing generic of 1000 functions within a time limit. |
| `tests/runners/run_antic_stack.cmake` | Compiles the deepest accepted expression on a small stack. |
| `tests/runners/run_antl.cmake` | Compares the bytes of a library file with a hex listing. |
| `tests/runners/run_antl_verify.cmake` | Changes one byte of a library file and expects the refusal of the verifier. |
| `tests/runners/run_asm.cmake` | Writes assembly with `-S` and assembles it with llvm-mc. |
| `tests/runners/run_asserts.cmake` | Checks `assert` in each build mode and through a library file. |
| `tests/runners/run_atomic_load.cmake` | Checks the instruction of the atomic load in an ARM64 runtime. |
| `tests/runners/run_audio_stale.cmake` | Runs the cases of `tests/std/audio_stale.anti`: a call on a sound or music that is unloaded or was never made. |
| `tests/runners/run_banned_calls.cmake` | Refuses a call of a function that rule 9 of `docs/c-guidelines.md` bans in a file of antic, of the runtime or of anti. |
| `tests/runners/run_bench.cmake` | Builds and times the benchmark programs and their C twins. |
| `tests/runners/run_build_id.cmake` | Checks that links of one program share a build id. |
| `tests/runners/run_build_id_modes.cmake` | Checks that builds of one program with other code, by `--lto`, `--dev`, `--memory-checks` or `--cpu`, carry other build ids. |
| `tests/runners/run_build_id_reader.cmake` | Tests `read_build_id` of `tests/build_id.cmake` on a file with one build line and on files without one. |
| `tests/runners/run_build_tool_page.cmake` | Compares the commands and options that the site page of the build tool names with the usage of anti and of antic. |
| `tests/runners/run_check.cmake` | Builds a check program in both modes and expects the dev build to stop. |
| `tests/runners/run_check_cpu.cmake` | Tests that `tools/check-cpu.cmake` refuses a package that lacks a level of `tools/cpu-levels`. |
| `tests/runners/run_checks.cmake` | Checks a library whose checks follow the build that links it. |
| `tests/runners/run_classlib.cmake` | Compiles a library with a class and a client of it. |
| `tests/runners/run_build_id_runtime.cmake` | Checks that the build id of a program follows each file of the runtime that its link takes. |
| `tests/runners/run_c_names.cmake` | Writes `lib/c-names.txt` of the runtime archive again from the libraries in another order, compares the bytes and checks the names. |
| `tests/runners/run_c_names_unimported.cmake` | Builds and runs programs of modules that do not all import each other, one with an `export fn` that has the name of a C function and one that imports the module that calls it, through `antic` and `anti build`. |
| `tests/runners/run_clib.cmake` | Runs one case of the libraries for C: a library built with `antic --lib` and the C programs that link it. |
| `tests/runners/run_codeview_empty.cmake` | Checks that a module without a function writes no empty CodeView subsection of symbols. |
| `tests/runners/run_compare_self.cmake` | Tests that `expect_same_bytes` of `tests/program_output.cmake` names the first line where two texts differ. |
| `tests/runners/run_copy_digest.cmake` | Reads the digest in the symbols of the copies of a generic, and checks that no text for a person holds it. |
| `tests/runners/run_coverage_report.cmake` | Tests the coverage report on a program of three files that two runs reach. |
| `tests/runners/run_cpu_archive.cmake` | Checks that each target of the archive has a runtime per level. |
| `tests/runners/run_cpu_check.cmake` | Runs a program above the level of the machine and expects the refusal. |
| `tests/runners/run_cpu_level.cmake` | Checks the dev assembly of one level for patterns. |
| `tests/runners/run_cpu_pin.cmake` | Compares `antic --print-cpu-levels` with `tools/cpu-levels`. |
| `tests/runners/run_cpu_runtime.cmake` | Checks the instructions of one runtime library. |
| `tests/runners/run_cross_link.cmake` | Links a program for a target and checks the format of the file. |
| `tests/runners/run_dead_code.cmake` | Checks which functions a link keeps and drops. |
| `tests/runners/run_debug.cmake` | Checks the line table of `-g` and three debugger sessions. |
| `tests/runners/run_deps_dir.cmake` | Configures a copy of the tree with `ANTI_DEPS_DIR` and checks nothing is downloaded. |
| `tests/runners/run_dev.cmake` | Builds a program in dev mode from sources and from library files and compares both. |
| `tests/runners/run_dev_objects.cmake` | Links `antic --dev` against a runtime laid out as a package, whose standard library holds the dev objects of its modules. |
| `tests/runners/run_diagnostics_covered.cmake` | Refuses a message of antic or `anti` that no test expects and `tests/diagnostics-open.txt` does not list. |
| `tests/runners/run_diagnostics_covered_self.cmake` | Tests `run_diagnostics_covered.cmake` on made-up trees. |
| `tests/runners/run_direct_calls.cmake` | Refuses an indirect call in one function of a release build. |
| `tests/runners/run_distinct_addresses.cmake` | Checks that distinct functions keep distinct addresses under a link mode. |
| `tests/runners/run_document_examples.cmake` | Compiles every `anti` block of a document through the front end of antic, and the examples of `docs/v2-spec.md` against their open list. |
| `tests/runners/run_document_marks.cmake` | Runs a document of each case of the marks `built` and `tested` and of the block `text input` of `run_document_examples.cmake`. |
| `tests/runners/run_done_covered.cmake` | Refuses a cell of the definition of done of `docs/v2-spec.md` that no test names and `tests/done-open.txt` does not list. |
| `tests/runners/run_done_covered_self.cmake` | Tests `run_done_covered.cmake` on made-up trees. |
| `tests/runners/run_downloads_once.cmake` | Refuses a download of the build that does not go through `antic_download` of `tools/download.cmake`. |
| `tests/runners/run_dump.cmake` | Compares the output of antic with an expected file. |
| `tests/runners/run_emit_identity.cmake` | Compares the digests of the LLVM text of every program with those of the Mac. |
| `tests/runners/run_emit_identity_self.cmake` | Tests that `run_emit_identity.cmake` keeps the texts of its manifest and names the first line that moved. |
| `tests/runners/run_errors_registered.cmake` | Checks that every error program is named by a test. |
| `tests/runners/run_example.cmake` | Runs `anti check`, `anti test` and `anti build` in a copy of one project of `examples/`. |
| `tests/runners/run_expect.cmake` | Runs a command and checks its status and output. |
| `tests/runners/run_expect_self.cmake` | Tests `run_expect.cmake` and refuses `PASS_REGULAR_EXPRESSION`. |
| `tests/runners/run_faults_not_shipped.cmake` | Checks that antic, `anti` and the runtime libraries of `runtime/` hold no seam of fault injection, and that its copies do. |
| `tests/runners/run_file_headers.cmake` | Refuses a file of antic or of the runtime that opens without the comment of its purpose, and a function of a public header without a comment of its own. |
| `tests/runners/run_file_headers_self.cmake` | Tests `run_file_headers.cmake` on made-up trees. |
| `tests/runners/run_files_oom.cmake` | Runs the file helpers out of memory and expects status 70. |
| `tests/runners/run_find_order.cmake` | Refuses a variable read above the `find_program` that sets it. |
| `tests/runners/run_first_build.cmake` | Checks that the configure step of a fresh checkout installs the sysroot of every target and the raylib source. |
| `tests/runners/run_float_to_integer.cmake` | Converts floats at the limits of each integer type in a dev build and in a release build. |
| `tests/runners/run_float_digits.cmake` | Checks that three runtime members name no printf or scanf function. |
| `tests/runners/run_fmt_canonical.cmake` | Runs `anti fmt --check` over the sources of the tree. |
| `tests/runners/run_fmt_canonical_self.cmake` | Tests that `run_fmt_canonical.cmake` fails when `anti fmt --check` ends by a signal. |
| `tests/runners/run_fp_contract.cmake` | Refuses a compile of a native library or of the runtime without `-ffp-contract=off`. |
| `tests/runners/run_framework.cmake` | Links a program with a framework, or expects the refusal without an SDK. |
| `tests/runners/run_front_end.cmake` | Runs `antic --front-end` on a good and a bad program. |
| `tests/runners/run_fuzz_lang_object.cmake` | Puts a file of an earlier antic in the place of the dev object of anti.lang that the fuzzer keeps, and checks that the fuzzer writes it again or keeps it by its key. |
| `tests/runners/run_fuzz_reduce.cmake` | Shrinks a find of the fuzzer with the reducer of `tools/fuzz/`, one that the checker refuses and one whose modes differ. |
| `tests/runners/run_function_alignment.cmake` | Checks the 16-byte alignment of ARM64 functions. |
| `tests/runners/run_glibc_link.cmake` | Links a C probe of a native library against the glibc sysroot. |
| `tests/runners/run_glibc_sysroot.cmake` | Checks the glibc pins and runs the sysroot script on stand-in packages. |
| `tests/runners/run_graphics_link.cmake` | Links programs that call every public function of `anti.graphics` and `anti.audio` for one target. |
| `tests/runners/run_graphics_signatures.cmake` | Refuses a public item of `anti.graphics` or `anti.audio` that names a raylib type. |
| `tests/runners/run_graphics_stale.cmake` | Runs the cases of `tests/std/graphics_stale.anti`: a call on a window, a canvas, a texture, a sprite or a font that is not open, and a `paint` that does not fit. |
| `tests/runners/run_handles.cmake` | Runs the cases of `tests/traps/handles.anti` in three builds: a stale handle, and the handles open at exit. |
| `tests/runners/run_hash_seed.cmake` | Runs a program twice and expects two seeds. |
| `tests/runners/run_header_names.cmake` | Refuses one of our headers included with angle brackets. |
| `tests/runners/run_header_sections.cmake` | Checks that each function under a section of a shared header is defined in that file, and that no file outside its family includes the header. |
| `tests/runners/run_host_names.cmake` | Refuses the host of the machine worked out outside `tools/host.cmake`. |
| `tests/runners/run_host_sources.cmake` | Compiles every source of antic and anti for one host under the warning set. |
| `tests/runners/run_installer_alone.cmake` | Runs the installer with a failing cmake on the path and refuses words of removed steps. |
| `tests/runners/run_installer_github.cmake` | Pins the addresses in both installers and runs one against a fake release. |
| `tests/runners/run_installer_options.cmake` | Pins the options, the install roots and the marker across the four install scripts. |
| `tests/runners/run_ir_line.cmake` | Requires one line in the IR dump. |
| `tests/runners/run_known_failures.cmake` | Compares `tests/known-failures.txt` with the table of `docs/audit/tests-findings.md` and with the build tree. |
| `tests/runners/run_known_failures_self.cmake` | Tests `run_known_failures.cmake` on made-up lists. |
| `tests/runners/run_license_forms.cmake` | Checks one form of `anti license`. |
| `tests/runners/run_library_items.cmake` | Refuses a public item of the library that the table of `LIB-5` lacks, a name of the table without its item, or a function whose failure the two disagree on, that `tests/library-items-open.txt` does not list. |
| `tests/runners/run_library_items_self.cmake` | Tests `run_library_items.cmake` on made-up libraries. |
| `tests/runners/run_libm_symbols.cmake` | Checks that every symbol of the libm of musl in the runtime carries the prefix `anti_rt_libm_`. |
| `tests/runners/run_license_native.cmake` | Checks that a notice names the native libraries of the runtime archive that a program links. |
| `tests/runners/run_license_notice.cmake` | Checks the notice of three programs against `NOTICE.txt`. |
| `tests/runners/run_licenses.cmake` | Finds the licence notice in the bytes of a program. |
| `tests/runners/run_line_endings.cmake` | Requires LF in the programs and expected files. |
| `tests/runners/run_link_identity.cmake` | Compares the digest of a linked program with a stored one. |
| `tests/runners/run_linux_libc.cmake` | Links a static stand-in for both Linux hosts and runs `check-libc.cmake` on it. |
| `tests/runners/run_linux_link_recipe.cmake` | Checks that the link of a Linux program of a release stands in `antic_host_linux_link` of `tools/host-compile.cmake` alone. |
| `tests/runners/run_linux_modes.cmake` | Builds a static and a dynamic Linux program and reads their ELF headers. |
| `tests/runners/run_llvm_atomics.cmake` | Requires atomic instructions in the dev LLVM text of six targets. |
| `tests/runners/run_llvm_datalayout_pin.cmake` | Compares the data layout and the features antic prints with the pinned clang. |
| `tests/runners/run_llvm_inline_lines.cmake` | Checks that an inlined callee keeps its line under `-g`. |
| `tests/runners/run_llvm_names.cmake` | Checks that `get-llvm.cmake` does not rewrite an lld name in place. |
| `tests/runners/run_llvm_run.cmake` | Checks `--keep-llvm`, the kept files of each mode and `-S`. |
| `tests/runners/run_llvm_tool_list.cmake` | Refuses a name of an LLVM tool or of lld spelled outside the lists of `tools/pinned-tools.cmake`. |
| `tests/runners/run_llvm_tools_copy.cmake` | Tests that `tools/copy-llvm.cmake` lays out `bin/` of the runtime archive with the tools it names. |
| `tests/runners/run_llvm_tools_root.cmake` | Checks that the root `CMakeLists.txt` alone builds `bin/` of the runtime archive. |
| `tests/runners/run_llvm_verify.cmake` | Runs the verifier of opt over the LLVM text of every program. |
| `tests/runners/run_llvm_verify_self.cmake` | Tests that `run_llvm_verify.cmake` fails for an antic that a signal ends and for a refused file it does not name. |
| `tests/runners/run_lto_default.cmake` | Checks which link takes bitcode and which objects. |
| `tests/runners/run_macos_sdk.cmake` | Checks that the SDK script finds the pinned SDK and refuses a changed one. |
| `tests/runners/run_macos_sdk_self.cmake` | Tests that `run_macos_sdk.cmake` skips without the pinned SDK and fails for one that changed. |
| `tests/runners/run_macos_sysroot.cmake` | Checks the Zig pin and runs the sysroot script on stand-ins. |
| `tests/runners/run_manifest_signature.cmake` | Runs the installer against a signed, a wrong, an unsigned and a staging manifest. |
| `tests/runners/run_math_link.cmake` | Links the program of `anti.math` for one target and refuses one that takes a function of a libm of the system. |
| `tests/runners/run_matrix_files.cmake` | Refuses a file of `tests/matrix/` that registers no test. |
| `tests/runners/run_matrix_header.cmake` | Writes the C header of a library of `tests/matrix/`, compares it and compiles it as C. |
| `tests/runners/run_may_fail_only.cmake` | Refuses a function written by hand with an error result. |
| `tests/runners/run_memory_checks.cmake` | Checks what `--memory-checks` adds and reports per target. |
| `tests/runners/run_memory_checks_bitfield.cmake` | Checks that `--memory-checks` finds a read of a bitfield after free. |
| `tests/runners/run_memory_checks_copies.cmake` | Checks that `--memory-checks` finds a copy of a whole value out of freed memory, into it or past a block, in each form of a copy. |
| `tests/runners/run_memory_checks_links.cmake` | Links a program of the memory checks with JSON and without it, for each target that has them. |
| `tests/runners/run_memory_checks_list.cmake` | Checks the report of a pointer kept across a push. |
| `tests/runners/run_memory_checks_own_text.cmake` | Checks that `--memory-checks` finds the delete of a text that is no heap text under an `own` place. |
| `tests/runners/run_memory_checks_status.cmake` | Reads the status, the output and the report of one end of a program of `--memory-checks`. |
| `tests/runners/run_memory_checks_use_after_delete.cmake` | Checks that `--memory-checks` finds a second `delete` of an object and each read of a deleted object or slice by the runtime, with the function that reads. |
| `tests/runners/run_message_forms.cmake` | Checks the forms of a message of antic, at a position of a source and at none. |
| `tests/runners/run_mimalloc_environment.cmake` | Runs a musl program with two variables of mimalloc. |
| `tests/runners/run_modules.cmake` | Builds library modules and a program in one mode and compares the output. |
| `tests/runners/run_musl_allocator.cmake` | Reads the symbols of a musl program for the allocator. |
| `tests/runners/run_names_once.cmake` | Refuses four shared names outside their header, and a flag of the build outside its CMake file. |
| `tests/runners/run_native_back_end_gone.cmake` | Refuses a comment of antic that gives a reason of the native back end, and the loop depth of a block of the IR. |
| `tests/runners/run_native_frames.cmake` | Refuses a function of a native library of Linux that calls another and keeps no frame record. |
| `tests/runners/run_native_hosts.cmake` | Refuses a call of a helper of the outline atomics in the native libraries of linux-arm64. |
| `tests/runners/run_native_licenses.cmake` | Compares the licence texts of the repository with those of the runtime tree. |
| `tests/runners/run_native_link.cmake` | Links a test program against a native library for one target. |
| `tests/runners/run_native_pin.cmake` | Checks the form of a pin and that its version and digest stand nowhere else. |
| `tests/runners/run_native_pin_self.cmake` | Tests `run_native_pin.cmake` on a made-up tree. |
| `tests/runners/run_no_paths.cmake` | Refuses the path of the checkout in the runtime libraries and in antic. |
| `tests/runners/run_no_sdk_fetcher.cmake` | Refuses the name of the removed SDK fetcher. |
| `tests/runners/run_no_tool_packed.cmake` | Refuses a tool of the build that no package carries in a directory the packer copies. |
| `tests/runners/run_note_claims.cmake` | Refuses a claim of `docs/notes/` or `docs/decisions.md` that names a C file as the place of a function the file does not hold. |
| `tests/runners/run_note_claims_self.cmake` | Tests `run_note_claims.cmake` on made-up trees. |
| `tests/runners/run_no_workflows.cmake` | Refuses a file under `.github/workflows/`. |
| `tests/runners/run_note_examples.cmake` | Checks that every `anti` block of a note stands word for word in a file the suite builds. |
| `tests/runners/run_one_allocator.cmake` | Refuses an allocation outside `src/antic/alloc.c`. |
| `tests/runners/run_open_at_exit.cmake` | Runs the cases of `tests/traps/open_at_exit.anti` in three builds: the handles of the library that are open at exit, and a leak beside them. |
| `tests/runners/run_options_covered.cmake` | Refuses an option of antic or a command or option of `anti` that no test passes and `tests/options-open.txt` does not list. |
| `tests/runners/run_options_covered_self.cmake` | Tests `run_options_covered.cmake` on made-up trees. |
| `tests/runners/run_own_tools.cmake` | Shows that antic takes no tool or sysroot from the machine. |
| `tests/runners/run_package.cmake` | Packs the package of the host from the build, lists it and unpacks it for the tests `package_*`. |
| `tests/runners/run_package_bind.cmake` | Runs `anti bind` and `anti bind --clang` of the package from the package alone. |
| `tests/runners/run_package_build.cmake` | Builds a project with `anti build --release` of the package and finds its symbols with `anti symbols inventory`. |
| `tests/runners/run_package_contents.cmake` | Checks that the package of the host holds what a package holds. |
| `tests/runners/run_package_cross.cmake` | Checks the linux-arm64 package that the packer packs on a host that is not Linux. |
| `tests/runners/run_package_glibc.cmake` | Links a Linux program against glibc from the package alone. |
| `tests/runners/run_package_keys.cmake` | Refuses a key or a file of `tools/keys/` in the package of the host. |
| `tests/runners/run_package_license.cmake` | Runs `anti license` of the package from the package alone. |
| `tests/runners/run_package_memory_checks.cmake` | Builds and runs two programs with `--memory-checks` from the package alone. |
| `tests/runners/run_package_offline.cmake` | Runs `tools/check-offline.cmake` on the package of the host and on a directory that holds no antic. |
| `tests/runners/run_package_paths.cmake` | Refuses the path of the checkout in a file of the package. |
| `tests/runners/run_package_sdk_pin.cmake` | Checks that the packer links macOS against the Apple SDK that `tools/macos-sdk-pin` names. |
| `tests/runners/run_package_system_compiler.cmake` | Checks that the packer refuses a build that a compiler other than the pinned clang compiled. |
| `tests/runners/run_package_targets.cmake` | Builds and runs a hello program with `bin/` of the package as the whole `PATH`, and links one for every target. |
| `tests/runners/run_package_version.cmake` | Checks that antic and `anti` of the package print the version of `tools/version`. |
| `tests/runners/run_pdb_guid.cmake` | Runs `check-pdb.cmake` on a linked Windows program. |
| `tests/runners/run_pdb_names.cmake` | Checks the names in a PDB and that it holds no build path. |
| `tests/runners/run_pin_readers.cmake` | Refuses a pin read outside `tools/pins.cmake` and `tools/cpu-levels` read outside `tools/cpu-levels.cmake`. |
| `tests/runners/run_pinned_compiler.cmake` | Checks that the cache names the pinned clang and no runner a compiler or a binary tool of the host. |
| `tests/runners/run_pinned_tools.cmake` | Runs the tool check of the configure step on the cache and on changed copies. |
| `tests/runners/run_platform_layer.cmake` | Refuses a host `#if` outside the platform files. |
| `tests/runners/run_presets.cmake` | Reads the settings of `CMakePresets.json` that the answers of 2026-10-24 decide. |
| `tests/runners/run_pre_commit.cmake` | Drives the pre-commit hook in a scratch repository. |
| `tests/runners/run_probe.cmake` | Compares the ABI probe in C with the one in Anti. |
| `tests/runners/run_probe_self.cmake` | Tests that `run_probe.cmake` fails for two probes that print the same and end with a status other than 0. |
| `tests/runners/run_program.cmake` | Compiles one program, runs it and compares with the expected file. |
| `tests/runners/run_raw_output.cmake` | Checks the raw bytes rule and scans every runner for it. |
| `tests/runners/run_one_writer.cmake` | Refuses a call in `src/anti/` that opens a file for writing outside `files_replace` and `files_copy_program`. |
| `tests/runners/run_raylib_licenses.cmake` | Checks that the licence text of raylib names every library inside it whose notice travels with a binary. |
| `tests/runners/run_raylib_miniaudio_pin.cmake` | Checks that the miniaudio raylib bundles is the pinned one. |
| `tests/runners/run_raylib_module.cmake` | Links a program of `anti.raylib` for one target with no option and checks what it loads. |
| `tests/runners/run_json_symbols.cmake` | Checks that a program without JSON holds neither the reader nor the writer of `anti.json`. |
| `tests/runners/run_raylib_symbols.cmake` | Checks that the libraries of every target define each function of `anti.raylib`. |
| `tests/runners/run_release_dry_run.cmake` | Runs `./r --dry-run` on the copy of `tests/release_copy.cmake` with stand-in tools and checks what each step wrote. |
| `tests/runners/run_release_dry_run_self.cmake` | Tests that `run_release_dry_run.cmake` fails and prints the output when a fixture does not compile or link. |
| `tests/runners/run_release_key.cmake` | Checks that both installers hold the public key and that a package carries none. |
| `tests/runners/run_release_manifest.cmake` | Tests `tools/check-release.cmake` on the directory of a release and on changed copies of it. |
| `tests/runners/run_release_pins.cmake` | Checks the form of the two LLVM pins and that no script spells them. |
| `tests/runners/run_release_preflight.cmake` | Checks that the preflight of `./r --dry-run` refuses an uncommitted change and a version without its entry. |
| `tests/runners/run_release_signing_key.cmake` | Checks which signing keys `./r --dry-run` takes and which it refuses. |
| `tests/runners/run_release_site.cmake` | Checks the order of the setgid step and the mode of every rsync of step 9. |
| `tests/runners/run_release_tags.cmake` | Checks that `./r --dry-run` warns on a version that is a tag already. |
| `tests/runners/run_release_vm_commands.cmake` | Checks that the commands that take a VM off the network and back stand in `tools/release.sh`, as `docs/vm-setup.md` shows them. |
| `tests/runners/run_release_vm_failures.cmake` | Checks that step 5 of `./r --dry-run` stops when the offline check of a VM fails or its network does not come back. |
| `tests/runners/run_repo_layout.cmake` | Checks every tracked path against the allowed entries. |
| `tests/runners/run_repo_layout_self.cmake` | Tests `run_repo_layout.cmake` on made-up trees. |
| `tests/runners/run_rt_channels.cmake` | Runs each case of `test_channels.c`, some with a fault, and compares the whole report. |
| `tests/runners/run_rt_extensions.cmake` | Refuses a compiler extension in the runtime outside the files that exist to hold one. |
| `tests/runners/run_rt_format.cmake` | Compiles every file of the runtime with the warning of a missing format attribute and refuses a warning. |
| `tests/runners/run_rt_handles.cmake` | Runs each case of `test_handle.c`, some with a fault, and compares the whole report. |
| `tests/runners/run_rt_headers.cmake` | Checks that each header of the runtime with one interface opens with its purpose and alone declares what its file defines. |
| `tests/runners/run_rt_lock.cmake` | Runs each case of `test_lock.c` and compares the whole report. |
| `tests/runners/run_rt_names.cmake` | Refuses an exported name of the runtime outside its prefixes. |
| `tests/runners/run_rt_names_self.cmake` | Tests `run_rt_names.cmake` on made-up runtime archives. |
| `tests/runners/run_rt_oom.cmake` | Runs each case of `test_rt_oom.c` and expects the stop through `anti_rt_out_of_memory`. |
| `tests/runners/run_rt_threads.cmake` | Runs each case of `test_threads.c` on pools of different sizes, some with a fault, and compares the whole report. |
| `tests/runners/run_rt_wide_text.cmake` | Refuses a call of an ANSI entry point of Windows in the runtime. |
| `tests/runners/run_runtime_depfiles.cmake` | Checks that every dependency file of the runtime names the object of its rule and files that stand. |
| `tests/runners/run_runtime_frames.cmake` | Requires the frame record in `main` of every Linux and macOS runtime. |
| `tests/runners/run_runtime_from_data_dir.cmake` | Checks that antic finds the archive of the data directory. |
| `tests/runners/run_runtime_hosts.cmake` | Refuses outline atomics in the linux-arm64 runtime. |
| `tests/runners/run_runtime_lib_files.cmake` | Checks that a file no rule builds any more leaves `lib/` of the runtime archive, and compares the archive of the tree with the files the build makes. |
| `tests/runners/run_script_policies.cmake` | Requires `cmake_minimum_required` in the scripts two list files name. |
| `tests/runners/run_script_policies_self.cmake` | Tests `run_script_policies.cmake` on scripts with and without `cmake_minimum_required`. |
| `tests/runners/run_shared_inputs.cmake` | Builds shared libraries with `--framework`, `anti.raylib` and `--memory-checks` and reads what each links. |
| `tests/runners/run_skips_registered.cmake` | Refuses a test whose runner can print `SKIP:` without `SKIP_REGULAR_EXPRESSION`. |
| `tests/runners/run_skips_registered_self.cmake` | Tests `run_skips_registered.cmake` on made-up lists of tests. |
| `tests/runners/run_source_cap.cmake` | Checks the size limit of a source. |
| `tests/runners/run_source_nul.cmake` | Checks the refusal of a NUL byte outside a literal at each place the driver reads, and a NUL inside a bytes literal. |
| `tests/runners/run_source_tree.cmake` | Refuses a file or a directory without a row in `docs/notes/source-tree.md`, and a row of nothing. |
| `tests/runners/run_source_tree_self.cmake` | Tests `run_source_tree.cmake` on made-up trees. |
| `tests/runners/run_spec_rules.cmake` | Refuses a rule id of `docs/v2-spec.md` that no test names and `tests/spec-rules-open.txt` does not list. |
| `tests/runners/run_std_stale_files.cmake` | Checks that a file of a deleted module leaves the runtime archive, and that the archive of the tree holds none. |
| `tests/runners/run_symbols.cmake` | Looks up two functions in a program built with `-g`. |
| `tests/runners/run_symbols_layout.cmake` | Compares the sections of a shipped program with those of its debug link. |
| `tests/runners/run_symbols_moved.cmake` | Resolves the frame of a release program in a function its debug link lays out elsewhere, with or without its build directory. |
| `tests/runners/run_symbols_same_bytes.cmake` | Builds a macOS release program in two directories and compares the two byte for byte. |
| `tests/runners/run_symbols_same_code.cmake` | Compares every byte that a release program loads with the link of its symbols archive. |
| `tests/runners/run_symbols_resolve_elf.cmake` | Resolves a trace of a Linux program through its debug link alone. |
| `tests/runners/run_sysroot_links.cmake` | Checks that the sysroot script turns an absolute link relative. |
| `tests/runners/run_target_lists.cmake` | Refuses the six targets spelled outside `tools/cpu-levels`. |
| `tests/runners/run_target_triples.cmake` | Refuses a triple of the C of a target outside `antic_target_triple` of `tools/target-compile.cmake`. |
| `tests/runners/run_test_areas.cmake` | Refuses a test without an area, a source file without a line in `tests/test-areas.txt`, a rule that matches no test and a wrong line |
| `tests/runners/run_test_areas_self.cmake` | Tests `run_test_areas.cmake` on made-up lists of tests and maps. |
| `tests/runners/run_test_areas_selection.cmake` | Tests `tests/test_areas.cmake` run as a script: the words of a path, the tests of changed lines and the tests of the areas, on made-up maps and lists. |
| `tests/runners/run_thread_checks.cmake` | Runs the cases of `tests/traps/thread.anti`: what `anti.thread` refuses, reports and gives back at run time. |
| `tests/runners/run_trace.cmake` | Runs a program and matches its output against pattern files. |
| `tests/runners/run_trap.cmake` | Builds a program that must stop and compares its message. |
| `tests/runners/run_trap_form.cmake` | Holds the text, the place and the frames of every check that antic writes. |
| `tests/runners/run_trap_names.cmake` | Builds a project and holds the functions, files and lines that a dev build gives the frames of a trap, and the raw frames of every other case. |
| `tests/runners/run_trap_out_of_memory.cmake` | Fails each allocation of a program in turn and holds that a trap keeps its line and its frames. |
| `tests/runners/run_trap_table.cmake` | Checks the trap of an unset table entry per build mode. |
| `tests/runners/run_trap_signal.cmake` | Sends a signal from inside each allocation of the runtime and holds that the program ends with its line. |
| `tests/runners/run_trap_threads.cmake` | Runs four threads that trap at one time and holds that every line is whole. |
| `tests/runners/run_unicode_paths.cmake` | Runs antic and anti with names outside ASCII. |
| `tests/runners/run_unit_messages.cmake` | Runs one group of the unit tests and compares its standard error with a file. |
| `tests/runners/run_unwind.cmake` | Compares the Windows unwind data of a program with an expected file. |
| `tests/runners/run_upstream_sources.cmake` | Checks `licenses/sources.txt` against the pins and the licence texts. |
| `tests/runners/run_usage.cmake` | Checks the usage of a tool: the option that asks for it, and a command line the tool refuses with it. |
| `tests/runners/run_warning_names.cmake` | Holds the warning table of antic equal to the note. |
| `tests/runners/run_warning_set.cmake` | Refuses a warning flag outside the two warning files. |
| `tests/runners/run_warning_set_self.cmake` | Tests `run_warning_set.cmake` on made-up trees. |
| `tests/runners/run_warnings.cmake` | Runs antic and requires or forbids texts in its messages. |
| `tests/runners/run_windows_addresses.cmake` | Refuses 32-bit address relocations in a windows-x86_64 object. |
| `tests/runners/run_windows_sysroot.cmake` | Checks the mingw-w64 pins and runs the sysroot script on a stand-in release. |

## The tools, `tools/`

The scripts of the build and of a release, the pins of every download and
the data the scripts read.

### The scripts

| File | Purpose |
|---|---|
| `tools/c-names.cmake` | Writes `lib/c-names.txt` of the runtime archive, the names of C that the runtime, the back end and the native libraries call, from their libraries with `llvm-readobj`. |
| `tools/check-cpu.cmake` | Refuses a package whose runtime levels are not those of `tools/cpu-levels`. |
| `tools/check-libc.cmake` | Refuses a Linux program that needs a glibc above 2.35. |
| `tools/check-llvm.cmake` | Checks that the LLVM tools of a directory are the release of `tools/llvm-version`. |
| `tools/check-offline.cmake` | Builds a program of `anti.raylib` and five cross links from an install alone. |
| `tools/check-pdb.cmake` | Checks the CodeView record of a Windows executable against the GUID of its PDB. |
| `tools/check-release.cmake` | Checks the directory of a release: the files its signed manifest names, with their digests, and nothing else. |
| `tools/clang-release.cmake` | Gives the version, the tag and the release page of the pinned clang to the build of `anti`. |
| `tools/compile.sh` | `./c`: configures, builds and tests one of the five presets, and runs the coverage measurement. |
| `tools/copy-llvm.cmake` | Lays out `bin/` of the runtime archive: the tools `antic_llvm_archive_tools` names, with `llvm-version` beside them. |
| `tools/coverage-report.cmake` | Merges the raw profiles of a coverage tree and writes its summary and its annotated sources. |
| `tools/coverage.cmake` | The flags of the coverage measurement, the directory of its raw profiles and the instrumented runtime of a coverage tree. |
| `tools/deps-dir.cmake` | Names the directory of the pinned downloads. |
| `tools/docs-style/banned-terms.md` | Lists the banned terms for a reader. |
| `tools/docs-style/check_docs.py` | Checks `.md` files against the docs-style rules. |
| `tools/docs-style/rules.md` | States the docs-style rules for a comment and a `.md` file. |
| `tools/download.cmake` | `antic_download`, the one download of the build, with the check of its digest. |
| `tools/faults-runtime.cmake` | Lays out `runtime-faults/`, the runtime archive of the fault tests, as links to `runtime/` beside the library of the seam. |
| `tools/faults.cmake` | The option `ANTIC_FAULTS`, and the copies of antic, `anti` and the runtime with the seam of `src/rt/fault.h`. |
| `tools/downloads.html.in` | The template of the downloads page that step 9 of a release fills. |
| `tools/fetch-release.cmake` | Downloads one archive of the LLVM release and checks it against the pin, the manifest and the signature. |
| `tools/fuzz/common.cmake` | The paths, the time limits and the check of one program in three modes that the scripts of the fuzzer share. |
| `tools/fuzz/generate.cmake` | Writes the random valid Anti program of one seed, after Csmith. |
| `tools/fuzz/reduce.cmake` | Shrinks the program of a find of the fuzzer to a small program that still shows it. |
| `tools/fuzz/run.cmake` | Checks the programs of a range of seeds in dev mode, in release mode and with `--memory-checks`, and saves each find. |
| `tools/fuzz/statements.cmake` | The statements of the generator over the types and the library of v2, with the declarations they use. |
| `tools/get-clang.cmake` | Installs the pinned clang of the host. |
| `tools/get-llvm.cmake` | Installs the pinned LLVM tools of the host, or lays out those of another host for the packer. |
| `tools/get-sysroot.cmake` | Installs the sysroot of each named target and the licences of its components. |
| `tools/git-hooks.cmake` | Points `core.hooksPath` of the checkout at `tools/hooks`. |
| `tools/hooks/pre-commit` | Refuses a commit whose staged `.md` files fail the checker. |
| `tools/host-compile.cmake` | Gives the options of the pinned clang that compile antic or `anti` for one host. |
| `tools/host.cmake` | Names the host of the machine, the suffix of an executable and the file of a static library of a target. |
| `tools/install.ps1` | Installs the package of a Windows host after checking the signature and the digest. |
| `tools/install.sh` | Installs the package of a macOS or Linux host after checking the signature and the digest. |
| `tools/libc-versions.cmake` | Gives the versions of musl and mimalloc to the build of antic. |
| `tools/macos-sdk.cmake` | Finds the pinned Apple SDK and checks the digest of its `libSystem.tbd`. |
| `tools/pack-anti.cmake` | Compiles antic and `anti` for each named host, and writes its package and the manifest. |
| `tools/pinned-compiler.cmake` | Fetches the pinned tools and sets the compiler, the archiver and the linker of a build. |
| `tools/pinned-tools.cmake` | Holds the list of the LLVM tools and the checks that refuse a tool of the host. |
| `tools/pins.cmake` | Reads the pins of `tools/` and builds the URL of a pinned source. |
| `tools/release.sh` | Makes a release in ten steps, from the preflight to the report. |
| `tools/rule-depfile.cmake` | Writes the dependency file of a compile with relative paths as the build tool needs it. |
| `tools/runtime-lib.cmake` | Notes the files the build writes into `lib/` of the runtime archive and removes the others. |
| `tools/sources.cmake` | Lists the C sources of antic and `anti` for the build and the packer. |
| `tools/std-modules.cmake` | Builds the dev objects of the standard library for the six targets, and removes the files of a deleted module of the standard library from the runtime archive. |
| `tools/target-compile.cmake` | The compile of C for every target: the triple clang compiles it for and the headers of its sysroot. |
| `tools/uninstall.ps1` | Removes an install of Windows that carries the marker, with the two executables the installer put on the path. |
| `tools/uninstall.sh` | Removes an install that carries the marker, with its executables and its profile line. |
| `tools/upstream-sources.cmake` | Writes `licenses/sources.txt` from the pins. |
| `tools/warnings.cmake` | Holds the warning set of our own C. |
| `tools/windows-compile.cmake` | Holds the triples, the compile options and the link options of a Windows target. |

### The pins and data

A pin or a data file has no code. Its row says what it holds.

| File | Purpose |
|---|---|
| `tools/clang-pin` | The release, the asset names, and the tag and the digest of the pinned clang of each host. |
| `tools/cpu-levels` | The processor levels and the default level of each target. |
| `tools/cpu-levels.cmake` | Reads `tools/cpu-levels` into the targets and the levels of each. |
| `tools/keys/release.pem` | The public key that checks the signature of the LLVM tools. |
| `tools/llvm-pin` | The release, the asset names, and the tag and the digest of the pinned LLVM tools of each host. |
| `tools/llvm-version` | The LLVM version, one line. |
| `tools/macos-sdk-pin` | The version, the name and the digest of the Apple SDK. |
| `tools/mbedtls-pin` | The pin of Mbed TLS. |
| `tools/mimalloc-pin` | The pin of mimalloc. |
| `tools/miniaudio-pin` | The pin of miniaudio. |
| `tools/pcre2-pin` | The pin of PCRE2. |
| `tools/raylib-pin` | The pin of raylib and the miniaudio version it bundles. |
| `tools/release-base` | The addresses of the GitHub release. |
| `tools/site-base` | The addresses of the site, the signature and the key. |
| `tools/sqlite-pin` | The pin of SQLite. |
| `tools/sysroot-pins` | The pins of musl, the glibc packages and mingw-w64. |
| `tools/version` | The version of Anti, one line. |
| `tools/zig-stubs-pin` | The pin of the Zig release and of the APSL text. |
