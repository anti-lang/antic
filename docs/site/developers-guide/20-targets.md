---
title: "Targets"
description: "The six targets, --target and --cpu, the processor levels, cross-building, -g and debugging, the build id and what a release build does with LLVM."
summary: "The six targets, `--target` and `--cpu` with the processor levels, cross-building from any host, `-g` and debugging, the build id, and what a release build does with LLVM."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 200
tags: [compilers, programming-languages]
keywords: [targets, cross compilation, processor levels, cpu, debugging, build id, LLVM optimization]
---

A target is a kind of machine that a program runs on: an operating system with a processor architecture. Anti has six, and every one of them can build for the other five. This chapter shows how to build for another machine and how to choose which processors a program runs on. It also shows how to look inside a program with a debugger.

Each section opens with "In short": what it is for, an example and its cost. A learner needs the first two sections on the day a program goes to another system, and none of them before.

| You want to | Section |
|---|---|
| know which systems a program can run on | [The six targets](#the-six-targets) |
| build for another system | [--target and --cpu](#--target-and---cpu) and [Cross-building](#cross-building) |
| run on older processors, or use a newer one better | [The processor levels](#the-processor-levels) |
| stop a program at a line | [-g and debugging](#-g-and-debugging) |
| know which build a trace came from | [The build id](#the-build-id) |
| know what the optimizer does with a release build | [LLVM in a release build](#llvm-in-a-release-build) |

A processor level is a setting of the code generation inside one target, chosen with `--cpu`. The source stays the same for every target and level.

## The six targets

### In short

Anti builds for macOS, Linux and Windows, each on arm64 and x86_64. arm64 is the processor of an Apple Silicon Mac and of many small computers, and x86_64 that of most PCs. A program means the same on all six, since the types of the language have one size everywhere.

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

Three of the C types differ. `c.long` and `c.ulong` have 4 bytes on Windows and 8 elsewhere, and `c.wchar` has 2 on Windows and 4 elsewhere. Use them for a call into a C library alone, and `int` for your own numbers.

Cost: the source pays nothing for the choice. The size of the file differs, since a Linux program holds its own C library and the others use that of the system.

### Names, formats and C libraries

`antic --print-targets` prints the targets with the object format, the calling convention and the triple of each.

```text
target          format  convention      triple
linux-x86_64    ELF     System V AMD64  x86_64-unknown-linux-gnu
linux-arm64     ELF     AAPCS64         aarch64-unknown-linux-gnu
macos-x86_64    Mach-O  System V AMD64  x86_64-apple-macos
macos-arm64     Mach-O  Apple ARM64     arm64-apple-macos
windows-x86_64  COFF    Windows x64     x86_64-pc-windows-msvc
windows-arm64   COFF    Windows ARM64   aarch64-pc-windows-msvc
```

The name of a target is also the name of its directories in the runtime archive, `lib/<target>/` and `sysroot/<target>/`. `antic --print-host-target` prints the target antic runs on.

| Target | C library of a program | Linker | Default level |
|---|---|---|---|
| linux-x86_64 | musl, linked statically, with mimalloc as the allocator | `ld.lld` | `v3` |
| linux-arm64 | musl, linked statically, with mimalloc as the allocator | `ld.lld` | `armv8.0` |
| macos-x86_64 | libSystem of macOS 11.0 or later | `ld64.lld` | `v3` |
| macos-arm64 | libSystem of macOS 11.0 or later | `ld64.lld` | `armv8.5` |
| windows-x86_64 | `ucrtbase.dll`, through the import libraries of mingw-w64 | `lld-link` | `v3` |
| windows-arm64 | `ucrtbase.dll`, through the import libraries of mingw-w64 | `lld-link` | `armv8.2` |

A Linux program built with `--memory-checks` links against glibc 2.35 instead, as [chapter 12]({{% relref "12-memory" %}}) describes. So does one that imports `anti.graphics`, `anti.audio` or `anti.raylib`. `int` is 64 bits on all six targets. `c.long` is 32 bits on the two Windows targets and 64 bits on the other four. `c.wchar` is 16 bits on Windows and 32 on the others.

### The program of this chapter

The program of this chapter has one function per difference between the levels.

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

These are the files that a release build of `levels` gives, with antic 0.2.0 at the default level of each target.

| Target | Bytes of the program | What it brings along |
|---|---|---|
| linux-x86_64 | 254,952 | musl and mimalloc, and its symbol table |
| linux-arm64 | 279,264 | the same |
| macos-x86_64 | 53,632 | nothing of the C library, which macOS holds |
| macos-arm64 | about 91,400 | the same |
| windows-x86_64 | 38,912 | nothing of the C library, which `ucrtbase.dll` holds |
| windows-arm64 | 36,864 | the same |

The size on macos-arm64 moves by a few bytes with the length of the name of the program. The sizes of values, the heap blocks and the checks are the same on all six, apart from the three C types above. An atomic operation and the passing of a struct differ, and "The processor levels" below and [chapter 5]({{% relref "05-functions#the-calling-convention" %}}) count them.

Where it lives: the table of the targets is `infos` of `src/antic/target.c`, and the triples and data layouts of the LLVM text are in `src/antic/llvm_target.c`. `link_command` of `src/antic/linker.c` writes the link of each target.

## --target and --cpu

### In short

Two options say which machine a build is for. `--target` names the system and the architecture. `--cpu` names the oldest processor the program must run on. Leave both out while you work, since the default is the machine you sit at.

```sh
antic --target linux-x86_64 -o hello-linux hello.anti
anti build --release --target windows-x86_64
```

The first writes a Linux program from one file, and the second builds a project for Windows. Neither needs another machine or another installation.

A program for another target does not start on yours. Copy it to a machine of that kind and test it there.

Cost: one build per target. The result is the program that a build on that machine gives.

### The options

`--target <name>` chooses the target and `--cpu <level>` the processor level. `antic`, `anti build` and `anti run` take `--cpu`, and `antic` and `anti build` take `--target`. Without `--target` the build is for the host, and without `--cpu` it takes the default level of the target.

```sh
antic --target linux-arm64 --cpu armv8.2 -o levels levels.anti
anti build --release --target windows-x86_64
anti build --release --target all
```

`anti build --target all` builds for every target that `[targets]` of the manifest lists under `all`, which is all six by default. Each target gets a directory of its own, `build/<target>/<mode>/` and `dist/<target>/<mode>/`.

A name that antic does not know is refused before it reads the source.

| Command line | Message |
|---|---|
| `--target amiga-68k` | `antic: unknown target amiga-68k` |
| `--target linux-x86_64 --cpu armv8.2` | `antic: armv8.2 is no processor level of linux-x86_64` |
| `--cpu v4` on macos-arm64 | `antic: v4 is no processor level of macos-arm64` |

The next section holds what `--cpu` changes.

### What it costs

| Cost | Count |
|---|---|
| A target more in a dev build | every object once, since each target has its own directory and its own objects. The library files are written per target too, with the same bytes |
| A target more in a release build | one run of `opt` and one link |
| Another `--cpu` at the same target | every object again. The level stands in the key of an object and not in the path, so a switch back compiles them once more |
| The program | nothing. No code for a second target or level is in it |

Where it lives: `target_from_name` of `src/antic/target.c` and `cpu_from_name` of `src/antic/cpu.c` read the two names, and `driver_run` of `src/antic/driver.c` gives the refusals.

## The processor levels

### In short

Newer processors have instructions that older ones lack. A level says which ones a program may use. A higher level can make a program faster, and it leaves out older machines.

```sh
antic --cpu v1 --target linux-x86_64 -o hello-old hello.anti
```

This program runs on every x86_64 processor. Without `--cpu v1` it needs one of 2013 or later. A program that starts on an older machine than its level says so and ends.

```text
anti: this program needs a processor with AVX2 (x86-64-v3, 2013 or later)
```

Keep the default until a user has a machine that it refuses. Take a lower level then, and measure first whether a higher one helps your program at all.

Cost: one check of the processor at the start of a program. A level changes no size of a value. On arm64 the lowest level turns each atomic operation into a loop.

### What you know

GCC and Clang choose the instructions of a build with `-march`, as `-march=x86-64-v3`, and MSVC with `/arch:AVX2`. A program built that way stops with an illegal instruction on a processor that lacks one, at the first such instruction it reaches. Java compiles at run time for the processor it runs on. One class file then uses AVX2 where the machine has it and SSE2 where it does not.

### The feature

A level names a set of instructions. x86_64 has `v1`, `v2` and `v3`, the levels x86-64, x86-64-v2 and x86-64-v3 of the System V ABI. ARM64 has `armv8.0`, `armv8.2` and `armv8.5`.

| Level | Instruction sets beyond the level below | What antic writes with them |
|---|---|---|
| `v1` | SSE and SSE2 | scalar and vector floats in SSE registers |
| `v2` | SSE3, SSSE3, SSE4.1, SSE4.2, POPCNT, CMPXCHG16B | no instruction in the two functions below |
| `v3` | AVX, AVX2, BMI1, BMI2, FMA, F16C, LZCNT, MOVBE | the VEX forms of the float instructions |
| `armv8.0` | NEON and floating point | an atomic operation as a loop of exclusive load and store |
| `armv8.2` | LSE, half-precision arithmetic, the dot products | an atomic operation in one instruction |
| `armv8.5` | the extensions of ARMv8.3 to ARMv8.5, pointer authentication and BTI among them | the code of `armv8.2` in the two functions below |

`--cpu <level>` chooses the level of a build, and without it the build takes the default level of its target: `v3` on the three x86_64 targets, `armv8.0` on linux-arm64, `armv8.2` on windows-arm64 and `armv8.5` on macos-arm64. `antic --print-cpu-levels` prints the levels with their features and the default of each target. A level of the other architecture is refused, as "--target and --cpu" shows.

One level holds for the whole program. No form of the language gives one function a level of its own or tests a feature of the processor. The program of the first section has one function per difference between the levels.

The native libraries of the runtime archive are built once per target, at the default level. A program below that level that reaches one is refused at the link. A program that uses a pattern, built with `--target linux-x86_64 --cpu v1`, stops with this line.

```text
antic: anti.regex is built for x86-64-v3, this program targets v1
```

Every program checks the processor once at its start, in `main` of the runtime, before that function calls the `main` of the program. The check compares the level of the machine with the level of the runtime that was linked. A machine below that level ends the program with status 70 and one line.

macos-x86_64 defaults to `v3`, and Rosetta of macOS offers no AVX2. The default build of the program therefore stops under Rosetta, and the builds with `--cpu v1` and `--cpu v2` run.

```sh
antic --target macos-x86_64 -o levels levels.anti
./levels
```

```text
anti: this program needs a processor with AVX2 (x86-64-v3, 2013 or later)
```

| Level | Message of a machine below it |
|---|---|
| `v2` | `this program needs a processor with SSE4.2 (x86-64-v2, 2009 or later)` |
| `v3` | `this program needs a processor with AVX2 (x86-64-v3, 2013 or later)` |
| `armv8.2` | `this program needs an ARMv8.2 processor (Raspberry Pi 5, Apple Silicon, or later)` |
| `armv8.5` | `this program needs an Apple Silicon Mac` |

`v1` and `armv8.0` are the lowest level of their architecture and never refuse a machine. The check reads CPUID on x86_64 and asks the operating system on ARM64. Where a system has no query for a feature, the check assumes the level and lets the program start.

### How antic builds it

The level is a fact of the build, and the program carries it in three places. Each function of the LLVM module names the processor and its features in its attributes. llc then chooses the instructions the level has. The link takes the runtime compiled for the same level, from `lib/<target>/<level>/` of the runtime archive, with its bitcode for LTO beside it. A Linux target holds `libmimalloc.a` per level as well. The `main` of that runtime checks the processor before the program runs. A level changes no size of a value and no layout. The IR of antic and the library files are therefore the same at every level.

The release build at `v1` writes `blend` with the SSE forms.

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

- `subsd`, `mulsd` and `addsd` take two operands, and the second is also the destination.
- `blend` is exported, so its result takes the canonical NaN. `v1` has no blend instruction, so `cmpunordsd` makes a mask and `andpd`, `andnpd` and `orpd` choose by it.

At `v3`, the default of the three x86_64 targets, the same source gives the VEX forms.

```asm excerpt=levels target=linux-x86_64 mode=release
<blend>:
vsubsd %xmm0, %xmm1, %xmm1
vmulsd %xmm2, %xmm1, %xmm1
vaddsd %xmm1, %xmm0, %xmm0
vcmpunordsd %xmm0, %xmm0, %xmm1
vblendvpd %xmm1, (%rip), %xmm0, %xmm0
retq
```

- A VEX instruction takes three operands, the last one the destination.
- `vblendvpd` of AVX chooses the canonical NaN in one instruction, where `v1` took four.
- `blend` is a multiply and an add at `v3` as well. The LLVM text carries no flag that lets LLVM contract the two, so the FMA of the level does not fuse them. The result is the same on every level.

`tick` is `lock xaddq` on all three levels. `v2` gives the code of `v1` for both functions.

linux-arm64 defaults to `armv8.0`, where an atomic add is a loop.

```asm excerpt=levels target=linux-arm64 mode=release
<levels.tick>:
add x8, x0, #0x8
ldaxr x0, [x8]
add x9, x0, #0x1
stlxr w10, x9, [x8]
cbnz w10,
ret
```

- `ldaxr` loads the counter and marks the address as exclusive.
- `stlxr` stores the sum when no other thread wrote the address in between, and sets `w10` to 0 then.
- `cbnz` goes back to the load when the store failed.

At `armv8.2` the loop is one instruction.

```asm excerpt=levels target=linux-arm64 mode=release option=cpu-armv8.2
<levels.tick>:
mov w8, #0x1
add x9, x0, #0x8
ldaddal x8, x0, [x9]
ret
```

`ldaddal` adds `x8` to the word at `x9` and leaves the old value in `x0`. The target macos-arm64 writes the same instruction by default, since its level is `armv8.5`. `blend` is `fsub`, `fmul` and `fadd` on every ARM64 level.

Where it lives: the table and the defaults are in `src/antic/cpu.c`, and `src/antic/llvm_target.c` holds the attributes of each level. `anti_rt_cpu_check` and the messages are in `src/rt/cpu.c`, compiled once per level, and `src/rt/start.c` calls the check.

### What it costs

| Cost | Count |
|---|---|
| Bytes of a value | the same at every level. `antic -c` writes the same bytes for the module of this chapter at `v1` and at `v3` |
| The check at start | one call, once per run, in every build |
| `blend`, the arithmetic of floats | three instructions and the return at every level. `v3` writes the VEX forms of three operands |
| `tick`, an atomic add | x86_64: one `lock xaddq` at every level. ARM64: five instructions and the return at `armv8.0`, four of them a loop, and one `ldaddal` at `armv8.2` and `armv8.5` |
| The runtime archive | one runtime per target and level, three per target |
| Heap allocations, locks | none, at every level |

The choice of a level is a choice of the machines a program runs on. The default level runs on the machines its message at start names. These are x86-64-v3 of 2013 and later, every ARMv8 processor for linux-arm64, ARMv8.2 for windows-arm64 and Apple Silicon for macOS. The excerpts of this guide are of that level unless they name another. `v1` and `armv8.0` run on every processor of their architecture and pay a loop per atomic change on ARM64. A program for one known machine takes the highest level that machine has. The native libraries limit the choice: a program that imports `anti.regex`, the module over PCRE2, stays at the default level.

### Pitfalls

For a Java programmer:

- The level is chosen when the program is built. A program built for `v3` does not fall back to SSE2 on an older processor. It ends at its start with the message of the check.

For a C programmer:

- No function takes a level of its own and no code asks for a feature at run time, as `__builtin_cpu_supports` does. One level holds for the program and its runtime.
- `-march=native` has no counterpart. `--cpu` names one of the six levels.
- The FMA of `v3` does not fuse `a * b + c`, since antic lets LLVM contract nothing. The result is the same at every level.

For a C++ programmer:

- A level below the default refuses the native libraries at the link. A C++ library of one level can be linked into a program of another, and an Anti module of the native libraries cannot.
- An illegal instruction never comes from the level: the check at start ends the program before `main` with a message, on a machine below the level.

## Cross-building

### In short

Cross-building is building on one system for another, as a Windows program on a Mac. Anti needs no preparation for it. Name the target, or `all` for the six.

```sh
anti build --release --target all
```

Afterwards `dist/` has a directory per target with the program, its notice and its symbols archive. Send each user the one for their machine.

Two limits hold. A program of another system does not start on your machine. A program that uses a framework of Apple needs files that only a Mac can supply.

Cost: a whole build per target, and no network.

### What a package holds

A package builds for all six targets with no network and no tool of the host. It holds the runtime of every target and level, the native libraries of every target and the sysroot of every target. One command builds them all.

```sh
anti build --release --target all
```

Each target gets a directory `dist/<target>/release/` with the program, `NOTICE.txt` and `levels-symbols.zip`, the symbols archive of [chapter 18]({{% relref "18-the-tool" %}}). A Linux program is the largest, since it holds musl and mimalloc, and its notice names both.

| Target | Sysroot of the package |
|---|---|
| The two Linux targets | the headers and the static libraries of musl, and a second sysroot of glibc 2.35 |
| The two macOS targets | the headers of the C library, the text stub `libSystem.tbd` and the version of the SDK |
| The two Windows targets | the headers and the import libraries of mingw-w64 |

The frameworks of Apple are the one thing a package lacks. A program with a `link framework` line links on a Mac that has the SDK. On another host, `anti sdk import <bundle>` unpacks the stubs that `anti sdk export` packed on a Mac.

`anti run` builds for the host alone, so a cross-built program is copied to its target to run. `anti check --targets all` runs the front end once per target and reports an error that one target alone has.

### What it costs

| Cost | Count |
|---|---|
| `anti build --release --target all` | six builds, one after the other: `opt` and `lld` six times each. `llvm-strip` runs for the four targets of Linux and macOS, and `dsymutil` for the two of macOS |
| A second run with no change | none of the tools |
| Library files | the project's own are written once per target with the same bytes. A target needs no other source |
| `anti check --targets all` | the front end six times per file, and no machine code |

`anti check --targets all` is the cheaper form while you write. It finds a type that does not fit on one target. Only a run on the machine itself shows how the program behaves there.

Where it lives: `src/anti/build.c` loops over the targets, and `src/antic/driver_link.c` finds the runtime, the libraries and the sysroot of a target in the runtime archive.

## -g and debugging

### In short

A debugger stops a program at a line and shows how it got there. It needs to know which instruction belongs to which line, and `-g` puts that into the file. A dev build of `anti build` has it already.

```sh
anti build
lldb dist/macos-arm64/dev/levels
```

In the debugger, `breakpoint set -f levels.anti -l 12` stops at line 12, `run` starts the program and `bt` prints the calls that led there. The debugger cannot show the value of a variable, since the file does not describe them. A debugger for Java or C shows them, so do not look for them here.

To see a value, print it with `io.eprintln`. For a program that stops by itself, read the trace and the message first: a failed check names its file and line. For lost memory, use `anti run`.

Cost: bytes in the file and no instruction. For the program `levels` it is about 3,100 bytes on macos-arm64, where most of the information stays in the object. On linux-x86_64 the program is 636,816 bytes with `-g` and 254,952 without.

### What you know

GCC and Clang write DWARF with `-g`, and MSVC writes a PDB. The debug information of C and C++ holds the lines, the functions, the variables and the types. A debugger therefore prints a local by its name. Java keeps a table of lines and one of locals in each class file compiled with `-g`. A debugger reads them through the virtual machine that runs the program.

### The feature

`antic -g` writes the source position of every statement and one entry per function, and the link keeps the debug sections. `anti build` passes `-g` in dev mode and never in release mode. A release build of `anti build` writes the symbols archive instead, which [chapter 18]({{% relref "18-the-tool" %}}) describes.

The debug information holds lines and function names. It holds no variable, no parameter and no type.

lldb stops at a file and a line of a release build with `-g` and prints the frames by their Anti names. `levels.anti` holds the program of this chapter, whose `tick` returns at line 12. The line `//! name: levels` counts as the first.

```text
(lldb) breakpoint set -f levels.anti -l 12
Breakpoint 1: where = levels`levels.tick + 12 at levels.anti:12
(lldb) run
* thread #14, stop reason = breakpoint 1.1
    frame #0: 0x0000000100000980 levels`levels.tick at levels.anti:12 [opt]
(lldb) frame variable
error: no variable information is available in debug info for this compile unit
```

The thread is one of the pool, which took the job. In another run the main thread runs it itself, when its `join` comes first. `frame variable` has nothing to print.

`StackTrace.symbolize()` of [chapter 6]({{% relref "06-errors#error-origins-and-stack-traces" %}}) reads the same lines. In a build with `-g` it names the file and the line of each frame, and without it the function alone.

### How antic builds it

Lowering stamps each instruction it writes with the line of its statement, and the LLVM text carries the record as debug metadata beside the code. llc writes that metadata as the line table of the object, and the link keeps the sections that hold it. The instructions themselves are the same with and without the option.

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

- `!dbg` on the `define` line names the `DISubprogram` of the function, and `!dbg` on an instruction names a `DILocation` with its line.
- The compile unit names the language as C11, since DWARF has no code for Anti. A debugger then reads the unit with its C rules.
- A `DIFile` holds the path of a source under its search root and an empty directory. No path of the machine that compiled reaches the program.
- The `DISubprogram` holds the name of the function with its module, and that of an exported function without it. A copy of a generic is `app.List<int>.push` there, although its symbol escapes the brackets.

llc turns these nodes into a DWARF line table on ELF and Mach-O and into CodeView on COFF. On Mach-O the debug information stays in the objects beside the program: `levels.o`, and under LTO `levels.lto/0.arm64.lto.o`. ELF holds it in the program. A Windows link writes a PDB in every build, with `-g` and without it.

Where it lives: `src/antic/llvm_debug.c` writes the nodes, and `link_command` of `src/antic/linker.c` keeps or strips the sections: `-S` of `ld64.lld` and `--strip-debug` of `ld.lld` in a link without `-g`.

### What it costs

`-g` changes no instruction of the program. The debug map of a Mach-O program names each object by its absolute path. A longer name of the build directory therefore makes a larger file.

| Cost | Without `-g` | With `-g` |
|---|---|---|
| Instructions of the program | the plain build | the same |
| Bytes of the program | the plain build | the debug sections more |
| The build id | the id of the program | the same id, since the digest leaves the debug information out |
| Calls into the runtime, heap allocations, locks, checks | none added | none added |
| A dev object of `anti build` | always built with `-g` | the same |

`-g` costs bytes of the file and no time of the run. A dev build of `anti build` carries it for a debugger and for the stack traces of [chapter 6]({{% relref "06-errors" %}}). A release program ships without it, and its symbols archive holds the same link with the sections kept, so a trace of the shipped program resolves later. A release build with `-g` is the form for a session of a debugger in optimized code, where inlined calls show as frames marked `[inlined]`.

### Pitfalls

For a Java programmer:

- A debugger shows no local variable and no field of an object. `frame variable` has nothing to print, and a value is printed by the program itself.
- A breakpoint takes a file and a line. A line inlined into two places has two locations.

For a C programmer:

- The compile unit says C11, since DWARF has no code for Anti. An expression typed into the debugger follows the rules of C, on a program whose variables the debugger does not know.
- The path of a source in the debug information is the path under its search root, with an empty directory. A debugger finds the file from the directory it was started in, or through a source map such as `settings set target.source-map` of lldb.

For a C++ programmer:

- The name of a copy of a generic is `app.List<int>.push` in the debugger. The symbol of the object file escapes the brackets, `app.List$3cint$3e.push`, and a tool that reads the symbol table shows that form.
- No type is described, so the debugger prints no struct and no field.

## The build id

### In short

Each program carries a number that names its build. When a user sends a stack trace, that number says which of your builds it came from. `anti symbols` prints it for every program in a directory.

```sh
anti symbols inventory dist/macos-arm64/release
```

```text
present dist/macos-arm64/release/hello e4f5c70207f54bce27b1cfe4938354ee9d5c276ecb4a6003cc5ade51623592f4
```

You do nothing for it. The same source gives the same number again, and a changed program another one. Use the version in `anti.toml` for people, and the build id to match files.

Cost: one line of the notice in the program, and one digest at the link.

### The inputs of the id

The build id of a program or a shared library is a SHA-256, written as 64 lowercase hex digits. The link computes it from these inputs.

- The LLVM text of the module that links.
- Every object file the command line adds.
- The runtime library of the target and the level.

The digest leaves these out.

- The licence notice, since the notice holds the id.
- Every path, so that two links of one program in two directories carry one id.
- What `-g` added to the text: each `!dbg` and the metadata nodes of the debug information.

The id stands in the notice of the program, as the line `build <id>` after the begin marker `ANTI_LICENSES_BEGIN`. Two links of one source carry one id, in any directory, with `-g` or without it. Another target gives another id.

A change of the source or of the runtime library gives another id, and so does a compiler that writes another LLVM text.

The id ties a trace to the symbols of its build. A raw stack trace prints one `module` line per loaded binary with its id. `anti symbols` matches each id to a symbols archive, as [chapter 18]({{% relref "18-the-tool" %}}) shows. `-g` does not change the id, so a trace of a stripped release program resolves against the archive of the same build.

### What it costs

| Cost | Count |
|---|---|
| The program | the line `build <id>`, 71 bytes of read-only data |
| The link | one SHA-256 over the inputs above |
| The run | none, until a stack trace is printed, which reads the id of each module it names |

Where it lives: `build_id` and `identified_notice` of `src/antic/driver.c`, with the spans of the debug information from `src/antic/llvm_debug.c`. At run time `anti_rt_module_at` of `src/rt/platform_posix.c` and `src/rt/platform_windows.c` finds the module of an address, and `module_id` of `src/rt/trace.c` reads its id.

## LLVM in a release build

### In short

In a release build, LLVM reworks your program before it becomes instructions. It puts small functions into their callers, computes what is known and removes what has no effect. In a loop it may add four numbers or more with one instruction. You write the clear form, and the tools find the short one.

The default is the strongest setting, and there is no level to choose. One option remains.

```sh
antic -o levels levels.anti
antic --lto none -o levels levels.anti
```

The first improves the program and the runtime as one piece and gives about 91,400 bytes on macos-arm64. The second leaves the runtime as it is and gives about 96,700. Take `--lto none` to look at the code of your program alone, as the excerpts of this manual do.

Cost: time of the build and none of the run. Each release build passes the whole program through `opt` and the link.

### The pipeline

The code of such a build passes through `opt` and then through either `llc` or the LTO of `lld`, all three of the pinned tools. [Chapter 2]({{% relref "02-how-antic-works" %}}) describes the passes of antic that come before them.

| Build | `opt` | Code generation | Link |
|---|---|---|---|
| Dev | not run | `llc -O1` per module | objects |
| Release, `--lto full`, the default | `lto-pre-link<O3>` | the LTO of `lld` at `--lto-O3` | bitcode of the program and of the runtime, as one module |
| Release, `--lto none` | `default<O3>` | `llc -O2` | objects |

Every release pipeline runs with `-inline-threshold=225`, in `opt` and in the LTO of `lld`. `lld-link` takes the level as `/opt:lldlto=3`. Under full LTO the runtime is part of the one module that LLVM compiles. A call of a runtime function is then inlined like a call of a function of the program.

A library of `--lib` and a link with `--linker platform` take no LTO. A build with `--memory-checks` takes it only when `--lto full` is given, and never for macOS. Without LTO each of them uses objects, as `--lto none` does.

The function attributes carry the level into LLVM. The module of the release build names the processor of `v3`.

```llvm excerpt=levels target=linux-x86_64 mode=release
"target-cpu"="x86-64-v3"
```

llc and the linker add these steps in both modes.

| Step | Option | Effect |
|---|---|---|
| A section per function and per datum, on ELF and COFF | `-function-sections`, `-data-sections` | the link drops what nothing reaches |
| Dropped code | `--gc-sections`, `-dead_strip`, `/OPT:REF` | no function or datum that the program never reaches is in it |
| Folding of identical code | `--icf=safe`, `/OPT:SAFEICF`, with the table `-addrsig` writes | two functions with the same code share one copy, unless the program takes the address of either |
| Alignment of functions on ARM64, in a link of objects | `-align-all-functions=4` | every function starts on a 16-byte boundary |

### What it costs

| Cost | Count |
|---|---|
| The build | one run of `opt` over the whole program and one link. `--lto none` adds one run of `llc` and leaves the LTO out of the link |
| Memory of the build | the program, and under full LTO the runtime with it, as one module in one process |
| The program | an inlined function stands once per call site, up to the threshold of 225. A function that is inlined everywhere, or never reached, is gone |

A dev build runs no `opt`, so it is the form for a program that changes often. [Chapter 21]({{% relref "21-performance" %}}) shows how to measure a release build.

Where it lives: `llvm_run`, `run_opt` and `run_lto` of `src/antic/llvm_run.c` start `opt` and `llc`, and `lto_mode` of `src/antic/driver.c` chooses the kind of link. `drop_unused` and `lto_level` of `src/antic/linker.c` write the options of the link.
