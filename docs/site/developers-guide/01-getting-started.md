---
title: "Getting started"
description: "Installing the package of Anti, the first programs, reading input and arguments, a project, dev and release builds and where the files go."
summary: "The package per platform and its one-command install, antic and anti, a first program, programs that read their input and their arguments, a project with a test, the dev and the release mode and the directories an install and a build write."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 10
tags: [compilers, programming-languages]
keywords: [install, package, antic, anti, hello world, standard input, arguments, dev build, release build]
---

This chapter puts Anti on your machine and shows how a program is built, started and delivered. You write a program in one file, then a project of more files.

You need the first five sections to start. The rest is there to look things up when a question comes.

| You want to | Section |
|---|---|
| install Anti and start a first program | [Hello](#hello) |
| understand a message of the compiler | [A first mistake](#a-first-mistake) |
| read what a user types, or a file | [Reading input](#reading-input) |
| read the words after the name of a program | [Reading arguments](#reading-arguments) |
| write a program of more than one file | [A project](#a-project) |
| know which files a build writes | [anti build and anti run](#anti-build-and-anti-run) |
| choose between a dev build and a release build | [Dev and release](#dev-and-release) |
| look up an option of the compiler or a command of the tool | [antic and anti](#antic-and-anti) |
| know what you installed, install by hand or remove it | [The package](#the-package) |
| find a file on your disk | [File locations](#file-locations) |

Anti installs as one package per platform, with one command and no other download. The package holds the compiler `antic`, the tool `anti` and everything a build needs for all six targets. A target is an operating system with a processor, such as `macos-arm64`.

## Hello

Install first. One command does it, and it needs no compiler and no administrator. On macOS and Linux it uses `curl`, `tar` and `openssl`, and stops with a message when `openssl` is missing.

On macOS and Linux:

```sh
curl -fsSL https://anti-lang.com/install.sh | bash
```

On Windows, in PowerShell:

```powershell
irm https://anti-lang.com/install.ps1 | iex
```

Open a new terminal and ask for the version. An answer shows that the install works.

```sh
antic --version
```

You now have two programs. `antic` is the compiler, which takes one source file and writes one executable. `anti` is the tool that builds a project of more files. `antic` makes a release program unless you say otherwise, and such a program leaves out the checks that find your mistakes. While you learn, use a [project](#a-project) and `anti run`, which stops at a mistake and names the line.

The first program is one file, `hello.anti`.

```anti
//! name: first
import anti.io;

fn main() -> int
{
	io.println("hello");
	return 0;
}
```

```text output
hello
```

`import anti.io;` makes the module `anti.io` reachable under its last segment, `io`. `main` returns an `int`, which becomes the exit status of the program. The shell keeps that number: 0 says that all went well, and any other number that something failed. macOS and Linux keep the low 8 bits of it, so stay between 0 and 255. A `//` comment runs to the end of its line.

One source file is one module. An item of a module is private to its module unless it is marked `pub`. [Chapter 18]({{% relref "18-the-tool" %}}) holds the rules of modules, imports and visibility.

Save the file and build it.

```sh
antic hello.anti
./hello
```

The first command writes the executable `hello` and the object `hello.o` beside the source, and the second prints `hello`. antic builds for every target from any machine, so `antic --target linux-x86_64 -o hello-linux hello.anti` writes the same program for Linux.

The result is a program of the machine. It needs no Anti on the machine that runs it, and no other file.

## A first mistake

Everybody gets messages from a compiler, so meet one now. Give a number a text as its value.

```anti refused
//! error: expected `int`, found `str`
let count: int = "three";
```

In a file `bad.anti` whose fifth line holds that declaration, antic prints one line and writes no program.

```text
bad.anti:5:19: error: expected `int`, found `str`
```

Read it from the left: the file, the line, the column, and what is wrong there. This line expected a whole number and found a text. Fix the first error, build again and read the next one, since one mistake may cause more messages.

## Reading input

A program often works on text that a user types. The shell can also hand it a file, with `<`, or the output of another program, with `|`. All three arrive at the standard input, and `io.read_line()` reads it line by line. The next program adds the numbers it reads, one per line.

```anti
//! name: total
import anti.io;
import anti.text;

fn main() -> int
{
	let total = 0;
	while true do {
		let got = io.read_line() catch fatal;
		let line = got else {
			break;
		};
		let n = text.parse_int(line) catch e {
			io.eprintln(f"skipped: {e.message}");
			yield 0;
		};
		total += n;
		delete(line);
	}
	io.println(f"the sum is {total}");
	return 0;
}
```

```text input
3
4
10
```

```text output
the sum is 17
```

The first block below the program is its input, and the second is what it prints.

`let` declares a variable and takes its type from the value. Five lines of the loop are new.

- `while true do { }` runs until a `break`. The condition of a `while` ends with the word `do`.
- `io.read_line()` may fail, so the call carries `catch`. `catch fatal` ends the program with the text of the error.
- It gives the next line, or `none` at the end of the input. Its type is `?str`, and `let line = got else { break; };` takes the `str` out of it or leaves the loop.
- `text.parse_int` fails on a text that is no number. The block after `catch e` prints the message of the error `e` to the standard error and yields 0 in place of the number.
- The line is heap memory that the program now owns. `delete(line)` frees it.

The part `{total}` of the text `f"..."` prints the value of the variable. Run the program with `./total < numbers.txt`, or type the numbers and end them with Control-D.

[Chapter 6]({{% relref "06-errors" %}}) describes `catch`, [chapter 7]({{% relref "07-optionals" %}}) `none` and [chapter 12]({{% relref "12-memory" %}}) `delete`.

## Reading arguments

The words after the name of a program are its arguments, as `Ada` and `Grace` in `greet Ada Grace`. Use them for what changes from run to run, such as the name of a file.

A `main` with a parameter of type `[]str` gets the command line. A `[]str` is a slice, a row of texts that knows its length. The first element is the name of the program. A third form, `fn main(args: []str, env: []str) -> int`, also gets the environment, one text such as `HOME=/home/ann` per variable.

```anti
//! name: greet
import anti.io;

fn main(args: []str) -> int
{
	if args.len < 2 {
		io.println("usage: greet <name>...");
		return 0;
	}
	for name in args[1..args.len] {
		io.println(f"hello, {name}");
	}
	return 0;
}
```

```text output
usage: greet <name>...
```

`args[1..args.len]` is the part of the slice without its first element, and `for` walks it. `./greet Ada Grace` prints two lines.

```text
hello, Ada
hello, Grace
```

[Chapter 14]({{% relref "14-files-time-system" %}}) shows `anti.args`, which reads options such as `--jobs 4`.

The examples of the chapters that follow often leave `main` out. To run one, put its statements into the `main` of your own file, and its imports on top.

## A project

A project is a directory with a manifest, which names the package, and the sources under `src/`. Make one as soon as a program has a second file, a test or a library to use. The tool then knows which files belong together, and compiles again only what changed.

`anti new` takes a package name, which is a module path of at least two segments of lowercase letters, digits and `_`. The directory takes the last segment.

```sh
anti new com.example.hello
cd hello
anti run
```

`anti new` writes the manifest `anti.toml` and the source `src/com/example/hello.anti`. The source has a doc comment of the module on top, a function that gives the text, and a `tests` block that `anti test` runs. The manifest names the package and its version.

```toml
[package]
name = "com.example.hello"
version = "0.1.0"
```

A second module of the project goes into a file of its own. A `tests` block at its end holds functions that `anti test` runs.

```anti
//! name: sums
/// The sum of the numbers from 1 to `n`.
pub fn sum_to(n: int) -> int
{
	let total = 0;
	for i in 1..n + 1 {
		total += i;
	}
	return total;
}

tests
{
	fn counts_the_last_number()
	{
		let sum = sum_to(3);
		assert(sum == 6);
	}
}
```

Saved as `src/com/example/sums.anti`, it is the module `com.example.sums`, which `hello.anti` reaches with `import com.example.sums;` as `sums.sum_to(3)`. `anti test` runs the tests of every module of the project.

```text
ok com.example.hello.greets
ok com.example.sums.counts_the_last_number
anti test: 2 tests in 2 modules, 0 modules failed
```

A range `1..n` stops before `n`. With it in place of `1..n + 1` the test fails and names the line of the assertion. [Chapter 19]({{% relref "19-tests" %}}) describes tests.

## anti build and anti run

While you write a program, use `anti run`. It builds the program, starts it and watches how it uses memory. Use `anti build` when you want the file and no run, and `anti build --release` for the file that you give to others.

`anti build` reads `anti.toml` of the current directory and builds the project for the host in dev mode. `anti run` does the same with the memory checks of [chapter 12]({{% relref "12-memory" %}}) on, and then runs the program. A heap block that the program loses ends the run with a report and the status 1. `anti run --no-memory-checks` builds the program that `anti build` builds.

A dev build of `com.example.hello` on macos-arm64 writes these files.

| File | Contents |
|---|---|
| `anti.lock` | the resolved version of every dependency |
| `build/macos-arm64/dev/lib/com/example/hello.antl` | the library file of the module |
| `build/macos-arm64/dev/obj/anti/io.o` | the dev object of `anti.io`, one per module the program reaches |
| `build/macos-arm64/dev/hello.o` | the object of the module with `main` |
| `build/macos-arm64/dev/hello` | the linked program |
| `dist/macos-arm64/dev/hello` | the program, copied for delivery |
| `dist/macos-arm64/dev/NOTICE.txt` | the licence notice of what the program links |

The library file and each object under `obj/` have a file with the suffix `.key` beside them, which names everything the compile read. The program has `hello.key` and `hello.links` beside it for the same purpose. A build compiles a module again only when its key changes. [Chapter 18]({{% relref "18-the-tool" %}}) describes the keys, the manifest and the lock file.

`build/` is disposable, and `dist/` holds what a user runs.

`anti build --release` writes `build/macos-arm64/release/` and `dist/macos-arm64/release/` in the same way. Its `dist/` also holds `hello-symbols.zip`, the symbols archive of the program. A release program carries no debug information, and the archive holds what turns the addresses of a stack trace into names and lines. The option `--target <name>` builds for another target and `--target all` for all six.

## Dev and release

You build a program in one of two ways. A dev build helps you find mistakes. It tests every index, every sum of an `int` and every `assert` while the program runs, and stops at the first that is wrong. A release build is for speed. It leaves those tests out and lets the compiler rework the whole program. Work in dev, and measure and deliver in release.

A build has one of two modes. `anti build` and `anti run` take dev mode unless `--release` is given. `antic` takes release mode unless `--dev` is given. So an index past the end stops a program under `anti run`, and may pass without a word in one that `antic` made.

| | Dev | Release |
|---|---|---|
| Compiles | each file on its own, and only the changed ones again | the whole program at once |
| Checks | overflow, bounds, division, shifts and conversions stop the program with a message | dropped |
| `assert` | checked | dropped |
| Memory checks | on in `anti run` and `anti test`, off in `anti build` unless `--memory-checks` is given | none under `anti`. `antic --memory-checks` builds them in |
| Optimization | little, so that each line keeps its own instructions | all of it, over the whole program |
| A warning | is printed | is an error |
| Debug lines under `anti build` | on, as `-g` | off, with a symbols archive beside the program |

The program below multiplies past the range of an `int`. One factor comes from the command line, so the compiler cannot compute the product.

```anti
//! name: grow
import anti.io;

fn grow(n: int) -> int
{
	return n * 4611686018427387904;
}

fn main(args: []str) -> int
{
	if grow(args.len + 1) < 0 {
		io.println("the product wrapped");
	}
	return 0;
}
```

```text output
the product wrapped
```

The output above is the release build. `args.len` is 1 without arguments, and 2 times 2 to the power 62 is one past the largest `int`. The release build wraps to the least `int`, which is negative.

A dev build of the same program stops at the multiplication. It writes a trap with the two factors, the file, the line and the column to the standard error and aborts. As the module `com.example.grow` of a project, `anti run` prints this line first. The raw addresses of the calls follow.

```text
trap: overflow in *: left 2, right 4611686018427387904 at com/example/grow.anti:5:9
```

To see what a variable holds, print it with `io.eprintln`. A [debugger]({{% relref "20-targets#-g-and-debugging" %}}) stops at a line and shows the calls that led there, and it shows no variables.

Cost: the checks of a dev build are a test and a branch each. On macos-arm64 the project `hello` gives a file of about 75 KB in dev mode and 51 KB in release mode. A release build compiles the whole program again after each change, and a dev build only the modules that changed.

[Chapter 3]({{% relref "03-values" %}}) lists every check, and [chapter 2]({{% relref "02-how-antic-works" %}}) shows the code of both modes for one function.

## antic and anti

The tables of this section are for looking up. `antic -o` and the four commands `anti new`, `anti run`, `anti test` and `anti build` are enough for a long time.

`antic` is the compiler. It takes one source file and writes one executable, and it reads no project file.

```sh
antic [options] <file.anti> [<library.antl>...] [<object.o> <archive.a>...]
```

| Option | Effect |
|---|---|
| `-o <file>` | the output. Without it the output is the input without `.anti` |
| `--dev` | dev mode. Release mode is the default of `antic`. It compiles one module, and the link needs the dev objects of every library module that the program uses. A program that prints an `f"..."` uses `anti.lang` as well, although no line imports it. A project under `anti` makes them for you |
| `--target <name>` | compile and link for that target. The host is the default |
| `--cpu <level>` | the processor level. [Chapter 20]({{% relref "20-targets" %}}) lists the levels |
| `-S` | stop after writing the assembly text |
| `-c` | write the library file `<file>.antl` of the module and stop |
| `-I <dir>` | a search root. An `import a.b;` reads the library file `a/b.antl` under it, and an input `a/b.anti` under it has the module path `a.b` |
| `-g` | write the source positions and keep the debug sections |

`antic --help` prints the options. An `import` resolves in one of three places: a library file on the command line, a library file under a search root, or `std/` of the package. A search root finds no source file, so a module of your own is compiled with `-c` first.

| Exit status of antic | Meaning |
|---|---|
| 0 | the output is written |
| 1 | antic refused the program, or a step of the build failed |
| 2 | antic refused the command line |
| 70 | memory ran out |

`anti` is the tool for a project. It reads the manifest `anti.toml` and resolves the dependencies. It compiles through the driver of antic, which is linked into `anti`, and starts no `antic` process.

| Command | Effect |
|---|---|
| `anti new <name>` | write a starter project |
| `anti build` | resolve, fetch and compile the project |
| `anti run` | build for the host, then run the program with the arguments after `--` |
| `anti test` | compile and run the `tests` blocks of the project or of the given files |
| `anti check` | run the front end and the formatting check |
| `anti fmt` | write every source in the canonical form |
| `anti doc` | write the documentation pages of the modules |
| `anti bind` | write a binding module from a C header |
| `anti license` | print the licence notice of the package, a project or a binary |
| `anti symbols` | collect and read the symbols archives of a deployed program |
| `anti sdk export`, `anti sdk import` | pack and unpack the stubs of Apple's SDK |

[Chapter 18]({{% relref "18-the-tool" %}}) describes each command. `anti --help` prints the options of all of them.

## The package

You need this section to deliver a program for another system, to install on a machine without the script, or to remove Anti.

A release of Anti has six packages, one per platform, named `anti-<version>-<target>.tar.xz`. The targets are `macos-arm64`, `macos-x86_64`, `linux-arm64`, `linux-x86_64`, `windows-arm64` and `windows-x86_64`.

Each package is complete on its own. It builds programs for all six targets with no network and no C compiler on the machine.

| Path in the package | Contents |
|---|---|
| `bin/` | `antic`, `anti` and the pinned LLVM tools, `opt`, `llc`, `lld` and `llvm-ar` among them |
| `std/` | the standard library, one library file per module |
| `lib/<target>/<level>/` | the runtime of each target and processor level, as objects and as bitcode |
| `lib/<target>/` | the native libraries of each target |
| `lib/c-names.txt` | the names of C that the runtime calls, which no `export fn` may have, and those of each native library |
| `include/` | the headers of the native libraries |
| `sysroot/` | the C library and the system libraries of each target |
| `licenses/` | the licence text of each component and `sources.txt`, the record of its upstream source |
| `LICENSE`, `VERSION` | the licence of Anti and its version |

A library file, `<module>.antl`, is the compiled form of one module: its public interface and its code in the IR of antic. A processor level is the instruction set a build assumes, such as `x86-64-v3`. [Chapter 20]({{% relref "20-targets" %}}) lists the levels.

The frameworks of Apple are the one thing a package lacks, since their licence allows no redistribution. A program that names one with `link framework` needs the stubs that `anti sdk export` packs on a Mac and `anti sdk import` unpacks on any host.

### What the installer does

The installer runs these steps. Without `ANTI_VERSION` it first asks GitHub for the newest version.

1. It downloads the package of the host and `SHA256SUMS` from the GitHub release of the version.
2. It downloads `SHA256SUMS.sig` from anti-lang.com and checks it against the public key the installer carries.
3. It checks the SHA-256 of the package against the manifest.
4. It unpacks the package into the data directory of the user, and writes the marker `.anti-install` there. When an install is there already, it asks before it replaces it.
5. It runs `antic --version` and `anti --version` of the package as the check of the install.
6. It copies the two programs into the bin directory of the user and offers to add that directory to the `PATH`.

A missing or wrong signature stops the install before anything is unpacked. The installer runs no CMake, compiles nothing and writes nothing outside the profile of the user.

| Setting | Effect |
|---|---|
| `--arm`, `--intel` | take the package of that processor, which a machine with emulation runs. On a machine of the other processor the installer prints the path of the programs and puts nothing on the `PATH` |
| `ANTI_ARCH` | `arm64` or `x86_64`, the same choice as the two options |
| `ANTI_VERSION` | install that version. The default is the newest release |
| `ANTI_HOME` | install everything under one directory, the two programs included. The installer prints their path and leaves the `PATH` alone |
| `ANTI_REPLACE`, `ANTI_PATH` | answer the two questions of the installer with `yes` or `no` |

An option follows `bash -s --`, as in `curl -fsSL https://anti-lang.com/install.sh | bash -s -- --intel`. In PowerShell `iex` passes no option, so set `$env:ANTI_ARCH = "x86_64"` before the command.

### Install by hand

The same steps as commands, for version 0.2.0 on macos-arm64. The two `openssl` lines are the signature check of the installer.

```sh
package=anti-0.2.0-macos-arm64.tar.xz
release=https://github.com/anti-lang/antic/releases/download/v0.2.0
curl -fsSLO $release/$package
curl -fsSLO $release/SHA256SUMS
curl -fsSLO https://anti-lang.com/downloads/anti/0.2.0/SHA256SUMS.sig
curl -fsSLO https://anti-lang.com/keys/release.pem
openssl dgst -sha256 -binary -out SHA256SUMS.sha256 SHA256SUMS
openssl pkeyutl -verify -pubin -inkey release.pem -in SHA256SUMS.sha256 -sigfile SHA256SUMS.sig
shasum -a 256 --ignore-missing -c SHA256SUMS
mkdir -p ~/.local/share ~/.local/bin
tar -xJf $package -C ~/.local/share
cp ~/.local/share/anti/bin/antic ~/.local/share/anti/bin/anti ~/.local/bin/
antic --version
anti --version
```

Linux spells the digest check `sha256sum --ignore-missing -c SHA256SUMS`. The last two commands print `antic 0.2.0` and `anti 0.2.0`. They find the programs when `~/.local/bin` is on your `PATH`.

The packages and `SHA256SUMS` stand on GitHub, and the signature and the key on anti-lang.com. A forged release therefore needs both hosts.

### Uninstall

The uninstaller asks first, and `ANTI_REMOVE=yes` answers it. It removes the data directory, the two programs and the `PATH` entry that the installer wrote. It refuses a directory that holds no marker of the installer. An install by hand has no marker, so remove its directory and the two programs yourself.

```sh
curl -fsSL https://anti-lang.com/uninstall.sh | sh
```

```powershell
irm https://anti-lang.com/uninstall.ps1 | iex
```

## File locations

Three places on your disk belong to Anti: the two programs, the package and a cache of what the tool fetched. Everything else that a build writes stands inside your project.

An install follows the conventions of the platform and writes inside the profile of the user alone.

| | macOS and Linux | Windows |
|---|---|---|
| `antic` and `anti` | `$XDG_BIN_HOME`, or `~/.local/bin` | `%LOCALAPPDATA%\Programs\anti\bin` |
| The package | `$XDG_DATA_HOME/anti`, or `~/.local/share/anti` | `%LOCALAPPDATA%\anti` |
| The cache of fetched library files | `$XDG_CACHE_HOME/anti`, or `~/.cache/anti` | `%LOCALAPPDATA%\anti\cache` |

`antic` and `anti` find the package in two places, in this order. The first is the directory above the `bin/` they stand in, which is the package itself before it is installed. The second is the data directory of the table. `--runtime <dir>` names another.

A build writes inside the project alone.

| Path | Written by | Contents |
|---|---|---|
| `anti.lock` | `anti build` | the resolved dependencies |
| `build/<target>/<mode>/` | `anti build` | library files, objects and the linked program |
| `dist/<target>/<mode>/` | `anti build` | the program, `NOTICE.txt` and in release mode the symbols archive |
| `<output>` and `<output>.o` | `antic` | the executable and its object, beside each other |

Where it lives: `tools/install.sh` and `tools/install.ps1` are the installers. `tools/pack-anti.cmake` lays a package out. `src/antic/userdirs.c` holds the directories and `src/antic/main.c` the options of antic. `src/anti/build.c` holds `anti build` and `anti run`, and `src/anti/project.c` holds `anti new`.
