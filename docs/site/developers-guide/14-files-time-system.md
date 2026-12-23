---
title: "Files, time and the system"
description: "Reading and writing files, clocks and spans of time, random numbers, the environment and the options of a command line."
summary: "`anti.fs`, `anti.time`, `anti.random`, `anti.os` and `anti.args`: files, clocks, random numbers, the environment and the command line, with what each call costs."
date: 2026-12-23T12:00:00+01:00
lastmod: 2026-12-23T12:00:00+01:00
draft: true
weight: 140
tags: [compilers, programming-languages]
keywords: [files, directories, time, random numbers, environment variables, command line]
---

This chapter holds the modules through which a program reaches the machine it runs on. [Chapter 1]({{% relref "01-getting-started" %}}) reads the standard input and the arguments with `anti.io`. [The standard library]({{% relref "/standard-library" %}}) lists every function of the modules below.

## Files

### What you know

Java reads a whole file with `Files.readString` and closes a stream with try-with-resources. C opens a `FILE *` with `fopen`, tests it against `NULL` and reads `errno`. C++ has `std::ifstream`, whose destructor closes the file and whose failures are silent until the program asks.

### The feature

`fs.write_file(path, data)` writes a whole file and `fs.read_file(path)` reads one. Both work on bytes. `text.to_bytes` views a text as bytes, and `text.from_bytes` views bytes as a text and fails when they are no UTF-8.

```anti
//! name: notes
import anti.fs;
import anti.io;
import anti.text;

const PATH: str = "notes-example.txt";

fn count_lines(path: str) -> int may fail
{
	let data = try fs.read_file(path);
	defer delete(data);
	let all = try text.from_bytes(data);
	let lines = text.split(all, "\n");
	defer delete(lines);
	return lines.len;
}

fn main() -> int
{
	fs.write_file(PATH, text.to_bytes("tea\nmilk\nbread")) catch fatal;
	let n = count_lines(PATH) catch fatal;
	io.println(f"{n} lines");
	fs.remove(PATH) catch fatal;
	count_lines(PATH) catch e {
		io.println(e.message);
		yield 0;
	};
	return 0;
}
```

```text output
3 lines
notes-example.txt: No such file or directory
```

`read_file` gives heap memory, which the program deletes. Every function that reaches a file may fail with an `os.SystemError`. Its message names the path and gives the text of the system, and its `code` is the number of the system. [Chapter 6]({{% relref "06-errors" %}}) describes `try` and `catch`.

`fs.open(path, mode)` opens a file for a program that reads or writes it in parts. The mode is `fs.Mode.Read`, which is the default, `fs.Mode.Write` or `fs.Mode.Append`. The `fs.File` it gives is a `lang.Sink`, a place that takes bytes, so an `f"..."` goes into it without a text in between.

```anti
//! name: parts
import anti.fs;
import anti.io;
import anti.lang;

const PATH: str = "parts-example.txt";

fn put(out: *lang.Sink, f: lang.Format)
{
	f.write(out);
}

fn write_rows(n: int) may fail
{
	let f = try fs.open(PATH, fs.Mode.Write);
	defer f.close();
	for i in 0..n {
		put(&f, f"row {i}\n");
	}
	try f.flush();
}

fn count_bytes() -> int may fail
{
	let f = try fs.open(PATH);
	defer f.close();
	let room: [8]byte = [0; 8];
	let total = 0;
	while true do {
		let n = try f.read(room[0..8]);
		if n == 0 {
			break;
		}
		total += n;
	}
	return total;
}

fn main() -> int
{
	write_rows(3) catch fatal;
	let n = count_bytes() catch fatal;
	io.println(f"{n} bytes");
	fs.remove(PATH) catch fatal;
	return 0;
}
```

```text output
18 bytes
```

- A write gives no error. The file records the first one, and `flush` reports it, so a program that writes calls `try f.flush();` before `close`.
- `read` fills up to the length of the slice, gives the count and gives 0 at the end of the file.
- `close` cannot fail, and `defer f.close();` closes the file at every exit of the function. A dev build reports a file that is still open when the program ends.

A pattern literal of [chapter 3]({{% relref "03-values#pattern-literals" %}}) searches the text of a file, and its `replace` writes into a file as into every other sink.

```anti
//! name: dates
import anti.fs;
import anti.io;
import anti.text;

const FROM: str = "dates-example.txt";
const TO: str = "dates-turned.txt";

fn turn_dates(from: str, to: str) may fail
{
	let data = try fs.read_file(from);
	defer delete(data);
	let all = try text.from_bytes(data);
	let f = try fs.open(to, fs.Mode.Write);
	defer f.close();
	re"(\d{4})-(\d\d)-(\d\d)".replace(&f, all, "$3/$2/$1");
	try f.flush();
}

fn main() -> int
{
	fs.write_file(FROM, text.to_bytes("tea 2026-09-23\nmilk 2026-10-01\n")) catch fatal;
	turn_dates(FROM, TO) catch fatal;
	let data = fs.read_file(TO) catch fatal;
	defer delete(data);
	let turned = text.from_bytes(data) catch fatal;
	io.print(turned);
	fs.remove(FROM) catch fatal;
	fs.remove(TO) catch fatal;
	return 0;
}
```

```text output
tea 23/09/2026
milk 01/10/2026
```

The matches and their groups are views of `data`, so it is deleted after the last use of them.

`fs.list(dir)` gives the names in a directory. Each name is heap text and the slice is heap memory, so the program deletes both.

```anti
import anti.fs;
import anti.io;

fn show(dir: str) may fail
{
	let names = try fs.list(dir);
	for name in names {
		io.println(name);
		delete(name);
	}
	delete(names);
}
```

`fs.rename(from, to)` moves a file and `fs.remove(path)` removes one. A file that stands at `to` is replaced on macOS and Linux, and Windows refuses the call.

### How it works

`anti.fs` calls the C library through `src/rt/fs.c`. A `File` is a handle: an index into a table of the runtime and the generation of its entry. A copy names the same file, and a call on one that was closed ends the program with "stale handle in `File.read`".

### What it costs

| Operation | Heap | Calls of the system |
|---|---|---|
| `open` with `close` | one block for the file, beside what the C library takes | two |
| `read`, `write` | none | one per buffer that fills or empties |
| `read_file` | one block of 4096 bytes that doubles, up to twice the size of the file | those of `open` and one per buffer |
| `list` | one block for the slice and one per name | one walk of the directory |

`read_file` is the form for a file that fits in memory. A loop over `read` keeps one buffer, whatever the size of the file.

### Pitfalls

- A path is relative to the directory the program was started in, as in every language. `os.program_dir()` gives the directory of the executable.
- `text.from_bytes(data)` shares the memory of `data`. A `delete(data)` ends the text as well.
- `write_file` empties a file that exists. `fs.Mode.Append` keeps its contents.

## Time and random numbers

### What you know

Java has `System.nanoTime` and `Instant`, C has `clock_gettime`, and C++ the clocks of `std::chrono`. Each separates a clock that measures a span from one that tells the date. `rand` of C and `Math.random` of Java draw from one hidden generator.

### The feature

`time.now()` gives the nanoseconds since the program started, on a clock that never runs back. `time.wall()` gives the nanoseconds since 1970 in UTC. A `time.Duration` is a span between two readings, and `time.sleep(d)` waits.

```anti
//! name: spans
import anti.io;
import anti.time;

fn main() -> int
{
	let start = time.now();
	time.sleep(time.Duration.milliseconds(5));
	let took = time.Duration.between(start, time.now());
	let whole = time.Duration.seconds(1.5).add(time.Duration.milliseconds(250));
	io.println(f"slept enough {took.as_milliseconds() >= 5}");
	io.println(f"{whole.as_seconds()} s is {whole.as_milliseconds()} ms");
	return 0;
}
```

```text output
slept enough true
1.75 s is 1750 ms
```

`random.Random(seed)` is a generator that the program owns. One seed gives one sequence, on every target and in every run.

```anti
//! name: dice
import anti.io;
import anti.random;

fn main() -> int
{
	let r = random.Random(42);
	let same = random.Random(42);
	let sum = 0;
	for 0..1000 {
		let a = r.between(1, 6);
		let b = same.between(1, 6);
		if a != b || a < 1 || a > 6 {
			return 1;
		}
		sum += a;
	}
	io.println(f"the mean of 1000 throws is above 3: {sum > 3000}");
	return 0;
}
```

```text output
the mean of 1000 throws is above 3: true
```

`between` includes both bounds, and `below(n)` runs from 0 up to `n` without it. `fraction()` gives an `f64` from 0.0 up to 1.0. A game that starts another way each time takes its seed from the clock, `random.Random(time.wall() as u64)`.

### How it works

`now` and `wall` read the clocks of the system. `Random` holds four words that the seed fills, and each number is a few shifts, additions and rotations on them. It is the generator xoshiro256\*\*, and its numbers are no secret: a program that guards something with them is wrong.

### What it costs

A `Duration` is 8 bytes. `now`, `wall` and a random number allocate nothing and take no lock.

### Pitfalls

- `wall` may run back when the clock of the machine is set. A span is measured with `now`.
- `sleep` waits at least the span, and the system may wake the program later.
- A `Random` made in a loop with one seed gives the same first number each turn. Make it once, before the loop.

## The environment and the command line

### What you know

`System.getenv` of Java and `getenv` of C read a variable of the environment. For options, C has `getopt`, and Java and C++ leave the reading to a library.

### The feature

`os.env(name)` gives the value of a variable, or `none` when it is not set. `os.program_dir()` gives the directory of the executable. Three functions give the directories in which a program of the user keeps its files, each for the name of the program.

| Function | For |
|---|---|
| `os.user_config_dir(app)` | settings |
| `os.user_data_dir(app)` | files that the program needs again |
| `os.user_cache_dir(app)` | files that the program can make again |

```anti
import anti.io;
import anti.os;

fn where() may fail
{
	let home = os.env("HOME") ?? "no home";
	let dir = try os.user_config_dir("greet");
	io.println(f"{home}, {dir}");
	delete(dir);
}
```

`args.Parser` reads the options of a command line. The program declares each option with its long name, its letter and a line of help. `flag` declares one that stands for itself and `value` one that takes a value, with a fallback. The letter is one byte. `b"v"` is the bytes of a text of one letter, so `b"v"[0]` is the byte of `v`.

```anti
//! name: jobs
import anti.args;
import anti.io;

fn main(argv: []str) -> int
{
	let p = args.Parser("jobs", "run jobs over files");
	p.flag("verbose", b"v"[0], "print each file");
	p.value("jobs", b"j"[0], "how many jobs run at once", "4");
	p.parse(argv) catch e {
		io.eprintln(e.message);
		return 2;
	};
	if p.given("help") {
		p.help(io.out());
		return 0;
	}
	let jobs = p.int_of("jobs", 1);
	let verbose = p.given("verbose");
	io.println(f"{jobs} jobs, {p.len()} files, verbose {verbose}");
	for i in 0..p.len() {
		io.println(p.at(i) ?? "");
	}
	return 0;
}
```

```text output
4 jobs, 0 files, verbose false
```

The test of this page runs the program without an argument, so `jobs` has its fallback. The long form takes its value after `=` or as the next argument, and a letter stands behind one `-`.

```sh
./jobs --jobs=8 -v a.txt b.txt
```

```text
8 jobs, 2 files, verbose true
a.txt
b.txt
```

`-h` and `--help` need no declaration. The help text comes from the declarations.

```text
usage: jobs [options]
run jobs over files

  -h, --help          write this text and stop
  -v, --verbose       print each file
  -j, --jobs <value>  how many jobs run at once
```

### How it works

`os.env` asks the C library. The three directories stand below `XDG_CONFIG_HOME` and its two siblings on macOS and Linux, or below the home directory where those are not set. On Windows they stand below `%LOCALAPPDATA%`. `args.Parser` is written in Anti over the slice that `main` receives, and it keeps the name and the help text of each option as the program passes them. The runtime has taken its own options out of that slice, as [chapter 15]({{% relref "15-runtime-options" %}}) describes.

### What it costs

| Operation | Heap |
|---|---|
| `os.env` | a copy of the name, which the call gives back |
| `os.program_dir` and the three directories | one text, which the program deletes |
| A `Parser` | room for its options and its arguments, which its teardown gives back |

### Pitfalls

- `parse` reads from the second entry of the slice on, since the first is the name of the program.
- `text_of` gives a `?str`, which is `none` for a name that no declaration holds. `int_of` gives its second argument where the value is no number.
- A failure of `parse` is the mistake of a user and no defect of the program. Print `e.message` and end with a status of its own. `e.code` tells the three mistakes apart: `args.UNKNOWN_OPTION`, `args.MISSING_VALUE` and `args.FLAG_WITH_VALUE`.
