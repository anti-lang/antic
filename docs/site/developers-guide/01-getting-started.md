---
title: "Getting started"
description: "How to install Anti, write your first programs, read input and arguments, set up a project and choose between a dev build and a release build."
summary: "How to install Anti with one command, and how to write and run a first program. Programs that read input and arguments, a project with a test, the difference between a dev build and a release build, and where all files are stored on your disk."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 10
tags: [compilers, programming-languages]
keywords: [install, package, antic, anti, hello world, standard input, arguments, dev build, release build]
---

In this chapter you install Anti and write your first programs. You start with a program in one file. After that you make a project with more than one file, and you learn how to build a program that you can give to others.

Read the first five sections to get started. The other sections are for later, when you have a question.

| You want to | Section |
|---|---|
| install Anti and run a first program | [Install Anti and run a first program](#install-anti-and-run-a-first-program) |
| understand an error message of the compiler | [Reading an error message](#reading-an-error-message) |
| read what a user types, or the contents of a file | [Reading input](#reading-input) |
| read the words that a user types after the name of your program | [Reading arguments](#reading-arguments) |
| write a program with more than one file | [A project](#a-project) |
| know which files a build creates | [anti build and anti run](#anti-build-and-anti-run) |
| choose between a dev build and a release build | [Dev builds and release builds](#dev-builds-and-release-builds) |
| look up an option of the compiler or a command of the tool | [antic and anti](#antic-and-anti) |
| know what is installed, install Anti by hand or remove it | [The package](#the-package) |
| find a file on your disk | [File locations](#file-locations) |

You install Anti with one command, which downloads one package. There is a package for each platform. It contains the compiler `antic`, the tool `anti` and everything else that you need to build programs.

With this one package you can build programs for six targets. A target is an operating system together with a type of processor. For example, `macos-arm64` is a Mac with an Apple processor.

## Install Anti and run a first program

First install Anti. You need no other compiler and no administrator rights. On macOS and Linux the installer uses the programs `curl`, `tar` and `openssl`. If `openssl` is missing, it stops with a message.

On macOS and Linux, run this command in a terminal:

```sh
curl -fsSL https://anti-lang.com/install.sh | bash
```

On Windows, run this command in PowerShell:

```powershell
irm https://anti-lang.com/install.ps1 | iex
```

Then open a new terminal and ask for the version. If you see a version number, Anti is installed.

```sh
antic --version
```

You now have two programs:

- `antic` is the compiler. You give it one source file, and it makes an executable. An executable is a file that the computer can run.
- `anti` is the tool for projects. It builds, runs and tests a program that consists of one or more files.

While you learn, use a [project](#a-project) and the command `anti run`. It checks for mistakes while your program runs. If it finds one, it stops the program and shows the line. `antic` leaves these checks out, unless you ask for them.

For the first program you need only one file, and you use `antic`. Save this code as `hello.anti`:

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

The second block shows what the program prints. The program does the following:

- `import anti.io;` makes the module `anti.io` available. A module is a file with code that other files can use. This one contains functions for input and output. In the program you use the last part of its name, `io`.
- `fn main() -> int` is the function where the program starts. It returns an `int`, which is a whole number.
- `io.println("hello")` prints the text and ends the line.
- `return 0;` ends the program with the exit status 0.

The exit status is a number that tells the terminal how the program ended. 0 means that everything went well, and any other number means that something failed. Use only numbers from 0 to 255, because macOS and Linux keep only the lowest 8 bits.

To write a comment, start it with `//`. The comment continues to the end of the line.

Every source file is a module. Other modules cannot use what you declare in it, unless you mark it with `pub`. [Chapter 18]({{% relref "18-the-tool" %}}) explains modules, imports and `pub` in full.

Now build the program and run it:

```sh
antic hello.anti
./hello
```

The first command creates two files next to your source file. `hello` is the executable. `hello.o` is an object file, an intermediate result of the compiler. You do not need it to run the program. The second command runs the program, which prints `hello`.

You can also build a program for another operating system. For example, `antic --target linux-x86_64 -o hello-linux hello.anti` makes the same program for Linux. This works on every computer that runs Anti.

The processor runs the executable directly. To give your program to somebody else, you only have to give them this one file. They do not need to install Anti.

## Reading an error message

Everybody gets error messages from a compiler, so it is useful to know how to read one. This line contains a mistake. It declares a variable for a number, but gives it a text:

```anti refused
//! error: expected `int`, found `str`
let count: int = "three";
```

Suppose that this declaration is on line 5 of the file `bad.anti`. The compiler then prints the message below. It does not make an executable.

```text
bad.anti:5:19: error: expected `int`, found `str`
```

Read the message from left to right. It contains the name of the file, the line, the column and a description of the mistake. The compiler expected an `int` in this place, but found a `str`, which is a text.

One mistake can cause more than one message. For that reason, always fix the first error first, and then build the program again.

## Reading input

Many programs need text from outside. A user can type this text. You can also let the terminal pass a file to the program with `<`, or the output of another program with `|`. In all three cases the program reads the text from the same place, the standard input. The function `io.read_line()` returns the next line.

This program reads numbers, one on each line, and prints their sum:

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

The first block below the program shows the input. The second block shows what the program prints.

This is what the lines of the loop do:

- `while true do { ... }` repeats the block until the program reaches a `break`. After the condition of a `while` you write the word `do`.
- `let got = io.read_line() catch fatal;` reads a line. Reading can fail, so you must say what happens then. `catch fatal` stops the program and prints the error.
- `let line = got else { break; };` checks if there was a line. At the end of the input, `read_line` returns `none`, which means "no value". The type of `got` is therefore `?str`: a text or nothing. If there is a text, it is stored in `line`. If there is none, `break` ends the loop.
- `text.parse_int(line)` converts the text to a number. This fails if the text is not a number. Then the block after `catch e` runs, where `e` is the error. The block prints the message of the error. `yield 0` says that `n` becomes 0, so the line is skipped.
- `total += n;` adds the number to the total.
- `delete(line);` frees the memory of the line. `read_line` reserves memory for each line, and your program has to free it.

`io.eprintln` prints to the standard error. This is a second output, meant for messages, that stays separate from the results of your program.

In the last `io.println`, the part `{total}` is replaced with the value of the variable.

You can run the program with `./total < numbers.txt`, if you have a file with numbers. You can also type the numbers yourself. Press Control-D when you are done.

You can read more about `catch` in [chapter 6]({{% relref "06-errors" %}}), about `none` in [chapter 7]({{% relref "07-optionals" %}}) and about `delete` in [chapter 12]({{% relref "12-memory" %}}).

## Reading arguments

Arguments are the words that you type after the name of a program. In `greet Ada Grace`, the arguments are `Ada` and `Grace`. Use them for things that are different each time you run the program, such as the name of a file.

To read the arguments, give `main` a parameter of the type `[]str`. This type is a slice of texts: a row of texts together with its length. The first text is the name of the program itself, and the arguments come after it.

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

When you run this program without arguments, `args` contains only the name of the program. `args.len` is then 1, so the program prints how it must be used.

Otherwise the `for` loop prints a line for each argument. `args[1..args.len]` is the part of the slice that starts at index 1, so it leaves out the name of the program. The command `./greet Ada Grace` prints two lines:

```text
hello, Ada
hello, Grace
```

`main` can also have a second parameter: `fn main(args: []str, env: []str) -> int`. The parameter `env` contains the environment variables of the system. Each one is a text such as `HOME=/home/ann`.

If your program needs options such as `--jobs 4`, use the module `anti.args`. [Chapter 14]({{% relref "14-files-time-system" %}}) shows how.

Many examples in the next chapters have no `main`. If you want to run such an example, put its statements into the `main` of your own file. Put its imports at the top of the file.

## A project

A project is a directory with the source files of a program and a file `anti.toml`, which contains the name of the program. Make a project as soon as your program has a second file, has a test or uses a library. The tool `anti` then knows which files belong together. When you build again, it only compiles the files that changed.

You make a project with `anti new`. You give it a name that consists of at least two parts with dots between them. Each part can contain lowercase letters, digits and `_`. The new directory gets the last part as its name.

```sh
anti new com.example.hello
cd hello
anti run
```

This creates two files. The first is the source file `src/com/example/hello.anti`. It contains a description of the module, a function that returns a text, a `main` that prints it and a block with a test.

The second is `anti.toml`, which is called the manifest. It contains the name and the version of your program:

```toml
[package]
name = "com.example.hello"
version = "0.1.0"
```

You can now add a second file to the project. It contains a function that adds the numbers from 1 to `n`. Below the function there is a `tests` block. The functions in this block are tests, and you run them with `anti test`.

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

Save this code as `src/com/example/sums.anti`. The path of the file determines the name of the module, so this is the module `com.example.sums`. To use it in `hello.anti`, write `import com.example.sums;` and call `sums.sum_to(3)`.

`anti test` runs the tests of all modules in the project:

```text
ok com.example.hello.greets
ok com.example.sums.counts_the_last_number
anti test: 2 tests in 2 modules, 0 modules failed
```

The loop in `sum_to` uses the range `1..n + 1`, because a range does not include its last number. If you change this to `1..n`, the test fails and shows the line of the `assert`. [Chapter 19]({{% relref "19-tests" %}}) explains tests in full.

## anti build and anti run

There are three commands to build a program:

- `anti run` builds the program and runs it. Use it while you write the program. It also checks how the program uses memory.
- `anti build` only builds the program. Use it when you need the file, but do not want to run it.
- `anti build --release` builds the program that you give to others.

`anti build` reads the file `anti.toml` in the current directory. It then makes a dev build for your own computer. The next section explains what a dev build is.

`anti run` does the same, but adds the memory checks that [chapter 12]({{% relref "12-memory" %}}) describes. For example, if your program reserves memory and never frees it, you get a report when the program ends. The exit status is then 1. If you do not want these checks, use `anti run --no-memory-checks`. The program is then the same as the one that `anti build` makes.

`anti build` creates these files when you build `com.example.hello` on a Mac with an Apple processor:

| File | What it contains |
|---|---|
| `anti.lock` | the exact version of each library that your project uses |
| `build/macos-arm64/dev/lib/com/example/hello.antl` | the compiled form of your module, called a library file |
| `build/macos-arm64/dev/obj/anti/io.o` | the machine code of the module `anti.io`. There is one such file for each library module that your program uses |
| `build/macos-arm64/dev/hello.o` | the machine code of the module with `main` |
| `build/macos-arm64/dev/hello` | the executable |
| `dist/macos-arm64/dev/hello` | a copy of the executable that you can give to others |
| `dist/macos-arm64/dev/NOTICE.txt` | the licences of the code that is part of your program |

You can delete `build/` at any time, because a build creates it again. The directory `dist/` contains what the users of your program need.

There are also a few small files that `anti` uses to see what has changed. The library file and each file under `obj/` have a file next to them that ends in `.key`. It lists everything that the compiler read to make that file. The next build compiles a module again only if something in this list is different. For the executable, the files `hello.key` and `hello.links` have the same purpose. [Chapter 18]({{% relref "18-the-tool" %}}) describes these files, the manifest and the lock file.

`anti build --release` writes the same kind of files to `build/macos-arm64/release/` and `dist/macos-arm64/release/`. The `dist/` directory then also contains `hello-symbols.zip`. Keep it, because you need it if a user reports a crash. A release build contains no information for debugging, so a crash report shows only addresses in memory. With the zip file you can turn these addresses into the names of functions and the numbers of lines.

To build for another system, add `--target <name>`. With `--target all` you build for all six targets.

## Dev builds and release builds

You can build a program in two ways.

A dev build helps you find mistakes. While the program runs, it checks for example that every index is inside the array and that every sum fits in an `int`. It also checks every `assert`. If a check fails, the program stops and tells you where.

A release build is optimized for speed. It leaves out these checks, and the compiler has more freedom to change the machine code to make it faster.

Use a dev build while you write the program. Use a release build when you measure the speed and when you give the program to others.

`anti build` and `anti run` make a dev build, unless you add `--release`. For `antic` it is the other way round: it makes a release build, unless you add `--dev`. This difference matters. Suppose that your program reads past the end of an array. With `anti run` it stops with a message. If you built it with `antic`, it may continue without any message.

| | Dev | Release |
|---|---|---|
| What is compiled | each file separately, and only the files that changed | the whole program at once |
| Checks | the program stops with a message at an overflow, a wrong index, or a mistake in a division, a shift or a conversion | left out |
| `assert` | checked | left out |
| Memory checks | on in `anti run` and `anti test`. Off in `anti build`, unless you add `--memory-checks` | not available with `anti`. With `antic --memory-checks` you can add them |
| Optimization | little, so that each line of your code keeps its own instructions | everything, for the whole program together |
| A warning of the compiler | is printed | is an error |
| Line numbers for a debugger, with `anti build` | included, as with the option `-g` | not included, but stored in the zip file next to the program |

The next program shows the difference. It multiplies two numbers, and the result is too large for an `int`. This is called an overflow. One of the numbers depends on the arguments, so the compiler cannot calculate the result in advance.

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

This is the output of a release build. Without arguments, `args.len` is 1, so the function calculates 2 times 4611686018427387904. The result is one more than the largest `int`. In a release build the number then starts again at the smallest `int`, which is negative. The condition is therefore true, and the program prints its message.

A dev build of this program stops at the multiplication. If the program is the module `com.example.grow` in a project, `anti run` prints this line first:

```text
trap: overflow in *: left 2, right 4611686018427387904 at com/example/grow.anti:5:9
```

The line contains the two numbers, the file, the line and the column. The lines after it are a stack trace. They show the function calls that led to this place, with an address in memory and the name of each function. In a project they also contain the file and the line.

To see the value of a variable while the program runs, print it with `io.eprintln`. You can also use a [debugger]({{% relref "20-targets#-g-and-debugging" %}}). It can stop at a line and show which functions were called to get there. It cannot show the values of variables.

Cost: each check of a dev build is one comparison and one branch. On a Mac with an Apple processor, the executable of the project `hello` is about 75 KB as a dev build and 51 KB as a release build. After a change, a dev build compiles only the modules that changed, and a release build compiles the whole program again.

[Chapter 3]({{% relref "03-values" %}}) has a list of all checks. [Chapter 2]({{% relref "02-how-antic-works" %}}) shows the machine code of one function in both kinds of build.

## antic and anti

You can use the tables in this section to look something up. For a long time you will only need `antic -o` and the four commands `anti new`, `anti run`, `anti test` and `anti build`.

`antic` is the compiler. It compiles one source file and makes an executable. It does not read the file `anti.toml` of a project.

```sh
antic [options] <file.anti> [<library.antl>...] [<object.o> <archive.a>...]
```

| Option | What it does |
|---|---|
| `-o <file>` | sets the name of the output. Without this option, it is the name of the source file without `.anti` |
| `--dev` | makes a dev build. Without this option, `antic` makes a release build. A dev build compiles only one module. For the standard library, `antic` adds the compiled modules from the package. If your program uses other library files, you must name the object file of each one yourself. In a project, `anti` does this for you |
| `--target <name>` | builds for this target. Without this option, it is your own computer |
| `--cpu <level>` | sets the oldest type of processor that the program must run on. [Chapter 20]({{% relref "20-targets" %}}) has a list of the levels |
| `-S` | writes the machine code as readable text, called assembly, and stops |
| `-c` | writes the library file `<file>.antl` of the module and stops |
| `-I <dir>` | adds a directory in which `antic` looks for modules. For `import a.b;` it reads the library file `a/b.antl` in this directory. A source file `a/b.anti` in this directory is the module `a.b` |
| `-g` | adds line numbers to the program for a debugger |

`antic --help` prints all options.

`antic` looks for an imported module in three places: the library files that you name on the command line, the directories that you name with `-I`, and the directory `std/` of the package. `antic` looks only for library files, and does not search for source files. If you want to import a module of your own, first compile it with `-c`.

When `antic` ends, its exit status tells you what happened:

| Exit status | Meaning |
|---|---|
| 0 | the output was written |
| 1 | there is an error in the program, or a step of the build failed |
| 2 | there is a mistake in the command line |
| 70 | there was not enough memory |

`anti` is the tool for projects. It reads the file `anti.toml` and finds the libraries that the project needs. The compiler is built into `anti`, so it does not start `antic` as a separate program.

| Command | What it does |
|---|---|
| `anti new <name>` | makes a new project |
| `anti build` | downloads the libraries that the project needs, and builds the project |
| `anti run` | builds the project for your own computer and runs it. The program receives the arguments that you write after `--` |
| `anti test` | runs the `tests` blocks of the project, or of the files that you name |
| `anti check` | checks the code for errors and checks its formatting, without building it. Every warning counts as an error |
| `anti fmt` | formats all source files in the standard way |
| `anti doc` | makes pages with documentation of the modules |
| `anti bind` | reads a C header and writes a module with which you can use the C library |
| `anti license` | prints the licences of the package, a project or an executable |
| `anti symbols` | collects and reads the files that turn the addresses in a crash report into names and lines |
| `anti sdk export`, `anti sdk import` | pack and unpack the files from Apple that some macOS programs need |

[Chapter 18]({{% relref "18-the-tool" %}}) describes each command. `anti --help` prints the options of all commands.

## The package

This section describes what is in the package, what the installer does, and how to install or remove Anti yourself. You do not need it to write programs.

Each version of Anti has six packages, one for each platform. Their names have the form `anti-<version>-<target>.tar.xz`. The six targets are `macos-arm64`, `macos-x86_64`, `linux-arm64`, `linux-x86_64`, `windows-arm64` and `windows-x86_64`.

Each package is complete. You can build programs for all six targets without a network connection and without a C compiler.

| Path in the package | What it contains |
|---|---|
| `bin/` | `antic`, `anti` and the tools from LLVM that `antic` uses, such as `opt`, `llc`, `lld` and `llvm-ar`. LLVM is a set of tools for making machine code |
| `std/` | the standard library, with one library file for each module |
| `lib/<target>/<level>/` | the runtime, for each target and each processor level. The runtime is C code that is part of every Anti program. It is stored as machine code and as bitcode, the binary form of LLVM's own language |
| `lib/<target>/` | the C libraries that the standard library uses, for each target |
| `lib/c-names.txt` | the names of the C functions that the runtime calls, and the names in each C library. An `export fn` in your program must not have a name that the runtime calls |
| `include/` | the header files of the C libraries |
| `sysroot/` | the C library and the system libraries of each target |
| `licenses/` | the licence of each part, and the file `sources.txt`, which says where the source code of each part comes from |
| `LICENSE`, `VERSION` | the licence and the version of Anti |

A library file is a file `<module>.antl`, which contains one compiled module. It describes what other modules can use, and contains the code in a form that is the same for every target.

A processor level says which instructions the processor must have. An example is `x86-64-v3`. [Chapter 20]({{% relref "20-targets" %}}) has a list of the levels.

One thing is not in the package: the frameworks of Apple. These are system libraries of macOS, and their licence does not allow others to distribute them. You need them if your program uses `link framework`. On a Mac, the build uses the files of Apple's developer tools if they are installed. For any other computer, run `anti sdk export` on a Mac to collect the files. Then run `anti sdk import` on the other computer to install them.

### What the installer does

The installer first asks GitHub for the number of the newest version, unless you set `ANTI_VERSION`. Then it does the following:

1. It downloads the package for your computer and the file `SHA256SUMS` from GitHub. `SHA256SUMS` contains a checksum of each package. A checksum is a number calculated from the contents of a file, so you can see if a file was changed.
2. It downloads the file `SHA256SUMS.sig` from anti-lang.com. This is a digital signature. The installer contains a public key, with which it checks that the makers of Anti signed the list of checksums.
3. It checks that the package has the right checksum.
4. It unpacks the package into the data directory of your user account. It also writes a file `.anti-install` there, so that the uninstaller can recognize the directory. If Anti is already installed, it asks before it replaces it.
5. It runs `antic --version` and `anti --version` from the package, to check that both programs work.
6. It copies the two programs to the bin directory of your user account. If this directory is not in your `PATH`, it offers to add it. The `PATH` is the list of directories in which the terminal looks for programs.

If the signature is missing or wrong, the installer stops before it unpacks anything. It does not compile anything and does not use CMake. It only writes files inside your own user account.

You can change what the installer does with these settings:

| Setting | What it does |
|---|---|
| `--arm`, `--intel` | installs the package for that type of processor. If your computer has the other type, it must be able to emulate this one. The installer then does not change the `PATH`, but prints where the programs are |
| `ANTI_ARCH` | does the same as the two options. The value is `arm64` or `x86_64` |
| `ANTI_VERSION` | installs this version instead of the newest |
| `ANTI_HOME` | installs everything in this directory, including the two programs. The installer does not change the `PATH`, but prints where the programs are |
| `ANTI_REPLACE`, `ANTI_PATH` | answer the two questions of the installer with `yes` or `no` |

The names in capital letters are environment variables. The other two are options, which you write after `bash -s --`. For example: `curl -fsSL https://anti-lang.com/install.sh | bash -s -- --intel`. In PowerShell you cannot add an option to the command. Set the variable first, with `$env:ANTI_ARCH = "x86_64"`.

### Install by hand

You can also do the steps of the installer yourself. These commands install version 0.3.0 on a Mac with an Apple processor. The two lines that start with `openssl` check the signature.

```sh
package=anti-0.3.0-macos-arm64.tar.xz
release=https://github.com/anti-lang/antic/releases/download/v0.3.0
curl -fsSLO $release/$package
curl -fsSLO $release/SHA256SUMS
curl -fsSLO https://anti-lang.com/downloads/anti/0.3.0/SHA256SUMS.sig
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

On Linux, replace the line with `shasum` by `sha256sum --ignore-missing -c SHA256SUMS`.

The last two commands must print `antic 0.3.0` and `anti 0.3.0`. If the terminal cannot find the programs, add `~/.local/bin` to your `PATH`.

The files come from two different places, which makes the installation safer. The packages and `SHA256SUMS` are on GitHub, and the signature and the public key are on anti-lang.com. Somebody who wants to give you a fake version would have to change the files in both places.

### Uninstall

To remove Anti, run the uninstaller. On macOS and Linux:

```sh
curl -fsSL https://anti-lang.com/uninstall.sh | sh
```

On Windows, in PowerShell:

```powershell
irm https://anti-lang.com/uninstall.ps1 | iex
```

It asks for confirmation first. If you set `ANTI_REMOVE=yes`, it does not ask. The uninstaller removes the data directory, the two programs and the change that the installer made to your `PATH`.

It only removes a directory that contains the file `.anti-install`. If you installed Anti by hand, there is no `.anti-install`. Then you must delete the directory and the two programs yourself.

## File locations

Anti uses three places on your disk outside your projects. One is for the two programs and one is for the package. The third is a cache with the libraries that `anti` downloaded, so that it does not have to download them again.

All three are inside your own user account. Where exactly depends on the operating system.

| | macOS and Linux | Windows |
|---|---|---|
| `antic` and `anti` | `$XDG_BIN_HOME`, or `~/.local/bin` | `%LOCALAPPDATA%\Programs\anti\bin` |
| The package | `$XDG_DATA_HOME/anti`, or `~/.local/share/anti` | `%LOCALAPPDATA%\anti` |
| The downloaded library files | `$XDG_CACHE_HOME/anti`, or `~/.cache/anti` | `%LOCALAPPDATA%\anti\cache` |

On macOS and Linux, the first location is used if you have set that environment variable. Otherwise it is the second one.

`antic` and `anti` need the package to build a program, and look for it in two places. First they look in the directory above the `bin/` directory that they are in. They find the package there if you run the programs from the unpacked package itself. Then they look in the data directory from the table. With the option `--runtime <dir>` you can name another directory.

A build only writes files inside your project:

| Path | Written by | What it contains |
|---|---|---|
| `anti.lock` | `anti build` | the exact versions of the libraries |
| `build/<target>/<mode>/` | `anti build` | library files, object files and the executable |
| `dist/<target>/<mode>/` | `anti build` | the program and `NOTICE.txt`. After a release build also the zip file that turns addresses into names and lines |
| `<output>` and `<output>.o` | `antic` | the executable and its object file, next to each other |

In the source of the compiler: `tools/install.sh` and `tools/install.ps1` are the installers. `tools/pack-anti.cmake` makes the packages. `src/antic/userdirs.c` contains the directories, and `src/antic/main.c` the options of `antic`. `src/anti/build.c` contains `anti build` and `anti run`, and `src/anti/project.c` contains `anti new`.
