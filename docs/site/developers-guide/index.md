---
title: "The developer's guide"
description: "A guide to every feature of Anti for a programmer from Java, C or C++: what the feature does, how antic builds it and what it costs."
summary: "The developer's guide of Anti: each feature in depth, how antic builds it and what it costs, for a programmer who knows Java, C or C++, with examples that compile and excerpts of the code antic writes."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-10-26T12:00:00+01:00
draft: true
weight: 1
tags: [compilers, programming-languages]
keywords: [developer guide, Anti language, compiler, performance, Java, C, C++]
---

The guide is for a working programmer from Java, C or C++. The reader knows pointers, the stack and the heap, a vtable and a little assembly. Each chapter teaches a feature in depth: what it does, how antic builds it and what it costs. The rules the checker applies and the cases it refuses stand with it. Every `anti` block of a page compiles, every program prints what its output block shows, and every excerpt stands in the code antic writes. The test `guide_examples` of the suite checks each page, so the guide fails the suite when the compiler changes under it.

## Section layout

Every feature section has five parts, in this order.

- What you know: how Java, C and C++ handle the subject, as far as it bears on the difference.
- The feature: every form, every rule the checker applies, the edge cases and the refusals, with examples that run and examples the checker refuses. A reader who has read it needs no other page to use the feature.
- How antic builds it: what happens when the program runs, first as a model in plain words. Where the value lives: on the stack, in a register, inline in its owner or on the heap. What is copied and what is passed by address. Which indirections a use goes through, and which calls into the runtime it makes. Then the layout in memory, what dev mode adds and what a release build removes. An excerpt of the LLVM IR or the machine code antic produces for an example proves the model. The prose explains the excerpt line by line. A line "Where it lives:" names the source files and functions.
- What it costs: in dev and in release, the bytes per value shown by `size_of`, the heap allocations and the calls into the runtime. The atomic operations and the locks. The checks inserted in each mode, with the option that turns each off and what that gives up. The copies of code a use makes. A time comes only from `tests/bench`, beside its C twin. The part closes with the choice: the other forms of Anti that do the same job, and when each is the better one.
- Pitfalls: where the feature behaves other than a programmer of each of the three languages expects.

A chapter about modules of the standard library has the part "How it works" in place of the third. antic builds a library as it builds any code.

[Chapter 2]({{% relref "02-how-antic-works" %}}) explains the passes of antic, the model the third part builds on and how to read an excerpt.

## Chapters

1. [Getting started]({{% relref "01-getting-started" %}}): Install the package, and write a first program. Programs that read their input and their arguments, and a first project with a test. `anti build` and `anti run`, dev and release, and where the files go.
2. [How antic works]({{% relref "02-how-antic-works" %}}): The passes from source to executable with the files that run them. The source text, the IR of antic and the LLVM module. Dev and release builds, whole-program compilation and the LTO of the runtime. The runtime archive, the allocator and mimalloc on musl, and what an executable holds beside the program. Reading and making the excerpts with the `--dump-*` options and `--keep-llvm`.
3. [Values]({{% relref "03-values" %}}): Types, literals, variables and constants, and the constants the checker refuses for their range. The operators and the order of evaluation. Integers that wrap by `+%` and the overflow checks. Floats, text and bytes and their layout, `f"..."` and its format specifications, pattern literals, tuples and type inference.
4. [Flow]({{% relref "04-flow" %}}): `if`, `while`, `for` over ranges and collections, `switch` on values and on `str` and what they compile to. `break` and `continue`, `defer`, the paths that end a function and the checks of the paths.
5. [Functions]({{% relref "05-functions" %}}): Declaration, parameters, defaults, `here` and source locations, `never`, the calling convention and inlining. Anonymous functions and closures with their captures, function values and their layout, calls without effects.
6. [Errors]({{% relref "06-errors" %}}): `may fail`, `fail`, `try`, `catch`, `yield` and `catch fatal`, and how an error travels back. Error origins and stack traces and their cost, `assert` and the dev checks. Warnings with their names, `allow`, `--warnings-as-errors`.
7. [Optionals]({{% relref "07-optionals" %}}): Nullable pointers, `?T` of any type and its layout, narrowing, `if let`, `let ... else`, `??` and the refusals of the checker.
8. [Structs and enums]({{% relref "08-structs-enums" %}}): Structs and their layout, `packed` and `align`, unions and bitfields. Enums and the constant expressions of their values, the default `==` and hash.
9. [Classes]({{% relref "09-classes" %}}): Classes and the object in memory, `construct` and `destruct`, fields, methods and dispatch through interfaces. Constants and their bare names, operators and the language hooks, and the descriptor of a class.
10. [Generics]({{% relref "10-generics" %}}): Generic functions and classes, constraints, inference through the base classes, and one copy per use. Generics of library files, what can be generic, and the size of the code.
11. [Ownership]({{% relref "11-ownership" %}}): `own`, values and class values, teardown, the rules at a call, the safety check `escaping-local`, and what the checker refuses.
12. [Memory]({{% relref "12-memory" %}}): Pointers, slices and views, the aliasing of views, the bounds checks of each mode, `alloc` and `delete`, and `--memory-checks`.
13. [Threads]({{% relref "13-threads" %}}): `worker fn`, `anti.thread`, and what the checker refuses.
14. [Files, time and the system]({{% relref "14-files-time-system" %}}): `anti.fs`, `anti.time`, `anti.random`, `anti.os` and `anti.args`. Files whole and in parts, clocks, random numbers, the environment and the options of a command line.
15. [Runtime options]({{% relref "15-runtime-options" %}}): The three options that the runtime of a program takes from its command line.
16. [Collections]({{% relref "16-collections" %}}): `List`, `Map` and `Set`. Their layout, their growth and the cost of each operation in one table. Walking, the change check of dev mode, hashing and its seed, order and equality.
17. [C interop]({{% relref "17-c-interop" %}}): `extern fn`, the C types, the ABI of a call, `anti bind`, `link`, and libraries for C with `--lib`.
18. [The tool]({{% relref "18-the-tool" %}}): Modules, imports and direct imports, visibility across modules, library files, `anti.toml`, dependencies and the lock file, `anti build` and its cache, `anti check`, `anti fmt`, `anti doc`, `anti license`, `anti symbols`.
19. [Tests]({{% relref "19-tests" %}}): `tests` blocks, `anti test`, expected output, and memory checks in tests.
20. [Targets]({{% relref "20-targets" %}}): The six targets, `--target` and `--cpu` and the processor levels, and cross-building. `-g` and debugging, the build id, and what a release build does with LLVM.
21. [Performance]({{% relref "21-performance" %}}): One table of the cost of every feature of the guide, with a link to its section. Four programs beside their twins in C, and how to measure your own. Which checks of dev mode a release build drops.
22. [Graphics]({{% relref "22-graphics" %}}): `anti.graphics`. A window, the unit square, shapes and colours. Input and a game loop of fixed steps. A canvas that is moved, turned and scaled, images and fonts. Tests of a drawing without a window.
23. [Audio]({{% relref "23-audio" %}}): `anti.audio`. Tones, sounds from files, volume, pitch and pan, music, and tests of what a program plays.
24. [JSON]({{% relref "24-json" %}}): `anti.json`. Saving a value with all it owns and loading it back. What each kind of field becomes, texts of an older version, and a form of your own.

## Where to start

A reader who wants to draw goes from chapter 1 to chapters 3, 4, 5 and 7, and then to [chapter 22]({{% relref "22-graphics" %}}). [The standard library]({{% relref "/standard-library" %}}) lists every module and its functions, and [the build tool]({{% relref "/build-tool" %}}) every option of `antic` and `anti`. The overview, `docs/anti-syntax-overview.md` of the repository, shows every form of the language on one page.
