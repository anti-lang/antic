---
title: "The package"
description: "What an installed package of Anti holds: the tools, the runtime of six targets, the sysroots, the standard library and the licence texts."
summary: "The directories of an installed package and what antic reads from each: the LLVM tools, the runtime per target and level, the native libraries, the standard library, the sysroots and the licence texts."
date: 2026-09-13T22:32:00+02:00
lastmod: 2026-12-23T12:00:00+01:00
draft: true
weight: 270
tags: [compilers, programming-languages]
keywords: [package, runtime, static library, sysroot, musl, licence notice, cross compilation]
---

A package of Anti builds a program for any of the six targets with nothing beside it. It downloads nothing after the install and calls no compiler or linker of the machine. This page describes its directories. [Chapter 1]({{% relref "/developers-guide/01-getting-started#file-locations" %}}) says where the install puts it.

## Directories

| Directory | Holds |
|---|---|
| `bin/` | `antic` and `anti`, with the LLVM tools they run: `opt`, `llc`, `lld` under the name of each format, `llvm-ar` and the readers of object files |
| `lib/<target>/<level>/` | the runtime of Anti, `libanti_rt.a` or `anti_rt.lib`, one for each target and processor level |
| `lib/c-names.txt` | the names of the C functions that the runtime calls on any target, which no `export fn` may have, and those that raylib, miniaudio and PCRE2 call, for a program that links them |
| `lib/<target>/` | the native libraries that a module of the standard library binds, such as PCRE2 and raylib |
| `include/<library>/` | the headers of those libraries, for a C program and for `anti bind --clang` |
| `std/` | the standard library, one library file per module for all targets |
| `sysroot/<target>/` | what the linker needs of the system of each target |
| `licenses/` | the licence text of every component, and `sources.txt` with the source of each |

antic takes the directory above its own executable as the package. `--runtime <dir>` names another. A tool that is missing from `bin/` is refused with its path, and antic looks for it nowhere else.

## The runtime

The runtime is a small C library. It holds the start of a program, the checks of a dev build, the threads, the standard streams and the files. A program links the one of its target and its level. Beside each library stands the same code as LLVM bitcode. A release build takes that one, so LLVM optimises the program and the runtime together.

`anti_rt_object_checks.o` stands beside the library as well. It is the part of the runtime that reads objects, compiled with the checks of `--memory-checks`. `libanti_rt_checks.a` holds the files that read text and JSON and hand a text to PCRE2, with the same checks. A program built with that option links the two before the library, and no other program links them.

A level is chosen with `--cpu`, as [chapter 20]({{% relref "/developers-guide/20-targets" %}}) describes. The native libraries exist at the default level of each target alone. A program below that level that uses one is refused at the link.

## Sysroots

| Target | Contents |
|---|---|
| `linux-x86_64`, `linux-arm64` | the headers and the static library of musl, and glibc 2.35 for a build with `--memory-checks` |
| `macos-x86_64`, `macos-arm64` | the headers of the C library and the text stub of `libSystem` |
| `windows-x86_64`, `windows-arm64` | the headers of mingw-w64 and the import libraries of the system DLLs |

A Linux program links musl statically, with mimalloc as its allocator. It runs on any distribution and needs no library there.

The frameworks of Apple are the one thing a package lacks. A program that names one with `link framework "Name";` links on a Mac with the SDK. On another host it takes the stubs that `anti sdk export` packed on a Mac and `anti sdk import` unpacked.

## Licences

A program carries the notice of what it links, and `anti build` writes the same text as `NOTICE.txt` beside it. [The build tool]({{% relref "/build-tool#licences" %}}) describes both.

| Component | Licence | What a shipped program owes |
|---|---|---|
| The runtime and the standard library | 0BSD | nothing |
| musl and mimalloc, in a Linux program | MIT | the copyright notice |
| musl, in a program that uses `anti.math` or `anti.graphics` | MIT | the copyright notice, on every target |
| PCRE2, in a program that uses a pattern | BSD 3-clause with an exception | the copyright notice |
| raylib, in a program that uses `anti.graphics` or `anti.audio` | Zlib and MIT | the copyright notice of its MIT parts |
| miniaudio, in the same programs | Unlicense or MIT-0 | nothing |
| compiler-rt | Apache 2.0 with LLVM exceptions | nothing, by the exception for compiled code |
| The LLVM tools | Apache 2.0 with LLVM exceptions | nothing. They build the program and are no part of it |

`NOTICE.txt` holds each notice that the table asks for. The table records how the texts read and gives no legal advice.
