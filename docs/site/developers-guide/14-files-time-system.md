---
title: "Files, time and the system"
description: "Reading and writing files, clocks and spans of time, random numbers, the environment, a program's own directories and the options of a command line."
summary: "`anti.fs`, `anti.time`, `anti.random`, `anti.os` and `anti.args`: whole files and files in parts, a log, a directory, clocks, dates, random numbers, settings of a user and a command line with options. Each with programs that run, how it works and what each call costs."
date: 2026-12-23T12:00:00+01:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 140
tags: [compilers, programming-languages]
keywords: [files, directories, time, random numbers, environment variables, command line]
---

A program that only computes forgets everything when it ends. This chapter holds the modules through which a program reaches the machine it runs on. They read and write files, tell the time, draw random numbers, and find out how the program was started and for whom.

Each section opens with "In short": what the feature is for, a small program and its cost. Read those parts first if you are learning the language. The parts after them show every function of the modules in use.

| You want to | Section |
|---|---|
| read or write a file, keep a log, list a directory | [Files](#files) |
| measure how long something takes, wait, or know the date | [Time and random numbers](#time-and-random-numbers) |
| throw dice or shuffle | [Time and random numbers](#time-and-random-numbers) |
| read an environment variable, or keep the settings of a user | [The environment and the user's directories](#the-environment-and-the-users-directories) |
| read the options of a command line | [The command line](#the-command-line) |
| see all of it in one program | [A whole tool](#a-whole-tool) |

Three rules hold in the whole chapter. A call that the system may refuse is marked `may fail`, and you handle it with `try` or `catch`, as [chapter 6]({{% relref "06-errors" %}}) describes. Only the writes into an open file work in another way, which [a file in parts](#a-file-in-parts) shows. A thing that may be absent, such as an environment variable, is a `?str`. Memory that a function makes for you is on the heap, and the text says so: you give it back with `delete`.

[Chapter 1]({{% relref "01-getting-started" %}}) reads the standard input and the arguments with `anti.io`. [The standard library]({{% relref "/standard-library" %}}) lists every function in tables.

## Files

### In short

`fs.write_file(path, data)` writes a whole file and `fs.read_file(path)` reads one. A file holds bytes, not text. `text.to_bytes` sees a text as bytes. `text.from_bytes` sees bytes as a text, and it fails when they are not UTF-8, the usual way to write characters as bytes.

```anti
//! name: notes
import anti.fs;
import anti.io;
import anti.text;

fn main() -> int
{
	fs.write_file("shopping.txt", text.to_bytes("tea\nmilk\nbread\n")) catch fatal;

	let data = fs.read_file("shopping.txt") catch fatal;
	defer delete(data);
	let all = text.from_bytes(data) catch fatal;
	io.print(all);

	fs.remove("shopping.txt") catch fatal;
	return 0;
}
```

```text output
tea
milk
bread
```

The file stands in the directory you start the program from. `read_file` gives heap memory, so `defer delete(data);` stands right after it. `all` is a view of `data` and needs no `delete`. `catch fatal` ends the program with the message when a call fails.

Use `read_file` and `write_file` for a file that fits in memory, which is nearly every file. Open the file and work in parts for one that may be larger, or one that grows while you write.

Cost: `read_file` gives one block of the heap. It has 4096 bytes for a small file, and up to twice the size of a larger one. `write_file` keeps nothing.

### What you know

Java reads a whole file with `Files.readString` and closes a stream with try-with-resources. C opens a `FILE *` with `fopen`, tests it against `NULL` and reads `errno`. C++ has `std::ifstream`, whose destructor closes the file and whose failures are silent until the program asks.

### The feature

| Function | Does |
|---|---|
| `fs.read_file(path)` | gives the bytes of the whole file, on the heap. An empty file gives an empty slice |
| `fs.write_file(path, data)` | writes the whole file. It makes the file, or empties the one that is there |
| `fs.open(path, mode)` | opens a file to read or write it in parts, and gives an `fs.File` |
| `fs.list(dir)` | gives the names in a directory. The slice and each name are on the heap |
| `fs.remove(path)` | removes a file. Use it for files alone: an empty directory goes too on macOS and Linux, and Windows refuses it |
| `fs.rename(from, to)` | moves a file, or gives it another name |

All of them may fail with an `os.SystemError`. Its `message` names the path and gives the text of the system. Its `code` is the number of the system. Three numbers are the same on every target and worth a test:

| `e.code` | Reason |
|---:|---|
| 2 | there is no such file or directory |
| 13 | you have no permission |
| 17 | it exists already, as `mkdir` says |

### The lines of a file

`text.split` cuts a text at each newline. It makes a slice of parts on the heap, which you delete. The parts are views of the text, so you do not delete them. Give the slice a name first. A `split` that stands directly in a `for` leaves nothing to delete, and its memory is lost.

The program keeps its file in a directory of its own.

```anti
//! name: lines
import anti.c;
import anti.fs;
import anti.io;
import anti.text;

extern fn mkdir(path: ?*byte, mode: c.uint) -> c.int;
extern fn rmdir(path: ?*byte) -> c.int;

const PATH: str = "notes-dir/shopping.txt";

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
	mkdir("notes-dir".ptr, 448);
	fs.write_file(PATH, text.to_bytes("tea\nmilk\nbread")) catch fatal;
	let n = count_lines(PATH) catch fatal;
	io.println(f"{n} things to buy");
	fs.remove(PATH) catch fatal;
	count_lines(PATH) catch e {
		io.println(e.message);
		yield 0;
	};
	rmdir("notes-dir".ptr);
	return 0;
}
```

```text output
3 things to buy
notes-dir/shopping.txt: No such file or directory
```

The second `count_lines` runs after the file is gone. It fails, and the message names the path and the reason.

`anti.fs` has no function that makes a directory. This program and the next ones call `mkdir` and `rmdir` of the C library for that. The two `extern fn` lines declare them, as [chapter 17]({{% relref "17-c-interop" %}}) describes, and `.ptr` is the address of the text that C asks for. `448` means that only you may open the directory, and Windows takes the path alone. The programs pass over the result, since the write that follows fails when there is no directory. Each program writes into a directory of its own and removes it at the end.

### Counting the words of a file

The program reads a file, counts each word and prints the three most frequent ones.

```anti
//! name: words
import anti.c;
import anti.collection.{List, Map};
import anti.fs;
import anti.io;
import anti.text;

extern fn mkdir(path: ?*byte, mode: c.uint) -> c.int;
extern fn rmdir(path: ?*byte) -> c.int;

const PATH: str = "words-dir/rhyme.txt";
const RHYME: str = "Rain, rain, go away.\nCome again another day.\nRain, go to Spain!\n";

fn report(path: str, most: int) may fail
{
	let data = try fs.read_file(path);
	defer delete(data);
	let all = try text.from_bytes(data);
	let small = text.lower(all);
	defer delete(small);

	let counts = Map<str, int> { };
	for m in re"[a-z]+".find_all(small) {
		counts.set(m.text, (counts.get(m.text) ?? 0) + 1);
	}

	let ranked = List<(str, int)> { };
	for pair in counts {
		ranked.push(pair);
	}
	collection.sort_by(ranked.items(), fn(a, b) { return a.1 > b.1; });
	for i, pair in ranked.items() {
		if i == most {
			break;
		}
		let (word, n) = pair;
		io.println(f"{n:>3} {word}");
	}
	io.println(f"{counts.len()} different words");
}

fn main() -> int
{
	mkdir("words-dir".ptr, 448);
	fs.write_file(PATH, text.to_bytes(RHYME)) catch fatal;
	report(PATH, 3) catch fatal;
	fs.remove(PATH) catch fatal;
	rmdir("words-dir".ptr);
	return 0;
}
```

```text output
  3 rain
  2 go
  1 away
9 different words
```

- `m.text` is a view of `small` and copies no letters. So `small` must live as long as the map, and its `defer` stands before the map.
- `counts.get(m.text) ?? 0` gives 0 for a word that the map does not have yet.
- A map keeps the order in which its keys came. The sort keeps that order for equal counts, so `away` stands before `come`.

[Chapter 16]({{% relref "16-collections" %}}) describes `Map` and `List`, and [chapter 3]({{% relref "03-values#pattern-literals" %}}) the pattern.

### A file in parts

`fs.open(path, mode)` gives an `fs.File`. The mode is `fs.Mode.Read`, which is the default, `fs.Mode.Write` or `fs.Mode.Append`. `Write` empties a file that exists, and `Append` adds to its end. Both make a file that does not exist.

The program writes a table row by row and then copies the file through a room of 4096 bytes. The copy needs no more memory for a file of a gigabyte.

```anti
//! name: table
import anti.c;
import anti.fs;
import anti.io;
import anti.lang;

extern fn mkdir(path: ?*byte, mode: c.uint) -> c.int;
extern fn rmdir(path: ?*byte) -> c.int;

const FROM: str = "copy-dir/table.txt";
const TO: str = "copy-dir/table.bak";

fn put(out: *lang.Sink, f: lang.Format)
{
	f.write(out);
}

fn write_table(path: str, rows: int) may fail
{
	let f = try fs.open(path, fs.Mode.Write);
	defer f.close();
	for i in 1..rows + 1 {
		put(&f, f"{i:>4} squared is {i * i:>8}\n");
	}
	try f.flush();
}

fn copy_file(from: str, to: str) -> int may fail
{
	let source = try fs.open(from);
	defer source.close();
	let target = try fs.open(to, fs.Mode.Write);
	defer target.close();
	let room: [4096]byte = [0; 4096];
	let total = 0;
	while true do {
		let n = try source.read(room[0..room.len]);
		if n == 0 {
			break;
		}
		target.write(room[0..n]);
		total += n;
	}
	try target.flush();
	return total;
}

fn main() -> int
{
	mkdir("copy-dir".ptr, 448);
	write_table(FROM, 1000) catch fatal;
	let n = copy_file(FROM, TO) catch fatal;
	io.println(f"{n} bytes copied");
	fs.remove(FROM) catch fatal;
	fs.remove(TO) catch fatal;
	rmdir("copy-dir".ptr);
	return 0;
}
```

```text output
25000 bytes copied
```

- `read` fills up to the length of the slice and gives the count. It gives 0 at the end of the file.
- `write` is not marked `may fail`, although the system may refuse it. The file records the first failure, and `flush` reports it. So a program that writes calls `try f.flush();` before `close`. Each later `flush` reports the same failure again, since those bytes are lost.
- `close` cannot fail, and `defer f.close();` closes the file at every exit of the function.
- An `fs.File` is a `lang.Sink`, a place that takes bytes. `put` takes an `f"..."` as a `lang.Format`, which writes its parts into any sink. So the text never stands in memory as a whole.

A `read` may cut a line, or a character of more than one byte, in two. Work on the bytes, as the copy does, or keep the part after the last newline for the next turn.

`f.size()` gives the size in bytes, with everything you wrote so far. It fails for a stream without an end, such as a pipe, which carries the output of another program.

### A log that stays small

A log is opened with `Append` for each line, so a crash loses none of the lines before. When it grows past a limit, `rename` moves it aside.

```anti
//! name: journal
import anti.c;
import anti.fs;
import anti.io;
import anti.lang;
import anti.text;

extern fn mkdir(path: ?*byte, mode: c.uint) -> c.int;
extern fn rmdir(path: ?*byte) -> c.int;

const LOG: str = "log-dir/server.log";
const OLD: str = "log-dir/server.old";
const LIMIT: int = 60;

fn put(out: *lang.Sink, f: lang.Format)
{
	f.write(out);
}

/// Add one line to the log. A log past the limit becomes the old one.
fn note(hour: int, what: str) may fail
{
	let f = try fs.open(LOG, fs.Mode.Append);
	put(&f, f"{hour:02}:00 {what}\n");
	let size = f.size() catch e {
		f.close();
		fail e;
	};
	f.close();
	if size > LIMIT {
		try fs.rename(LOG, OLD);
	}
}

fn show(path: str) may fail
{
	let data = try fs.read_file(path);
	defer delete(data);
	let all = try text.from_bytes(data);
	io.println(f"{path}:");
	io.print(all);
}

fn main() -> int
{
	mkdir("log-dir".ptr, 448);
	for hour in 9..14 {
		note(hour, "backup finished") catch fatal;
	}
	show(OLD) catch fatal;
	show(LOG) catch fatal;
	fs.remove(OLD) catch fatal;
	fs.remove(LOG) catch fatal;
	rmdir("log-dir".ptr);
	return 0;
}
```

```text output
log-dir/server.old:
09:00 backup finished
10:00 backup finished
11:00 backup finished
log-dir/server.log:
12:00 backup finished
13:00 backup finished
```

`note` closes the file before it renames it. That is why the `close` stands in the code and not in a `defer`. There is no `flush`, since `size` hands the waiting bytes to the system first and reports a write that failed. Without the `size`, call `flush` before `close`. A `rename` over a file that exists replaces it on macOS and Linux, and Windows refuses the call. Remove the old one first in a program for Windows.

### The names in a directory

`fs.list` gives the names without the path, in the order of the system. Sort them when a person reads them. `.` and `..` are left out.

```anti
//! name: listing
import anti.c;
import anti.collection;
import anti.fs;
import anti.io;
import anti.text;

extern fn mkdir(path: ?*byte, mode: c.uint) -> c.int;
extern fn rmdir(path: ?*byte) -> c.int;

const DIR: str = "listing-dir";

fn size_of_file(dir: str, name: str) -> int may fail
{
	let path = text.format(f"{dir}/{name}");
	defer delete(path);
	let f = try fs.open(path);
	defer f.close();
	return try f.size();
}

fn show(dir: str) may fail
{
	let names = try fs.list(dir);
	defer {
		for name in names {
			delete(name);
		}
		delete(names);
	}
	collection.sort(names);
	let total = 0;
	for name in names {
		if !text.ends_with(name, ".txt") {
			continue;
		}
		let size = try size_of_file(dir, name);
		io.println(f"{name:<12}{size:>5}");
		total += size;
	}
	io.println(f"together    {total:>5}");
}

fn main() -> int
{
	mkdir(DIR.ptr, 448);
	let files = ["notes.txt", "draft.txt", "photo.jpg"];
	for i, name in files {
		let path = text.format(f"{DIR}/{name}");
		defer delete(path);
		fs.write_file(path, text.to_bytes("0123456789"[0..4 + i])) catch fatal;
	}
	show(DIR) catch fatal;
	for name in files {
		let path = text.format(f"{DIR}/{name}");
		defer delete(path);
		fs.remove(path) catch fatal;
	}
	rmdir(DIR.ptr);
	return 0;
}
```

```text output
draft.txt       5
notes.txt       4
together        9
```

The names are yours, so the `defer` deletes each of them and then the slice. A name of a directory inside `dir` stands in the list as well. `fs.open` of one succeeds on macOS and Linux, and its `size` and `read` fail with a message.

### Searching and replacing in a file

A pattern literal of [chapter 3]({{% relref "03-values#pattern-literals" %}}) searches the text of a file, and its `replace` writes into a file as into every other sink.

```anti
//! name: dates
import anti.c;
import anti.fs;
import anti.io;
import anti.text;

extern fn mkdir(path: ?*byte, mode: c.uint) -> c.int;
extern fn rmdir(path: ?*byte) -> c.int;

const FROM: str = "dates-dir/bought.txt";
const TO: str = "dates-dir/turned.txt";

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
	mkdir("dates-dir".ptr, 448);
	fs.write_file(FROM, text.to_bytes("tea 2026-09-23\nmilk 2026-10-01\n")) catch fatal;
	turn_dates(FROM, TO) catch fatal;
	let data = fs.read_file(TO) catch fatal;
	defer delete(data);
	let turned = text.from_bytes(data) catch fatal;
	io.print(turned);
	fs.remove(FROM) catch fatal;
	fs.remove(TO) catch fatal;
	rmdir("dates-dir".ptr);
	return 0;
}
```

```text output
tea 23/09/2026
milk 01/10/2026
```

The matches and their groups are views of `data`, so it is deleted after the last use of them.

### What the module leaves out

- No function makes a directory, and none is meant to remove one. `mkdir` and `rmdir` of the C library do both, as the programs above show.
- No function asks whether a file exists. Open it and look at `e.code`, as [the settings](#settings-of-a-user) below do. A file that exists when you ask may be gone when you open it.
- A `File` has no function to jump to another place. It is read from the start to the end.

### How it works

`anti.fs` calls the C library through `src/rt/fs.c`. The C library keeps a buffer, a block of memory that collects small writes and reads. The system is called when the buffer is full or empty and not for each call of yours.

A `File` is a handle, two numbers of 8 bytes. One is the place of the file in a table of the runtime. The other counts how often that place was used again. A copy of a `File` names the same file. A call on one that was closed ends the program with "stale handle in `File.read`", in a dev build and in a release build.

Every file is opened as bytes, so Windows changes no line end. The path goes to the system as you wrote it.

Where it lives: `src/std/anti/fs.anti`, `src/rt/fs.c`, `src/rt/handle.c` and `src/rt/platform_posix.c`.

### What it costs

| Operation | Heap | Calls of the system |
|---|---|---|
| `open` with `close` | two blocks: the state of the file and a copy of its path for messages. The C library takes a buffer of its own | two |
| `read`, `write` | none | one per buffer that fills or empties |
| `flush` | none | one when bytes wait |
| `size` | none | a look at the kind of the file, and a move to its end and back |
| `read_file` | those of `open`, and one block of 4096 bytes that doubles until the file fits. The old block is freed at each step. The last one stays at 4096 bytes for a small file, and is up to twice the size of a larger one | those of `open` and one per buffer |
| `write_file` | those of `open` | those of `open` and the writes |
| `list` | one block for the slice and one per name, which you delete. The call takes a few more and frees them itself | one walk of the directory |
| `remove`, `rename` | a copy of each path, freed at once | one |
| Bytes of a `File` | 16 | |
| Locks | each call on a `File` takes the lock of the table of handles once, for one compare | |

`read_file` does not ask for the size first. A file may grow while it is read, and a pipe has no size.

### Pitfalls

- A path is relative to the directory the program was started in, as in every language. `os.program_dir()` gives the directory of the executable.
- `text.from_bytes(data)` shares the memory of `data`. A `delete(data)` ends the text as well.
- `write_file` empties a file that exists. `fs.Mode.Append` keeps its contents.
- A write that you never `flush` may fail without a word, on a full disk for example. `write_file` flushes for you.
- A crash in the middle of `write_file` leaves half a file. [The settings](#settings-of-a-user) below show the way around it.
- A dev build reports a file that is still open when the program ends, with ``a `File` was never closed``. A release build closes it and says nothing.

## Time and random numbers

### In short

`time.now()` reads a clock and gives a number. Read it twice and `time.Duration.between` gives the time that passed. `time.sleep` waits.

```anti
//! name: spans
import anti.io;
import anti.time;

fn main() -> int
{
	let start = time.now();
	time.sleep(time.Duration.milliseconds(5));
	let took = time.Duration.between(start, time.now());
	io.println(f"waited 5 ms or more: {took.as_milliseconds() >= 5}");

	let film = time.Duration.seconds(5400.0);
	let whole = film.add(time.Duration.seconds(900.0));
	io.println(f"with the break it takes {whole.as_seconds() / 60.0} minutes");
	return 0;
}
```

```text output
waited 5 ms or more: true
with the break it takes 105 minutes
```

A `time.Duration` is a span of time. The name of the function says the unit you give, and `as_seconds` and `as_milliseconds` give it back. So no number of yours stands for seconds in one place and for milliseconds in another.

`random.Random(seed)` makes a source of random numbers. The seed is a number you choose, and the same seed gives the same numbers on every machine.

```anti
//! name: throws
import anti.io;
import anti.random;

fn main() -> int
{
	let dice = random.Random(7);
	for turn in 1..4 {
		let one = dice.between(1, 6);
		let two = dice.between(1, 6);
		io.println(f"turn {turn}: {one} and {two}, together {one + two}");
	}
	return 0;
}
```

```text output
turn 1: 1 and 3, together 4
turn 2: 1 and 5, together 6
turn 3: 3 and 6, together 9
```

`between(1, 6)` includes the 1 and the 6. The output above is the same each time you start the program, which helps when you look for a mistake. A game that must differ each time takes its seed from the clock, as `random.Random(time.wall() as u64)`.

Do not use `Random` for a password or a secret. Someone who sees a few numbers can work out the next ones.

Cost: a `Duration` is 8 bytes and a `Random` 40. Neither the clock nor a random number allocates.

### What you know

Java has `System.nanoTime` and `Instant`, C has `clock_gettime`, and C++ the clocks of `std::chrono`. Each separates a clock that measures a span from one that tells the date. `rand` of C and `Math.random` of Java draw from one hidden generator.

### The feature

| Item of `anti.time` | Gives |
|---|---|
| `time.now()` | the nanoseconds since the program started, on a clock that never runs back |
| `time.wall()` | the nanoseconds since the start of 1970 in UTC, by the clock of the machine |
| `time.sleep(d)` | nothing. It waits, and returns at once for a span of 0 or less |
| `Duration.nanoseconds(n)`, `Duration.milliseconds(n)` | a span of a whole number |
| `Duration.seconds(s)` | a span of an `f64`, to the nearest nanosecond |
| `Duration.between(a, b)` | the span from the reading `a` to the reading `b` |
| `d.add(e)` | the sum of two spans |
| `d.as_milliseconds()`, `d.as_seconds()` | whole milliseconds as an `int`, and seconds as an `f64` |
| `d.count` | the nanoseconds, to compare two spans |

A nanosecond is a billionth of a second. Use `now` to measure and `wall` for a date.

A span holds at most 292 years. A larger number of milliseconds stops a dev build and wraps to a wrong span in a release build. `Duration.seconds` gives the longest span instead.

| Function of `Random` | Gives |
|---|---|
| `r.between(low, high)` | an `int`, both bounds included. A `high` below `low` gives `low` |
| `r.below(limit)` | a `u64` from 0 up to `limit`, without it |
| `r.fraction()` | an `f64` from 0.0 up to 1.0, without it |
| `r.boolean()` | `true` half the time |
| `r.next()` | a `u64` of 64 random bits |
| `r.reseed(seed)` | nothing. It starts the numbers of `seed` from the first |

### Trying again until a limit

A printer that is busy may be free a moment later. The program tries, waits twice as long each time, and gives up after ten seconds.

```anti
//! name: printer
import anti.io;
import anti.time;

class Printer
{
	busy: int = 2,

	fn start(self) may fail
	{
		if self.busy > 0 {
			self.busy -= 1;
			fail "the printer is busy";
		}
	}
}

fn start_within(p: *Printer, limit: time.Duration) -> int may fail
{
	let began = time.now();
	let pause = 1;
	let tries = 1;
	while true do {
		p.start() catch e {
			let spent = time.Duration.between(began, time.now());
			let left = limit.count - spent.count;
			if left <= 0 {
				fail f"gave up: {e.message}";
			}
			let wait = time.Duration.milliseconds(pause);
			if wait.count > left {
				wait = time.Duration.nanoseconds(left);
			}
			time.sleep(wait);
			pause *= 2;
			tries += 1;
			continue;
		};
		return tries;
	}
}

fn main() -> int
{
	let p = Printer { };
	let tries = start_within(&p, time.Duration.seconds(10.0)) catch fatal;
	io.println(f"started at try {tries}");
	return 0;
}
```

```text output
started at try 3
```

The pause doubles from one try to the next. The last one is cut to what is left, so the program gives up at ten seconds and not some seconds later.

The test compares `now` with the moment the work began. A count of the pauses would be wrong, since `sleep` may take longer than you ask and `start` takes time as well.

### A date from the clock

The library has no calendar. `wall` gives nanoseconds, and a day has 86400 seconds, so a date in UTC takes two small loops.

```anti
//! name: calendar
import anti.io;
import anti.time;

struct Date
{
	year: int,
	month: int,
	day: int,
}

fn days_of(year: int) -> int
{
	if year % 4 == 0 && (year % 100 != 0 || year % 400 == 0) {
		return 366;
	}
	return 365;
}

/// The date in UTC of `wall`, the nanoseconds since 1970.
fn date_of(wall: int) -> Date
{
	let days = wall / 1_000_000_000 / 86400;
	let year = 1970;
	while days >= days_of(year) do {
		days -= days_of(year);
		year += 1;
	}
	let lengths = [31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31];
	if days_of(year) == 366 {
		lengths[1] = 29;
	}
	let month = 0;
	while days >= lengths[month] do {
		days -= lengths[month];
		month += 1;
	}
	return Date { year: year, month: month + 1, day: days + 1 };
}

fn main() -> int
{
	for wall in [0, 951_782_400_000_000_000, 1_798_000_000_000_000_000] {
		let d = date_of(wall);
		io.println(f"{d.year}-{d.month:02}-{d.day:02}");
	}
	let today = date_of(time.wall());
	io.println(f"this program runs after 2025: {today.year > 2025}");
	return 0;
}
```

```text output
1970-01-01
2000-02-29
2026-12-23
this program runs after 2025: true
```

`{d.month:02}` writes two digits with a leading zero, so the dates also sort as text. The time zone of the user is not in `wall`. A program that needs it calls `localtime` of the C library.

### Shuffling

To shuffle, walk from the last card to the first and swap each with one at or before it. Each card is then equally likely to end at each place.

```anti
//! name: deck
import anti.io;
import anti.random;

const SUITS: [4]str = ["hearts", "spades", "clubs", "diamonds"];

fn shuffle(cards: []int, r: *random.Random)
{
	let i = cards.len - 1;
	while i > 0 do {
		let j = r.between(0, i);
		let kept = cards[i];
		cards[i] = cards[j];
		cards[j] = kept;
		i -= 1;
	}
}

fn main() -> int
{
	let cards: [52]int = [0; 52];
	for i in 0..52 {
		cards[i] = i;
	}
	let r = random.Random(7);
	shuffle(cards[0..52], &r);
	for card in cards[0..3] {
		io.println(f"{card % 13 + 1} of {SUITS[card / 13]}");
	}
	return 0;
}
```

```text output
11 of diamonds
1 of spades
12 of hearts
```

`shuffle` takes the generator as a parameter. A test hands it a fixed seed and knows the order that comes out.

### Chances

`fraction` runs from 0.0 up to 1.0, so it is below 0.05 in five of a hundred draws.

```anti
//! name: chests
import anti.io;
import anti.random;

enum Find { Gold, Silver, Rope, }

fn open_chest(r: *random.Random) -> Find
{
	let chance = r.fraction();
	if chance < 0.05 {
		return Find.Gold;
	}
	if chance < 0.30 {
		return Find.Silver;
	}
	return Find.Rope;
}

fn main() -> int
{
	let r = random.Random(1);
	let gold = 0;
	let silver = 0;
	for 0..1000 {
		switch open_chest(&r) {
			Find.Gold => gold += 1,
			Find.Silver => silver += 1,
			Find.Rope => {},
		}
	}
	io.println(f"1000 chests: {gold} with gold, {silver} with silver");
	return 0;
}
```

```text output
1000 chests: 43 with gold, 265 with silver
```

The second test asks for less than 0.30, and the first 0.05 of that is gold already. So a quarter of the chests hold silver.

### How it works

`now` and `wall` call `clock_gettime` of the system, and `QueryPerformanceCounter` and its sibling on Windows. The runtime reads the first clock once at the start of the program, and `now` gives the difference. A `Duration` is one `i64` that counts nanoseconds. It holds spans of 292 years.

`Random` holds four words that the seed fills, and each number takes two multiplications, a shift, two rotations and five exclusive ors on them. It is the generator xoshiro256\*\*. `below` and `between` draw again when a number falls in the last, incomplete part of the range. So no result is more likely than another.

Where it lives: `src/std/anti/time.anti`, `src/std/anti/random.anti`, `src/rt/init.c` and `src/rt/platform_posix.c`.

### What it costs

| Operation | Cost |
|---|---|
| A `Duration` | 8 bytes. Its functions are one or two operations on it |
| `now`, `wall` | one call of the runtime and one of the system library |
| `sleep` | the thread sleeps and takes no time of the processor |
| A `Random` | 40 bytes: the four words, and the table pointer of its class |
| `next`, `boolean`, `fraction` | the operations of the generator, with no call out of the program |
| `below`, `between` | the same and two divisions. A second draw is rare for a small range |
| Allocations and locks | none in the whole section |

### Pitfalls

- `wall` may run back when the clock of the machine is set. A span is measured with `now`.
- `sleep` waits at least the span, and the system may wake the program later.
- A `Random` made in a loop with one seed gives the same first number each turn. Make it once, before the loop.
- `r.next() % 6` makes some results a little more likely than others. `r.below(6)` does not.
- Two threads that share one `Random` race, and the compiler refuses to send one to a worker. Give each worker a seed and let it make its own.

## The environment and the user's directories

### In short

The environment is a list of named texts that the system hands to every program, such as `HOME`. `os.env(name)` gives one of them, or `none` when it is not set.

```anti
//! name: greetings
import anti.io;
import anti.os;

fn main() -> int
{
	let home = os.env("HOME") ?? "";
	let theme = os.env("SHOP_THEME") ?? "light";
	io.println(f"a home is set: {home.len > 0}, theme {theme}");
	if os.env("SHOP_DEBUG") != none {
		io.println("debugging");
	}
	let dir = os.program_dir();
	defer delete(dir);
	io.println(f"the program lives in a directory: {dir.len > 0}");
	return 0;
}
```

```text output
a home is set: true, theme light
the program lives in a directory: true
```

`os.program_dir()` is where the program itself lies. Use it to find files that you ship with the program.

`os.user_config_dir(app)` and two others say where the files of a user belong. Use them for settings and saved games, so that your program works from any directory.

Use an environment variable for what a person sets once for a machine, such as a colour theme or the address of a server. Use [an option of the command line](#the-command-line) for what changes from run to run.

Cost: `os.env` takes one block and frees it before it returns. Each directory is one text on the heap, which you delete.

### What you know

`System.getenv` of Java and `getenv` of C read a variable of the environment. None of the three languages knows the directories of the user, so a program builds the path itself.

### The feature

| Function | Gives |
|---|---|
| `os.env(name)` | a `?str`, a view of the environment that you do not delete |
| `os.args()` | the arguments of the command line, which `main` gets as well |
| `os.program_dir()` | the directory of the executable, as heap text. It is empty where the system does not name it |
| `os.user_config_dir(app)` | the directory for settings |
| `os.user_data_dir(app)` | the directory for files that the program needs again |
| `os.user_cache_dir(app)` | the directory for files that the program can make again |
| `os.SystemError.from_errno(subject)` | a new error for the last call of the C library that failed. Its `code` is the number of the system, and its message is `subject` with the text of the system |

The three user directories may fail, when the environment names no home. `app` is the name of your program. For an `app` of `greet` they are these:

| | macOS and Linux | Windows |
|---|---|---|
| settings | `~/.config/greet` | `%LOCALAPPDATA%\greet\config` |
| data | `~/.local/share/greet` | `%LOCALAPPDATA%\greet` |
| cache | `~/.cache/greet` | `%LOCALAPPDATA%\greet\cache` |

`~` is the directory in `HOME`. On macOS and Linux a user may move the first part, with the variables `XDG_CONFIG_HOME`, `XDG_DATA_HOME` and `XDG_CACHE_HOME`. The functions follow them when they hold an absolute path.

None of the functions makes the directory. A program does that before it writes there for the first time:

```anti
import anti.c;
import anti.io;
import anti.os;
import anti.text;

extern fn mkdir(path: ?*byte, mode: c.uint) -> c.int;

const EXISTS: int = 17;

/// Make the directory `path` unless it is there.
fn need_dir(path: str) may fail
{
	let named = text.to_c(path);
	defer delete(named);
	if mkdir(named.ptr, 448) != 0 {
		let e = os.SystemError.from_errno(path);
		if e.code != EXISTS {
			fail e;
		}
		delete(e);
	}
}

/// The directory for the settings of `app`, which exists when this returns.
fn settings_dir(app: str) -> str may fail
{
	let dir = try os.user_config_dir(app);
	need_dir(dir) catch e {
		delete(dir);
		fail e;
	};
	return dir;
}
```

`mkdir` gives 0 when it made the directory. The number 17 says that something of that name is there already, which is nearly always the directory. If it is a file, the first write below it reports that. `os.SystemError.from_errno(path)` gives the error of the C call that failed last, so it stands right after that call. A `~/.config` that does not exist makes the call fail with the number 2. Then make the parent first, in the same way.

### Settings of a user

The program keeps two settings in a file that a person can read and change. A missing file is no error: the first start uses the values of the struct. The directory is a parameter here, so a test uses one of its own. Your program passes the one of `settings_dir`.

```anti
//! name: settings
import anti.c;
import anti.fs;
import anti.io;
import anti.os;
import anti.text;

extern fn mkdir(path: ?*byte, mode: c.uint) -> c.int;
extern fn rmdir(path: ?*byte) -> c.int;

const NO_FILE: int = 2;

struct Settings
{
	volume: int = 80,
	full_screen: bool = false,
}

fn load(dir: str) -> Settings may fail
{
	let s = Settings { };
	let path = text.format(f"{dir}/settings.txt");
	defer delete(path);
	let data = fs.read_file(path) catch e {
		if e.code == NO_FILE {
			return s;
		}
		fail e;
	};
	defer delete(data);
	let all = text.from_bytes(data) catch e {
		fail f"{path}: {e.message}";
	};
	let lines = text.split(all, "\n");
	defer delete(lines);
	for i, line in lines {
		if text.trim(line).len == 0 || text.starts_with(text.trim(line), "#") {
			continue;
		}
		let at = text.find(line, "=") else { fail f"{path}, line {i + 1}: no `=`"; };
		let name = text.trim(line[0..at]);
		let value = text.trim(line[at + 1..line.len]);
		if name == "volume" {
			s.volume = text.parse_int(value) catch e {
				fail f"{path}, line {i + 1}: `volume` takes a number, found `{value}`";
			};
		} else if name == "full_screen" {
			if value != "yes" && value != "no" {
				fail f"{path}, line {i + 1}: `full_screen` takes `yes` or `no`, found `{value}`";
			}
			s.full_screen = value == "yes";
		} else {
			fail f"{path}, line {i + 1}: unknown setting `{name}`";
		}
	}
	return s;
}

fn save(dir: str, s: Settings) may fail
{
	let path = text.format(f"{dir}/settings.txt");
	defer delete(path);
	let part = text.format(f"{path}.new");
	defer delete(part);
	let screen = "no";
	if s.full_screen {
		screen = "yes";
	}
	let all = text.format(f"# written by the game\nvolume = {s.volume}\nfull_screen = {screen}\n");
	defer delete(all);
	try fs.write_file(part, text.to_bytes(all));
	try fs.rename(part, path);
}

fn main() -> int
{
	mkdir("settings-dir".ptr, 448);
	let s = load("settings-dir") catch fatal;
	io.println(f"first start: volume {s.volume}");
	s.volume = 35;
	s.full_screen = true;
	save("settings-dir", s) catch fatal;
	let again = load("settings-dir") catch fatal;
	io.println(f"next start: volume {again.volume}, full screen {again.full_screen}");
	for bad in [
		b"volume = 20\ncolour = red\n",
		b"volume = loud\n",
		b"# mine\nfull_screen = Yes\n",
		b"volume 20\n",
		b"\xff\xfe\n",
	] {
		fs.write_file("settings-dir/settings.txt", bad) catch fatal;
		load("settings-dir") catch e { io.println(e.message); };
	}
	fs.remove("settings-dir/settings.txt") catch fatal;
	rmdir("settings-dir".ptr);
	return 0;
}
```

```text output
first start: volume 80
next start: volume 35, full screen true
settings-dir/settings.txt, line 2: unknown setting `colour`
settings-dir/settings.txt, line 1: `volume` takes a number, found `loud`
settings-dir/settings.txt, line 2: `full_screen` takes `yes` or `no`, found `Yes`
settings-dir/settings.txt, line 1: no `=`
settings-dir/settings.txt: the bytes are no valid UTF-8
```

- `load` looks at the number of the failure. It gives the defaults for a file that is not there, and hands on every other failure.
- The message for a mistake names the file and the line, so the person knows where to look. The loop in `main` shows one of each kind. Bytes that are no UTF-8 have no lines yet, so that failure names the file alone.
- `full_screen` takes `yes` and `no` and refuses the rest. A program that took every other word as `no` would hide the mistake in `Yes`.
- `save` writes a second file and then renames it over the first. A program that crashes leaves the old settings or the new ones, and never half of a file. The promise does not cover a loss of power. A `save` that fails may leave the second file behind, and the next `save` overwrites it. On Windows `rename` refuses a target that exists, so remove it first there.

Use this form for a handful of settings that people edit. [Chapter 24]({{% relref "24-json" %}}) saves an object with everything it owns, for data that only the program reads.

### How it works

`os.env` asks the C library. It compares no names itself, so on Windows `Path` and `PATH` are the same variable. The three directories are built in Anti from the variables of the table above. `os.program_dir` asks the system for the path of the running file. So a link to the program, or a start from another directory, does not change the answer.

Where it lives: `src/std/anti/os.anti` and `src/rt/process.c`.

### What it costs

| Operation | Heap |
|---|---|
| `os.env` | a copy of the name, which the call gives back |
| `os.program_dir` and the three directories | one text, which the program deletes |
| `os.args` | none. The texts stay until the program ends |

### Pitfalls

- `os.env` gives a view. A C function that changes the environment ends it.
- A variable that is set to nothing gives `""`, not `none`.
- An empty name, or one with `=` in it, names no variable. `os.env` gives `none` for it.

## The command line

### In short

`args.Parser` reads the options that a person types after the name of the program. You declare each one, and the parser reads the line, reports mistakes and writes the help text.

```anti
//! name: jobs
import anti.args;
import anti.io;
import anti.text;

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
	let jobs = text.parse_int(p.text_of("jobs") ?? "") catch e {
		io.eprintln("--jobs takes a number");
		return 2;
	};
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

Started without an argument the program uses the fallback of `jobs`, which is 4. The parser gives every value as a text, and `text.parse_int` makes the number of it. With options and two files it prints this:

```sh
./jobs --jobs=8 -v a.txt b.txt
```

```text
8 jobs, 2 files, verbose true
a.txt
b.txt
```

A value that is no number is a mistake of the person who typed it. The program says so and ends with status 2:

```sh
./jobs --jobs=many
```

```text
--jobs takes a number
```

The program still takes 0 and -3. [A later part](#a-value-that-must-be-a-number) checks the range as well.

`flag` declares an option that is there or not. `value` declares one that takes a value. Each has a long name, one letter and a line of help. The letter is a byte: `b"v"` is the bytes of a text of one letter, and `b"v"[0]` is the first of them.

Use the parser as soon as a program has one option. For a program that takes file names alone, walk `argv` yourself, as [chapter 1]({{% relref "01-getting-started" %}}) does.

Cost: the parser is 120 bytes, one block for the options and one for the arguments. All of it is freed at the end of the block that declares it.

### What you know

C has `getopt`, which gives one letter after the other to a `switch`. Java and C++ leave the reading to a library.

### The feature

| Function | Does |
|---|---|
| `args.Parser(program, about)` | makes a parser. `about` is one line for the help text |
| `p.flag(name, letter, help)` | declares an option without a value. A `letter` of 0 means that it has none |
| `p.value(name, letter, help, fallback)` | declares an option with a value |
| `p.parse(argv)` | reads the line. It may fail |
| `p.given(name)` | says whether the person wrote the option |
| `p.text_of(name)` | gives the value or the fallback, and `none` for a name you never declared |
| `p.int_of(name, fallback)` | gives the value as an `int`, or its second argument when it is no number |
| `p.len()`, `p.at(i)` | the count of the arguments that are no option, and one of them as a `?str` |
| `p.help(out)` | writes the help text into a sink, such as `io.out()` |

`-h` and `--help` need no declaration. The program below hands nine lines to one parser after the other and prints what each gives.

```anti
//! name: options
import anti.args;
import anti.io;

fn run(line: []str) -> int
{
	let p = args.Parser("tally", "count the words of files");
	p.flag("lower", b"l"[0], "take `The` and `the` as one word");
	p.value("top", b"t"[0], "how many words to show", "10");
	p.value("out", 0, "write the result to a file", "");
	p.parse(line) catch e {
		io.println(f"tally: {e.message}");
		return 2;
	};
	if p.given("help") {
		p.help(io.out());
		return 0;
	}
	let top = p.int_of("top", 10);
	let lower = p.given("lower");
	let out = p.text_of("out") ?? "";
	io.println(f"top {top}, lower {lower}, out `{out}`");
	for i in 0..p.len() {
		let file = p.at(i) ?? "";
		io.println(f"  file {file}");
	}
	return 0;
}

fn main() -> int
{
	run(["tally", "a.txt", "b.txt"][0..3]);
	run(["tally", "-l", "--top=3", "--out", "x.txt", "a.txt"][0..6]);
	run(["tally", "--", "-odd-name.txt"][0..3]);
	run(["tally", "--topp", "3"][0..3]);
	run(["tally", "--top"][0..2]);
	run(["tally", "--lower=yes"][0..2]);
	run(["tally", "--top=many"][0..2]);
	run(["tally", "-lt", "3"][0..3]);
	run(["tally", "--help"][0..2]);
	return 0;
}
```

```text output
top 10, lower false, out ``
  file a.txt
  file b.txt
top 3, lower true, out `x.txt`
  file a.txt
top 10, lower false, out ``
  file -odd-name.txt
tally: unknown option: --topp
tally: the option has no value: --top
tally: the option takes no value: --lower=yes
top 10, lower false, out ``
tally: unknown option: -lt
usage: tally [options]
count the words of files

  -h, --help         write this text and stop
  -l, --lower        take `The` and `the` as one word
  -t, --top <value>  how many words to show
      --out <value>  write the result to a file
```

- A value stands after `=` or as the next argument, for the long name and for the letter. The next argument is taken as it stands, also when it starts with `-`. So `--top --lower` gives `top` the value `--lower`.
- `--` ends the options. Every argument after it is a file, also one that starts with `-`.
- `-` alone is an argument, and so is a negative number such as `-5`, unless you declared a digit as a letter.
- Letters do not combine. Write `-l -t 3` and not `-lt 3`.
- An option that stands twice takes its last value.

A failure of `parse` has one of three codes: `args.UNKNOWN_OPTION`, `args.MISSING_VALUE` and `args.FLAG_WITH_VALUE`.

### A value that must be a number

`int_of` says nothing about `--top=many`. It gives its second argument, as the run with that option above shows. A person who mistyped a number should hear about it. Take the text and read the number yourself.

```anti
//! name: numbers
import anti.args;
import anti.io;
import anti.text;

fn top_of(p: *args.Parser) -> int may fail
{
	let given = p.text_of("top") ?? "";
	let top = text.parse_int(given) catch e {
		fail f"--top takes a number, found `{given}`";
	};
	if top < 1 {
		fail f"--top takes 1 or more, found {top}";
	}
	return top;
}

fn main() -> int
{
	for value in ["5", "many", "0"] {
		let p = args.Parser("tally", "count the words of files");
		p.value("top", b"t"[0], "how many words to show", "10");
		let line = ["tally", "--top", value];
		p.parse(line[0..3]) catch fatal;
		let top = top_of(&p) catch e {
			io.println(e.message);
			continue;
		};
		io.println(f"top {top}");
	}
	return 0;
}
```

```text output
top 5
--top takes a number, found `many`
--top takes 1 or more, found 0
```

### How it works

`args.Parser` is written in Anti over the slice that `main` receives. It copies no text: names, help and values are views of your literals and of the command line. A look-up walks the options and compares the names. The runtime has taken its own options out of the slice before `main` runs, as [chapter 15]({{% relref "15-runtime-options" %}}) describes.

Where it lives: `src/std/anti/args.anti`.

### What it costs

| Operation | Cost |
|---|---|
| A `Parser` | 120 bytes. One block for the options and one for the arguments that are no option. Each has room for 8 and doubles when it is full |
| `flag`, `value` | no block of their own while there is room |
| `given`, `text_of`, `int_of` | a compare of the name with each option |
| A mistake in the line | the error, one object on the heap, and its message |

### Pitfalls

- `parse` reads from the second entry of the slice on, since the first is the name of the program.
- A misspelled name in your own `p.given("verbos")` is no error. It gives `false`.
- A failure of `parse` is the mistake of a user and no defect of the program. Print `e.message` to the standard error and end with a status other than 0. Many tools take 2 for it.

## A whole tool

### In short

`tally` counts the words of the files you name. It brings the chapter together: options, files that may be absent, and a status that a script can test.

```anti
//! name: tally
import anti.args;
import anti.collection.{List, Map};
import anti.fs;
import anti.io;
import anti.text;

/// Add the words of the file at `path` to `counts`.
fn count_words(path: str, lower: bool, counts: *Map<str, int>, texts: *List<str>) may fail
{
	let data = try fs.read_file(path);
	defer delete(data);
	let all = text.from_bytes(data) catch e {
		fail f"{path}: {e.message}";
	};
	let kept = "";
	if lower {
		kept = text.lower(all);
	} else {
		kept = text.copy(all);
	}
	texts.push(kept);
	for m in re"[A-Za-z]+".find_all(kept) {
		counts.set(m.text, (counts.get(m.text) ?? 0) + 1);
	}
}

fn show(counts: *Map<str, int>, top: int)
{
	let ranked = List<(str, int)> { };
	for pair in counts {
		ranked.push(pair);
	}
	collection.sort_by(ranked.items(), fn(a, b) { return a.1 > b.1; });
	for i, pair in ranked.items() {
		if i == top {
			break;
		}
		let (word, n) = pair;
		io.println(f"{n:>5} {word}");
	}
}

/// The value of `--top`, which is a number of 1 or more.
fn top_of(p: *args.Parser) -> int may fail
{
	let given = p.text_of("top") ?? "";
	let top = text.parse_int(given) catch e {
		fail f"--top takes a number, found `{given}`";
	};
	if top < 1 {
		fail f"--top takes 1 or more, found {top}";
	}
	return top;
}

fn main(argv: []str) -> int
{
	let p = args.Parser("tally", "count the words of files");
	p.flag("lower", b"l"[0], "take `The` and `the` as one word");
	p.value("top", b"t"[0], "how many words to show", "10");
	p.parse(argv) catch e {
		io.eprintln(f"tally: {e.message}");
		return 2;
	};
	if p.given("help") || p.len() == 0 {
		p.help(io.out());
		return 0;
	}
	let top = top_of(&p) catch e {
		io.eprintln(f"tally: {e.message}");
		return 2;
	};

	let counts = Map<str, int> { };
	let texts = List<str> { };
	defer collection.delete_all(&texts);
	let status = 0;
	for i in 0..p.len() {
		let path = p.at(i) ?? "";
		count_words(path, p.given("lower"), &counts, &texts) catch e {
			io.eprintln(f"tally: {e.message}");
			status = 1;
		};
	}
	show(&counts, top);
	return status;
}
```

```text output
usage: tally [options]
count the words of files

  -h, --help         write this text and stop
  -l, --lower        take `The` and `the` as one word
  -t, --top <value>  how many words to show
```

Without a file it writes the help text, which is what you see above. With a file `story.txt` of two lines, "The cat saw the dog." and "The dog ran.", it works like this:

```sh
./tally -l -t 2 story.txt
```

```text
    3 the
    2 dog
```

```sh
./tally --top=2 story.txt nofile.txt
```

```text
tally: nofile.txt: No such file or directory
    2 The
    2 dog
```

Four things make it a good tool.

- A file that is missing does not stop the others. The message goes to the standard error, so `./tally story.txt > result.txt` keeps it out of the result.
- The status is 0 when all went well, 1 when a file failed and 2 for a mistake in the command line. `--top=many` is such a mistake, and `top_of` reports it before the first file is read.
- The words in `counts` are views of the texts in `texts`. So the texts live as long as the map, and `collection.delete_all` frees them at the end.
- The work stands in functions that know nothing of the command line. A test calls `count_words` directly, as [chapter 19]({{% relref "19-tests" %}}) describes.

Cost: one text on the heap per file, the blocks of the map and of two lists, and those of the parser. The pattern adds the library that searches to the program, 340 to 390 KB by the target, as [chapter 3]({{% relref "03-values#pattern-literals" %}}) says.
