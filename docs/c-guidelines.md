# C guidelines

The rules the C code of this repository follows, and the standard the code audit checks against. A finding in an audit report names the rule it breaks by its number.

## Scope and bar

The bar differs by where the code runs.

- `src/rt/` runs inside every program a user builds. It is held to every rule without exception.
- `src/antic/` and `src/anti/` run on the developer's machine and read files the developer did not write. They follow every rule. A threshold in [Structure](#structure) is reported, not enforced.
- `tests/` must be correct and must not hide a failure. The structure and naming rules do not apply.
- `src/std/` is Anti code and is audited against the language's own rules, not these.

## Warnings

- Our own code compiles with warnings as errors everywhere. That is antic, anti, the runtime and the glue code around the native libraries. It is also the tests and anything the packer or the release script builds. A part of our code built without them is a gap to close.
- Fixing a warning means changing the code so it is correct. Silencing it is not a fix: no pragma, no `-Wno-` flag, no cast or `(void)` whose only purpose is to hide it. A warning that is genuinely wrong is silenced at that one line, with a comment giving the reason.
- The third-party sources in `src/native/` compile with the warning flags their own projects use, not ours, and are never patched to silence a warning. Our glue code around them stays under our flags, and it includes their headers with `-isystem`. `src/native/raylib_core.c` includes `rcore.c` of raylib itself, so it compiles with raylib's flags. The build reads it a second time with ours, where the source of raylib is a system header.
- The flags have one definition each. `tools/warnings.cmake` holds ours and `src/native/warnings.cmake` those of the third-party projects. The test `warning_set` refuses a warning flag spelled anywhere else.

## Severity

- Severe: undefined behaviour, a read or write outside an object, a use after free, or a double free. Also any way for malformed input to cause one of these.
- Major: a leak, or an error path that skips cleanup. Also a boundary between parts of the code crossed, or a result that differs between targets. Also a reader of untrusted input under rule 14 that has no malformed-input test under rule 15.
- Minor: a threshold passed, a naming or `const` inconsistency, dead code, duplication.

## Rules

### Language

1. C11 as the pinned clang compiles it, with warnings as errors, as [Warnings](#warnings) sets out. No compiler extension outside a file that exists to hold one, such as the platform layer.
2. No variable-length arrays and no `alloca`.
3. No behaviour that depends on the implementation. That rules out relying on the signedness of `char`. It rules out shifting a negative value, or shifting by the width of the type or more. It also rules out relying on the order in which the arguments of a call are evaluated.

### Memory

4. Every allocation's result is checked before use.
5. A computed size, a product or a sum, is checked for overflow before it reaches an allocation or an index.
6. Every index into a buffer is checked against its length before the access. A loop bound that already proves it is enough.
7. A pointer is never cast to a pointer of an unrelated object type to read the bytes. Bytes of one type become another through `memcpy`.
8. A pointer cast never lowers the alignment the target needs.

### Strings and copies

9. No function that finds a length by scanning for a NUL writes into a buffer. `strcpy`, `strcat`, `sprintf`, `vsprintf`, `gets` and `strncpy` are banned, as is `scanf` with a bare `%s`. A copy is `memcpy` with a length the code knows, followed by an explicit NUL where one is needed. Text is formatted with `snprintf`, and its result is checked for truncation.
10. Text inside the code carries its length, as a `str` of Anti does. A NUL-terminated string stands only at the boundary with C, where a C function expects one. The test `banned_calls` fails the suite when a file of `src/rt/`, `src/antic/` or `src/anti/` calls a function that rule 9 bans. It leaves out `src/rt/platform_stdio.c`, which defines `sprintf`, `vsprintf` and the scanf family for a Windows target, since the headers of the UCRT declare them and `ucrtbase.dll` does not export them, and whose `sprintf` calls `vsprintf`.

### Ownership and errors

11. Every function that returns allocated memory says in its comment who frees it and how.
12. A function that acquires more than one resource releases them on every path. It does so through one cleanup block at its end, reached by `goto`. It does not repeat the release before each return.
13. The compiler reports a problem in a program through its diagnostics. The runtime reports a failure through its failure routine. Neither prints to standard error on its own. Neither calls `abort` except where a state cannot be reached.

### Untrusted input

14. Code that reads bytes it did not write checks each length and offset before it reads. It refuses input it does not understand with an error, and never aborts on it. This covers the lexer and parser, the library file reader, and the TOML and JSON readers. It also covers `Object.deserialize`, the ELF, Mach-O and PDB readers, and the plugin index.
15. Each of those readers has a test that feeds it malformed input. The input is truncated, oversized, or has lengths and offsets that point outside the data.

### Integers

16. A size or count uses `size_t` or `int64_t`. It is not mixed with a narrower or differently signed type in a comparison or in arithmetic.
17. A value whose width is part of a format uses a fixed-width type. A field of a file or of an ABI is such a value.

### Structure

18. A function longer than 100 lines, nested deeper than 4 levels, or taking more than 6 parameters is reported. The report says whether a split would make it clearer, or whether the size follows the shape of the problem. A deep nest can read better than a chain of helpers. The threshold is a reason to look, not a rule to enforce.
19. A source file longer than 3000 lines is reported, with where it could split along the parts of its work. The same judgement applies as for a function.
20. A function used in one file only is `static`.
21. A header includes what it uses and nothing more, has an include guard, and no two headers include each other.
22. `src/rt/` includes no header of `src/antic/`, `src/anti/` or `tools/`. A `#if` on the host system stands only in the files of the platform layer. The platform layer is the files named platform: `src/rt/platform.h` with `src/rt/platform_posix.c` and `src/rt/platform_windows.c` for the runtime, and `src/antic/platform.c` and `src/anti/platform.c` for the tools. `src/rt/platform_entry.c` holds the entry point of a Windows program in an object of its own, which only the link of a program pulls in, and `src/rt/platform_stdio.c` the printf family of a Windows target, weak and never bitcode, as the comment of each says. The rule concerns the host. Code that chooses by target through run-time values is not affected.
23. Mutable global state exists only where a comment says why, and code of `src/rt/` that threads can reach guards it.

### Consistency

24. A pointer to data a function does not change is `const`.
25. The names of a module share its prefix. Every exported symbol of the runtime starts with `anti_rt_`, with no other prefix. The one exception is a C function that implements an item of an Anti module: it carries that module's mangled name, as `anti_lang_Object_*` does for `anti.lang.Object`. The static part of the C runtime of a Windows target, which `src/rt/platform_windows.c` defines, carries the names the compiler, the linker and the loader look for, as the entry on it under "Binary distribution" in `docs/decisions.md` records, and the test `rt_names` lists them.
26. No function is unused, and no block of code is repeated where one helper would serve.

### Comments

27. Comments follow the docs-style rules of the repository, `tools/docs-style/rules.md`.
