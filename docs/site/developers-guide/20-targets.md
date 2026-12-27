---
title: "Targets"
description: "The six targets of Anti, how to build for another system or an older processor, how to use a debugger, the build id, and how LLVM improves a release build."
summary: "How to build a program for macOS, Linux and Windows from one computer, and how to choose which processors it runs on. You also read how to look inside a program with a debugger, how the build id connects a stack trace to a build, and what LLVM does in a release build."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 200
tags: [compilers, programming-languages]
keywords: [targets, cross compilation, processor levels, cpu, debugging, build id, LLVM optimization]
---

A target is a kind of computer that a program runs on. It is the combination of an operating system and a type of processor. Anti has six targets, and on each of them you can build programs for the other five.

This chapter shows how to build for another computer, and how to choose which processors your program supports. It also shows how to look inside a running program with a debugger.

Each section opens with "In short", which tells what the feature is for, shows an example and says what it costs. If you are learning Anti, you do not need this chapter yet. Read the first two sections when you want to run a program on another system.

| You want to | Section |
|---|---|
| know which systems a program can run on | [The six targets](#the-six-targets) |
| build for another system | [--target and --cpu](#--target-and---cpu) and [Cross-building](#cross-building) |
| support older processors, or use the features of newer ones | [The processor levels](#the-processor-levels) |
| stop a program at a line and look at it | [-g and debugging](#-g-and-debugging) |
| know which build a stack trace came from | [The build id](#the-build-id) |
| know how a release build is made faster | [LLVM in a release build](#llvm-in-a-release-build) |

Within one target, processors differ too, because newer ones have more instructions. With `--cpu` you choose a processor level, which says which instructions the compiler may use. Your source code is the same for every target and every level.

## The six targets

### In short

Anti builds for macOS, Linux and Windows, each on arm64 and x86_64. arm64 is the type of processor in an Apple Silicon Mac and in many small computers. x86_64 is the type in most PCs. A program does the same on all six targets, because the types of the language have the same size everywhere.

```anti
//! name: where
import anti.c;
import anti.io;

fn main() -> int
{
	io.println(f"int {size_of(int)}, pointer {size_of(*int)}, c.int {size_of(c.int)}");
	return 0;
}
```

```text output
int 8, pointer 8, c.int 4
```

The sizes are in bytes. `int` and a pointer are 8 bytes on every target.

Only three types differ, and they are types for calling C. `c.long` and `c.ulong` have 4 bytes on Windows and 8 bytes elsewhere. `c.wchar` has 2 bytes on Windows and 4 bytes elsewhere. Use these types only for calls into a C library, and use `int` for your own numbers.

Cost: you do not have to change your source code for a target. The size of the executable differs, because a Linux program contains its own C library. The programs for the other systems use the C library of the system.

### Names, formats and C libraries

`antic --print-targets` prints all targets. For each one you see three things. The format is the file format of its executables. The calling convention is the set of rules for passing arguments to a function. The triple is the name that LLVM uses for the target. LLVM is the library of tools that `antic` uses to make machine code.

```text
target          format  convention      triple
linux-x86_64    ELF     System V AMD64  x86_64-unknown-linux-gnu
linux-arm64     ELF     AAPCS64         aarch64-unknown-linux-gnu
macos-x86_64    Mach-O  System V AMD64  x86_64-apple-macos
macos-arm64     Mach-O  Apple ARM64     arm64-apple-macos
windows-x86_64  COFF    Windows x64     x86_64-pc-windows-msvc
windows-arm64   COFF    Windows ARM64   aarch64-pc-windows-msvc
```

The runtime archive is the part of the Anti package with the files that are linked into programs. In it, the directories `lib/<target>/` and `sysroot/<target>/` have the same names as the targets. `antic --print-host-target` prints the target on which `antic` itself runs.

| Target | C library of a program | Linker | Default level |
|---|---|---|---|
| linux-x86_64 | musl, which becomes part of the executable. So does mimalloc, a library that reserves and frees memory | `ld.lld` | `v3` |
| linux-arm64 | the same as linux-x86_64 | `ld.lld` | `armv8.0` |
| macos-x86_64 | libSystem of macOS 11.0 or later | `ld64.lld` | `v3` |
| macos-arm64 | libSystem of macOS 11.0 or later | `ld64.lld` | `armv8.5` |
| windows-x86_64 | `ucrtbase.dll`, through the import libraries of mingw-w64 | `lld-link` | `v3` |
| windows-arm64 | `ucrtbase.dll`, through the import libraries of mingw-w64 | `lld-link` | `armv8.2` |

The linker is the tool that joins the parts of a program into one executable. An import library tells the linker which functions a DLL of Windows contains. mingw-w64 is a free project that makes such files for Windows.

Some Linux programs use glibc 2.35 instead of musl. glibc is the C library of most Linux systems. These are programs built with `--memory-checks`, as [chapter 12]({{% relref "12-memory" %}}) describes. They are also programs that import `anti.graphics`, `anti.audio` or `anti.raylib`.

In bits, the types have these sizes. `int` is 64 bits on all six targets. `c.long` is 32 bits on the two Windows targets and 64 bits on the other four. `c.wchar` is 16 bits on Windows and 32 bits on the others.

### The program of this chapter

The rest of this chapter uses the next program. It has two functions in which you can see the difference between processor levels. `blend` calculates with floats. `tick` adds 1 to a number that two threads use at the same time.

```anti
//! name: levels
import anti.io;
import anti.thread;

export fn blend(a: f64, b: f64, t: f64) -> f64
{
	return a + (b - a) * t;
}

worker fn tick(ticks: *thread.Atomic<int>) -> int
{
	return ticks.add(1);
}

fn main() -> int
{
	let ticks = alloc thread.Atomic<int> { };
	let one = thread.start(tick, ticks);
	let two = thread.start(tick, ticks);
	let before = one.join() + two.join();
	let mid = blend(2.0, 4.0, 0.5);
	io.println(f"ticks {ticks.load()} after {before}, mid {mid}");
	delete(ticks);
	return 0;
}
```

```text output
ticks 2 after 1, mid 3
```

### What it costs

The table shows the size of a release build of `levels`. It was measured with antic 0.3.0, at the default level of each target.

| Target | Size of the program in bytes | What the program contains besides your code |
|---|---|---|
| linux-x86_64 | 250,008 | musl and mimalloc, and its symbol table. That is the list of names of its functions |
| linux-arm64 | 273,912 | the same |
| macos-x86_64 | 49,120 | no C library, because macOS has it |
| macos-arm64 | about 74,600 | the same as macos-x86_64 |
| windows-x86_64 | 34,304 | no C library, because it is in `ucrtbase.dll` |
| windows-arm64 | 33,280 | the same as windows-x86_64 |

On macos-arm64 the size changes by a few bytes if the name of the program is longer or shorter. The program for macos-arm64 is larger than the one for macos-x86_64, mostly because of empty space. The parts of the file start at multiples of 16,384 bytes there, and at multiples of 4,096 bytes on macos-x86_64.

The sizes of the values, the memory that is reserved and the checks are the same on all six targets. The only exceptions are the three C types above. Two other things differ. One is an atomic operation, which is a change of a number that other threads never see half done. [The processor levels](#the-processor-levels) shows it. The other is how a struct is passed to a function, which [chapter 5]({{% relref "05-functions#how-arguments-are-passed" %}}) describes.

In the source of the compiler: the table of the targets is `infos` in `src/antic/target.c`. The triples and the data layouts for the LLVM text are in `src/antic/llvm_target.c`. `link_command` in `src/antic/linker.c` writes the command of the linker for each target.

## --target and --cpu

### In short

With two options you say for which computer you build. `--target` names the operating system and the type of processor. `--cpu` names the oldest processor on which the program must run. You need neither of them while you work on a program, because the default target is your own computer.

```sh
antic --target linux-x86_64 -o hello-linux hello.anti
anti build --release --target windows-x86_64
```

The first command makes a Linux program from one file. The second builds a project for Windows. You need no other computer for this, and you do not have to install anything else.

You cannot start a program for another target on your own computer. Copy it to a computer of that kind and test it there.

Cost: one build for each target. You get the same program as when you build it on a computer of that target.

### The options

`--target <name>` chooses the target and `--cpu <level>` chooses the processor level. You can use `--target` with `antic` and `anti build`. You can use `--cpu` with `antic`, `anti build` and `anti run`. Without `--target`, the build is for your own computer. Without `--cpu`, it uses the default level of the target.

```sh
antic --target linux-arm64 --cpu armv8.2 -o levels levels.anti
anti build --release --target windows-x86_64
anti build --release --target all
```

`anti build --target all` builds for every target in the list `all` under `[targets]` in `anti.toml`. If you do not change that list, it contains all six. Each target gets its own directories, `build/<target>/<mode>/` and `dist/<target>/<mode>/`.

If you give a name that `antic` does not know, it stops before it reads your source code.

| What you write | Message |
|---|---|
| `--target amiga-68k` | `antic: unknown target amiga-68k` |
| `--target linux-x86_64 --cpu armv8.2` | `antic: armv8.2 is no processor level of linux-x86_64` |
| `--cpu v4` on macos-arm64 | `antic: v4 is no processor level of macos-arm64` |

The next section describes what `--cpu` changes in a program.

### What it costs

| What | Cost |
|---|---|
| One more target in a dev build | every module is compiled again, because each target has its own directory with its own object files. An object file contains the machine code of one module. The library files are written for each target too, but their bytes are the same |
| One more target in a release build | one run of `opt`, the optimizer of LLVM, and one run of the linker |
| Another `--cpu` for the same target | every module is compiled again. The path of an object file does not contain the level, but the build checks for which level it was made. So if you go back to the first level, everything is compiled once more |
| The program | nothing. It contains no code for a second target or level |

In the source of the compiler: `target_from_name` in `src/antic/target.c` and `cpu_from_name` in `src/antic/cpu.c` read the two names. `driver_run` in `src/antic/driver.c` gives the messages for wrong names.

## The processor levels

### In short

Newer processors have instructions that older ones do not have. The processor level says which instructions your program may use. With a higher level a program can be faster, but it does not run on older computers.

```sh
antic --cpu v1 --target linux-x86_64 -o hello-old hello.anti
```

This program runs on every x86_64 processor. Without `--cpu v1` it needs a processor from 2013 or later. If somebody starts a program on a processor that is too old for its level, the program prints a message and stops.

```text
anti: this program needs a processor with AVX2 (x86-64-v3, 2013 or later)
```

Use the default until a user has a computer on which your program does not run. Then choose a lower level. A higher level does not always make a program faster, so measure it before you choose one.

Cost: one check of the processor when the program starts. The level does not change the size of any value. On arm64, each atomic operation is a loop at the lowest level, and one instruction at the others.

### Compared with Java, C and C++

With GCC and Clang you choose the instructions with `-march`, for example `-march=x86-64-v3`. With MSVC you use `/arch:AVX2`. The processor of a user may not have one of these instructions. Such a program then crashes with an "illegal instruction" when it reaches the first one.

Java compiles while the program runs, for the processor of that computer. The same class file therefore uses the new AVX2 instructions if the processor has them, and the older SSE2 instructions if not.

### All the rules

A level is the name of a set of instructions. For x86_64 there are `v1`, `v2` and `v3`. They are the levels x86-64, x86-64-v2 and x86-64-v3 of the System V ABI, a standard for programs on these processors. For ARM64 there are `armv8.0`, `armv8.2` and `armv8.5`.

The table names the instruction sets that each level adds to the level before it. The last column says how the machine code of the program `levels` changes. NaN in that column is the value for "not a number", for example the result of zero divided by zero.

| Level | New instruction sets | What changes in the code |
|---|---|---|
| `v1` | SSE and SSE2 | floats are calculated in the SSE registers, one at a time or a few at once |
| `v2` | SSE3, SSSE3, SSE4.1, SSE4.2, POPCNT, CMPXCHG16B | `blend` needs fewer instructions to handle a NaN. `tick` does not change |
| `v3` | AVX, AVX2, BMI1, BMI2, FMA, F16C, LZCNT, MOVBE | the instructions for floats have a newer form, called VEX. It can write a result to a new place, so fewer copies are needed |
| `armv8.0` | NEON and floating point | an atomic operation is a loop that reads the number, changes it and tries to write it back |
| `armv8.2` | LSE, half-precision arithmetic, the dot products | an atomic operation is one instruction |
| `armv8.5` | the extensions of ARMv8.3 to ARMv8.5. Pointer authentication and BTI are two of them | the two functions are the same as with `armv8.2` |

You choose the level with `--cpu <level>`. Without it, the build uses the default level of the target:

- `v3` on the three x86_64 targets
- `armv8.0` on linux-arm64
- `armv8.2` on windows-arm64
- `armv8.5` on macos-arm64

`antic --print-cpu-levels` prints the levels with their features, and the default of each target. You cannot use a level of the other type of processor, as [--target and --cpu](#--target-and---cpu) shows.

The whole program has one level. You cannot give a single function another level, and the language has no way to ask whether the processor has a certain feature.

The runtime archive also contains native libraries, which are libraries written in C. They are built only once for each target, at the default level. If your program has a lower level and uses one of them, the linker step fails. For example, a pattern such as `re"[0-9]+"` uses the library behind `anti.regex`. If you build a program with a pattern with `--target linux-x86_64 --cpu v1`, you get this message.

```text
antic: anti.regex is built for x86-64-v3, this program targets v1
```

Every program checks the processor once when it starts, before your `main` is called. The check is in the `main` function of the runtime. It compares the level of the processor with the level of the runtime that is linked into the program. If the level of the processor is too low, the program prints one line and ends with status 70.

A special case is macos-x86_64. An Apple Silicon Mac can run such programs with Rosetta, which translates them. The default level is `v3`, but Rosetta does not offer AVX2. So the default build of `levels` stops under Rosetta. If you build it with `--cpu v1` or `--cpu v2`, it runs.

```sh
antic --target macos-x86_64 -o levels levels.anti
./levels
```

```text
anti: this program needs a processor with AVX2 (x86-64-v3, 2013 or later)
```

These are the messages for each level.

| Level | Message when the processor is too old |
|---|---|
| `v2` | `this program needs a processor with SSE4.2 (x86-64-v2, 2009 or later)` |
| `v3` | `this program needs a processor with AVX2 (x86-64-v3, 2013 or later)` |
| `armv8.2` | `this program needs an ARMv8.2 processor (Raspberry Pi 5, Apple Silicon, or later)` |
| `armv8.5` | `this program needs an Apple Silicon Mac` |

`v1` and `armv8.0` are the lowest levels, so a program with one of them runs on every processor of its type. On x86_64 the check uses CPUID, an instruction that tells what the processor can do. On ARM64 it asks the operating system. Windows has no answer for the features above `armv8.2`. The check then assumes that the processor has them. So a program with the level `armv8.5` always starts on Windows.

### How the compiler implements it

You do not need this section to choose a level. Read it if you want to know why a program for an older processor can be slower. It is also useful if you read the machine code of your program.

The level influences a build in three places.

1. The choice of the instructions. `antic` writes your program as LLVM text, a language between Anti and machine code. In that text it notes the level next to each function. `llc`, the tool of LLVM that makes machine code, then only uses instructions of that level.
2. The runtime. The Anti package contains it once for each level, and the linker uses the one for your level. It is in `lib/<target>/<level>/` of the runtime archive. The same directory contains its bitcode for LTO, which [LLVM in a release build](#llvm-in-a-release-build) explains. For a Linux target there is also a `libmimalloc.a` for each level.
3. The start of the program. The `main` of that runtime checks the processor before your own `main` runs.

The level does not change the size of any value, or the order of the fields in a struct. So everything that `antic` does before it writes the LLVM text is the same at every level. This includes the IR, which is the form in which `antic` itself works with the program. The library files are the same too.

The next excerpts show the difference in the two functions of `levels`. They are written in assembly, the readable form of machine code. The first one is `blend`, which calculates `a + (b - a) * t`. `xmm0`, `xmm1` and `xmm2` are registers, small storage places in the processor. At the start they contain `a`, `b` and `t`. At the end, `xmm0` contains the result. This is the release build at level `v1`.

```asm excerpt=levels target=linux-x86_64 mode=release option=cpu-v1
<blend>:
subsd %xmm0, %xmm1
mulsd %xmm2, %xmm1
addsd %xmm0, %xmm1
movapd %xmm1, %xmm2
cmpunordsd %xmm1, %xmm2
movsd (%rip), %xmm0
andpd %xmm2, %xmm0
andnpd %xmm1, %xmm2
orpd %xmm2, %xmm0
retq
```

- `subsd` subtracts, `mulsd` multiplies and `addsd` adds. Each of them works with two registers, and the result replaces the second one.
- The other instructions are there because of NaN. There are many bit patterns for NaN. `blend` is exported to C, so its result must be one fixed pattern. `cmpunordsd` checks whether the result is a NaN. Level `v1` has no instruction that selects one of two values, so `andpd`, `andnpd` and `orpd` do this together.

At `v3`, the default of the three x86_64 targets, the same function looks like this.

```asm excerpt=levels target=linux-x86_64 mode=release
<blend>:
vsubsd %xmm0, %xmm1, %xmm1
vmulsd %xmm2, %xmm1, %xmm1
vaddsd %xmm1, %xmm0, %xmm0
vcmpunordsd %xmm0, %xmm0, %xmm1
vblendvpd %xmm1, (%rip), %xmm0, %xmm0
retq
```

- These instructions start with a `v` and have the VEX form. Each of them names three registers, and the result goes into the last one.
- `vblendvpd` belongs to AVX. It selects between the result and the fixed NaN in one instruction, where `v1` needed four.
- `v3` also has FMA, instructions that multiply and add in one step. They round only once, so they can give a slightly different result. `antic` does not allow LLVM to use them for `blend`, and it uses a separate multiplication and addition at `v3` too. The result is therefore the same at every level.

At `v2`, the calculation in `blend` is the same as at `v1`. But `v2` has `blendvpd`, which also selects between two values in one instruction. `tick` contains the instruction `lock xaddq` at all three levels.

The next excerpt shows `tick` on linux-arm64. The default level there is `armv8.0`, where adding a number atomically needs a loop.

```asm excerpt=levels target=linux-arm64 mode=release
<levels.tick>:
add x8, x0, #0x8
ldaxr x0, [x8]
add x9, x0, #0x1
stlxr w10, x9, [x8]
cbnz w10,
ret
```

- `ldaxr` reads the counter, and the processor starts to watch its address.
- `stlxr` writes the sum, but only if no other thread has written to that address in the meantime. If it succeeds, it sets `w10` to 0.
- `cbnz` checks `w10`. If the write failed, it jumps back to the read and tries again.

At `armv8.2` one instruction replaces the loop.

```asm excerpt=levels target=linux-arm64 mode=release option=cpu-armv8.2
<levels.tick>:
mov w8, #0x1
add x9, x0, #0x8
ldaddal x8, x0, [x9]
ret
```

`ldaddal` adds `x8` to the number at address `x9`, and puts the old value into `x0`. On macos-arm64 you get the same instruction by default, because the default level there is `armv8.5`. `blend` calculates with `fsub`, `fmul` and `fadd` at every ARM64 level, and four more instructions handle a NaN.

In the source of the compiler: the table of the levels and the defaults are in `src/antic/cpu.c`. `src/antic/llvm_target.c` contains the attributes of each level. `anti_rt_cpu_check` and the messages are in `src/rt/cpu.c`, which is compiled once for each level. `src/rt/start.c` calls the check.

### What it costs

| What | Cost |
|---|---|
| Size of a value | the same at every level. `antic -c` writes a library file with the same bytes for `levels` at `v1` and at `v3` |
| The check when the program starts | one call, once per run, in every build |
| The calculation with floats in `blend` | three instructions at every level. At `v3` they have the VEX form |
| The handling of a NaN in `blend`, with the copies between registers | six instructions at `v1`, five at `v2` and two at `v3`. On ARM64 it is four at every level |
| The atomic addition in `tick` | x86_64: one `lock xaddq` at every level. ARM64: five instructions and the return at `armv8.0`, and four of the five are a loop. One `ldaddal` at `armv8.2` and `armv8.5` |
| The runtime archive | one runtime for each target and level, so three for each target |
| Memory reserved on the heap, locks | none, at every level |

When you choose a level, you choose on which computers your program runs. With the default level, these are the following processors:

- for the x86_64 targets, processors with x86-64-v3, from 2013 and later
- for linux-arm64, every ARMv8 processor
- for windows-arm64, processors with ARMv8.2
- for macos-arm64, Apple Silicon

All excerpts in this manual are from the default level, unless they name another one. With `v1` and `armv8.0`, your program runs on every processor of that type. On ARM64 this costs a loop for each atomic change. If your program only has to run on one computer, use the highest level that this computer supports.

The native libraries limit your choice. A program that imports `anti.regex` uses the C library PCRE2, so it cannot have a level below the default.

### What to watch out for

For a Java programmer:

- You choose the level when you build the program. A program for `v3` does not switch to SSE2 on an older processor. It stops at the start with the message of the check.

For a C programmer:

- The whole program and its runtime have one level. You cannot choose a level for one function. There is also nothing like `__builtin_cpu_supports` that asks for a feature while the program runs.
- There is nothing like `-march=native`. `--cpu` accepts one of the six levels.
- `v3` contains FMA, but `a * b + c` is not joined into one instruction, because `antic` does not allow LLVM to do that. The result is the same at every level.

For a C++ programmer:

- With a level below the default, you cannot link the native libraries. In C++ you can link a library with one level into a program with another. For an Anti module that uses a native library, this is not possible.
- The level does not cause an "illegal instruction" crash. If the processor is below the level, the check stops the program with a message before `main`. The one exception is `armv8.5` on Windows, where the check cannot see whether the processor has that level.

## Cross-building

### In short

Cross-building means that you build on one system for another, for example a Windows program on a Mac. You do not have to prepare anything for it. Give the name of the target, or `all` for all six.

```sh
anti build --release --target all
```

After this command, `dist/` contains a directory for each target. In it you find the program, a file with licence notices, and a symbols archive. Give each user the program for their computer, and keep the symbols archive. You need it when a user sends you a stack trace.

There are two limits. You cannot start a program for another system on your own computer. And a program that uses a framework of Apple needs files that you can only get on a Mac.

Cost: a complete build for each target. You need no network.

### What the Anti package contains

The Anti package contains everything that is needed to build for all six targets. It has the runtime for every target and level. It also has the native libraries and the sysroot of every target. A sysroot is a directory with the header files and libraries of a system. You need no network and no tools of your own computer. One command builds all targets.

```sh
anti build --release --target all
```

Each target gets a directory `dist/<target>/release/`. It contains the program, `NOTICE.txt` with the licence notices, and `levels-symbols.zip`. The last one is the symbols archive that [chapter 18]({{% relref "18-the-tool" %}}) describes. The Linux programs are the largest, because they contain musl and mimalloc. Their notice names both.

| Target | Sysroot in the package |
|---|---|
| The two Linux targets | the headers and the static libraries of musl, and a second sysroot with glibc 2.35 |
| The two macOS targets | the headers of the C library, the file `libSystem.tbd`, which lists the functions of the system library as text, and the version of the SDK. The SDK is the set of files that Apple makes for developers |
| The two Windows targets | the headers and the import libraries of mingw-w64 |

Only the frameworks of Apple are missing from the package. If a program has a `link framework` line, you can link it on a Mac that has the SDK of Apple. To link it on another computer, first run `anti sdk export` on a Mac. It packs the needed files, called stubs, into a bundle. Then run `anti sdk import <bundle>` on the other computer to unpack them.

`anti run` only builds for your own computer. To run a cross-built program, copy it to a computer of its target.

`anti check --targets all` checks your code for all targets, without building a program. It does this once for each target, and also reports errors that occur on only one of them.

### What it costs

| What | Cost |
|---|---|
| `anti build --release --target all` | six builds, one after the other. `opt` and `lld` run six times each. `llvm-strip`, which removes the debug information from an executable, runs for the four targets of Linux and macOS. `dsymutil`, which collects debug information, runs for the two targets of macOS |
| The same command again, without a change | none of these tools runs |
| Library files | those of your project are written once for each target, with the same bytes. A target needs no other source code |
| `anti check --targets all` | the source is checked six times per file, and no machine code is made |

While you write, `anti check --targets all` is cheaper than building everything. It finds, for example, a type that does not fit on one of the targets. To see how the program behaves on a target, you have to run it on such a computer.

In the source of the compiler: `src/anti/build.c` goes through the targets. `src/antic/driver_link.c` finds the runtime, the libraries and the sysroot of a target in the runtime archive.

## -g and debugging

### In short

A debugger can stop a program at a line and show how the program got there. To do that, it must know which instruction belongs to which line of your source code. The option `-g` puts this information into the file. A dev build made with `anti build` already contains it.

```sh
anti build
lldb dist/macos-arm64/dev/levels
```

`lldb` is a debugger. `breakpoint set -f levels.anti -l 12` tells it to stop at line 12. `run` starts the program, and `bt` prints the calls that led to the place where it stopped.

The debugger cannot show the value of a variable, because Anti does not write information about variables into the file. This is different from Java and C. To see a value, print it with `io.eprintln`.

If a program stops by itself, first read the message and the stack trace, because a failed check names its file and line. If you are looking for memory that was not freed, use `anti run`.

Cost: the file becomes larger, but no instruction is added. These numbers are for a release build of `levels` with antic 0.3.0. On macos-arm64 the program becomes about 3,200 bytes larger, because most of the information stays in the object file. On linux-x86_64 it is 637,496 bytes with `-g` and 250,008 bytes without. Most of the difference describes the libraries in the program, such as musl. On Windows the program does not become larger, because the information is in a separate file.

### Compared with Java, C and C++

With `-g`, GCC and Clang write debug information in the format DWARF. MSVC writes a PDB file. For C and C++, this information contains the lines, the functions, the variables and the types. A debugger can therefore show a local variable by its name.

A Java class file that was compiled with `-g` contains a table of lines and a table of local variables. A debugger reads them through the virtual machine that runs the program.

### All the rules

`antic -g` writes the line of every statement and an entry for every function into the object file, and the linker keeps this information. `anti build` uses `-g` in dev mode, and never in release mode. For a release build, `anti build` writes the symbols archive instead, which [chapter 18]({{% relref "18-the-tool" %}}) describes.

The debug information contains only lines and names of functions. It contains no variables, no parameters and no types.

You can also use `-g` with a release build. `lldb` can then stop at a line, and shows the functions with their Anti names. In the next session, `levels.anti` contains the program of this chapter. The function `tick` returns at line 12, where the line `//! name: levels` counts as line 1.

```text
(lldb) breakpoint set -f levels.anti -l 12
Breakpoint 1: where = levels`levels.tick + 12 at levels.anti:12
(lldb) run
* thread #14, stop reason = breakpoint 1.1
    frame #0: 0x0000000100000980 levels`levels.tick at levels.anti:12 [opt]
(lldb) frame variable
error: no variable information is available in debug info for this compile unit
```

The program stops in a thread of the thread pool, because that thread is running the job. In another run it can be the main thread. That happens if the main thread calls `join` before another thread has started the job. The last command, `frame variable`, asks for the variables. `lldb` answers that the file contains no information about them.

`StackTrace.symbolize()` from [chapter 6]({{% relref "06-errors#finding-where-an-error-came-from" %}}) reads the same information. In a build with `-g` it gives the file, the line and the function for each call in a stack trace. Without `-g` it only gives the function.

### How the compiler implements it

You do not need this section to use a debugger. Read it if you want to know where the debug information is, or if you use another tool that reads it.

`antic` remembers for each instruction the line of the statement that it came from. The LLVM text contains these lines as debug metadata, which is extra information next to the code. `llc` turns it into a table in the object file. In this table a debugger can find the line for each instruction. With `-g`, the linker keeps the table. The instructions are the same with and without `-g`.

The next excerpt is LLVM text. It shows the start and the end of the function `tick`, and below them a few lines of the metadata. You do not have to understand every word of it. The list after the excerpt explains the parts that matter to a debugger.

```llvm excerpt=levels target=linux-x86_64 mode=dev option=debug
define hidden noundef i64 @levels.tick(ptr noundef nonnull dereferenceable(16) %p0) #0 !dbg
b0:
...
  ret i64 %v15, !dbg
...
!llvm.dbg.cu =
...
distinct !DICompileUnit(language: DW_LANG_C11,
...
!DIFile(filename: "levels.anti", directory: "")
...
distinct !DISubprogram(name: "levels.tick",
```

- `define` starts the function `levels.tick`, and `ret` returns from it. The words `!dbg` connect code to metadata. After `define`, `!dbg` refers to the `DISubprogram`, the entry of the function. After an instruction it refers to a `DILocation`, which contains the line.
- `DICompileUnit` describes the whole file. It names the language C11, because DWARF has no code for Anti. The debugger therefore uses the rules of C for it.
- `DIFile` contains the path of the source file, starting from the directory where `antic` searches for modules. The field `directory` is empty. So the program does not contain any path of the computer on which it was compiled.
- `DISubprogram` contains the name of the function with its module. For an exported function it is the name without the module. A copy of a generic function has a name such as `app.List<int>.push`. In the symbol table of the file, the brackets of that name are written in another way.

For Linux and macOS the table has the format DWARF. For Windows it has the format CodeView of Microsoft. Where you find the information depends on the system.

- On macOS it stays in the object files next to the program. These are `levels.o`, and with LTO `levels.lto/0.arm64.lto.o`.
- On Linux it is in the program itself.
- For Windows, the linker writes a PDB file in every build, with and without `-g`.

In the source of the compiler: `src/antic/llvm_debug.c` writes the metadata. `link_command` in `src/antic/linker.c` keeps the debug information or removes it. In a link without `-g` it uses `-S` for `ld64.lld` and `--strip-debug` for `ld.lld`.

### What it costs

`-g` does not change any instruction of the program. A macOS program contains the absolute path of each object file, so that the debugger can find it. If the name of your build directory is longer, the program is therefore larger.

| What | Without `-g` | With `-g` |
|---|---|---|
| Instructions of the program | the normal build | the same |
| Size of the program | the normal build | on Linux and macOS, larger by the debug information. On Windows the same, but the PDB file is larger |
| The build id | the id of the program | the same id, because the debug information is not used to calculate it |
| Calls into the runtime, memory reserved on the heap, locks, checks | none added | none added |
| An object file of a dev build with `anti build` | always built with `-g` | the same |

So `-g` makes the file larger, but not the program slower. This is where you use it, and where you do not:

- A dev build of `anti build` always has it, for the debugger and for the stack traces of [chapter 6]({{% relref "06-errors" %}}).
- A release program that you give to users does not have it. The symbols archive contains the same program with the debug information. With it you can later find the lines in a stack trace from a user.
- Use a release build with `-g` when you want to look at optimized code in a debugger. If a function was inlined, its code was copied to the place of the call. The debugger marks such calls with `[inlined]`.

### What to watch out for

For a Java programmer:

- The debugger shows no local variables and no fields of an object. `frame variable` has nothing to print. To see a value, let the program print it.
- You set a breakpoint with a file and a line. If the line was inlined in two places, the breakpoint has two locations.

For a C programmer:

- The debug information names the language C11, because DWARF has no code for Anti. If you type an expression in the debugger, it follows the rules of C. The debugger does not know the variables of your program.
- The path of a source file starts from the directory where `antic` searches for modules, and the directory is empty. The debugger looks for the file from the directory in which you started it. You can also tell it where to look, for example with `settings set target.source-map` in `lldb`.

For a C++ programmer:

- In the debugger, a copy of a generic function has a name such as `app.List<int>.push`. In the symbol table of the object file it is `app.List$3cint$3e.push`. A tool that reads the symbol table shows that second form.
- The debug information contains no types, so the debugger cannot print a struct or a field.

## The build id

### In short

Each program contains a long number that belongs to its build. It is called the build id. When a user sends you a stack trace, this number tells you from which of your builds it came. `anti symbols` prints it for every program in a directory.

```sh
anti symbols inventory dist/macos-arm64/release
```

```text
present dist/macos-arm64/release/hello e4f5c70207f54bce27b1cfe4938354ee9d5c276ecb4a6003cc5ade51623592f4
```

You do not have to do anything to get a build id. If you build the same source code again, you get the same id. If the program changes, the id changes too. Use the version in `anti.toml` to talk to people about a version. Use the build id to find the files that belong together.

Cost: one line of text in the program. The linker step also calculates the number from the parts of the program.

### How the build id is calculated

The build id of a program or a shared library is a SHA-256, written as 64 hexadecimal digits in small letters. A SHA-256 is a number that is calculated from data. If the data changes, the number changes too. `antic` calculates it when it links the program, from this data:

- the LLVM text of the module that is linked
- every object file on the command line
- the runtime library for the target and the level

These parts are left out:

- The licence notice, because the notice itself contains the id.
- Every path. If you link the same program in two directories, both get the same id.
- Everything that `-g` added to the text: each `!dbg` and the metadata of the debug information.

The licence notice in the program contains the id as the line `build <id>`. It comes after the line `ANTI_LICENSES_BEGIN`, which marks the start of the notice. If you link the same source code twice, you get the same id, in any directory, with and without `-g`. For another target you get another id.

The id also changes if you change the source code or the runtime library. A version of the compiler that writes other LLVM text gives another id too.

The id connects a stack trace with the names of the functions in that build. A raw stack trace only contains addresses. It has one `module` line, with the id, for each executable or shared library that was loaded. `anti symbols` uses the id to find the right symbols archive, as [chapter 18]({{% relref "18-the-tool" %}}) shows. Because `-g` does not change the id, this also works for a release program without debug information. Its archive has the same id.

### What it costs

| What | Cost |
|---|---|
| The program | the line `build <id>`, which is 71 bytes of read-only data |
| The linker step | one SHA-256 of the data above |
| Running the program | nothing. Only when a stack trace is printed does the program read the id of each module in it |

In the source of the compiler: `build_id` and `identified_notice` in `src/antic/driver.c` calculate the id. They learn from `src/antic/llvm_debug.c` which parts of the text are debug information. While the program runs, `anti_rt_module_at` in `src/rt/platform_posix.c` and `src/rt/platform_windows.c` finds the module that an address belongs to. `module_id` in `src/rt/trace.c` reads its id.

## LLVM in a release build

### In short

In a release build, LLVM improves your program before it makes machine code. For example:

- It copies the code of small functions to the places where they are called.
- It calculates in advance what is already known.
- It removes code that has no effect.
- In a loop, it can add four or more numbers with one instruction.

So write the code that is easiest to read, and let the tools make it fast.

A release build always uses the strongest setting, and you cannot choose another one. There is one option that you can change.

```sh
antic -o levels levels.anti
antic --lto none -o levels levels.anti
```

The first command improves your program and the runtime together, as one piece. This is called LTO, link-time optimization. The second command does not improve the runtime together with your program. With antic 0.3.0 on macos-arm64, the first program is about 74,600 bytes and the second is about 97,200. Use `--lto none` if you want to look at the machine code of your own program only. The excerpts in this manual use it too.

Cost: only the build takes longer. Each release build sends the whole program through `opt` and the linker.

### The pipeline

A release build runs `opt`, the optimizer of LLVM. After that, the machine code is made either by `llc` or by `lld`, the linker, during its LTO. All three tools are included in the Anti package in a fixed version. [Chapter 2]({{% relref "02-how-antic-works" %}}) describes what `antic` does before these steps.

| Build | `opt` | What makes the machine code | What the linker receives |
|---|---|---|---|
| Dev | does not run | `llc -O1` for each module | object files |
| Release with `--lto full`, the default | `lto-pre-link<O3>` | the LTO of `lld` with `--lto-O3` | the program and the runtime as bitcode, joined into one module. Bitcode is LLVM text in a binary form |
| Release with `--lto none` | `default<O3>` | `llc -O2` | object files |

Every release build uses `-inline-threshold=225`, both in `opt` and in the LTO of `lld`. This number is the limit for the size of a function that is inlined. The linker for Windows, `lld-link`, gets the level as `/opt:lldlto=3`. With full LTO, the runtime is part of the one module that LLVM compiles. So a call of a runtime function can be inlined in the same way as a call of your own function.

Some builds do not use LTO. They then link object files, as with `--lto none`.

- A library that you build with `--lib` never uses it.
- A build with `--linker platform` never uses it.
- A build with `--memory-checks` only uses it if you give `--lto full`, and never for macOS.

LLVM must also know the processor level. `antic` writes it next to each function in the LLVM text. In this release build of `levels` it is `v3`.

```llvm excerpt=levels target=linux-x86_64 mode=release
"target-cpu"="x86-64-v3"
```

`llc` and the linker also do the following steps, in dev builds and in release builds.

| Step | Option | What it does |
|---|---|---|
| Each function and each piece of data gets its own section of the file, on Linux and Windows | `-function-sections`, `-data-sections` | the linker can leave out each of them separately |
| Unused code is left out | `--gc-sections`, `-dead_strip`, `/OPT:REF` | the program contains no function and no data that it can never use |
| Identical code is joined | `--icf=safe`, `/OPT:SAFEICF`, with the table that `-addrsig` writes | two functions with the same code become one. This is not done if the program uses the address of either one |
| Functions are aligned on ARM64, when object files are linked | `-align-all-functions=4` | the address of every function is a multiple of 16 |

### What it costs

| What | Cost |
|---|---|
| Time of the build | one run of `opt` for the whole program, and one run of the linker. `--lto none` adds one run of `llc`, but the linker then does no LTO |
| Memory during the build | the whole program is in memory as one module, in one process. With full LTO, this includes the runtime |
| Size of the program | an inlined function has a copy at each place where it is called, up to the limit of 225. A function that is inlined everywhere, or that is never used, is left out |

A dev build does not run `opt`, so it is the better choice while you change your program often. [Chapter 21]({{% relref "21-performance" %}}) shows how to measure a release build.

In the source of the compiler: `llvm_run`, `run_opt` and `run_lto` in `src/antic/llvm_run.c` start `opt` and `llc`. `lto_mode` in `src/antic/driver.c` chooses the kind of link. `drop_unused` and `lto_level` in `src/antic/linker.c` write the options for the linker.
