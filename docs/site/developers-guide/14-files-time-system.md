---
title: "Files, time and the system"
description: "How to read and write files, measure time, use random numbers and environment variables, find the directories of a program and its user, and read the options of a command line."
summary: "How a program uses the computer it runs on, with the modules `anti.fs`, `anti.time`, `anti.random`, `anti.os` and `anti.args`. You read whole files and files in parts, keep a log, list a directory, work with clocks and dates, use random numbers, save the settings of a user and read a command line. Every part has programs that you can run, and says how it works and what each call costs."
date: 2026-12-23T12:00:00+01:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 140
tags: [compilers, programming-languages]
keywords: [files, directories, time, random numbers, environment variables, command line]
---

When a program ends, everything in its memory is gone. To keep something, it must write a file. This chapter describes the modules of the standard library that connect your program to the computer it runs on. With them you read and write files, measure time and use random numbers. You also find out how the program was started and for which user.

Each section starts with a part called "In short". It says what the feature is for, shows a small program and gives the cost. If you are learning the language, read only those parts first. The parts after them show every function of the modules in use.

| What you want to do | Section |
|---|---|
| read or write a file, keep a log, list a directory | [Files](#files) |
| measure how long something takes, wait, or find the date | [Time and random numbers](#time-and-random-numbers) |
| throw dice or shuffle cards | [Time and random numbers](#time-and-random-numbers) |
| read an environment variable, or save the settings of a user | [The environment and the user's directories](#the-environment-and-the-users-directories) |
| read the options of a command line | [The command line](#the-command-line) |
| see everything together in one program | [A complete program](#a-complete-program) |

Three rules apply in the whole chapter:

- The operating system is the software that runs your computer, such as macOS. It can refuse a call, for example because a file does not exist. A function for which this can happen is marked `may fail`. You handle the error with `try` or `catch`, as [chapter 6]({{% relref "06-errors" %}}) describes. Writing into an open file is the only exception, and [a file in parts](#a-file-in-parts) shows how that works.
- Something that can be missing, such as an environment variable, has the type `?str`. You check whether it is there before you use it.
- Some functions return new memory on the heap, the part of memory where blocks stay until you free them. This chapter says so for each of them. You free that memory with `delete`.

[Chapter 1]({{% relref "01-getting-started" %}}) shows how to read the standard input and the arguments with `anti.io`. [The standard library]({{% relref "/standard-library" %}}) has tables with every function.

## Files

### In short

`fs.write_file(path, data)` writes a whole file, and `fs.read_file(path)` reads a whole file. A file contains bytes, not text, so you convert between the two:

- `text.to_bytes` gives the bytes of a text.
- `text.from_bytes` gives the text that is stored in bytes. It fails if the bytes are not valid UTF-8. UTF-8 is the usual way to store characters as bytes.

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

The program writes a shopping list, reads it back, prints it and removes the file. The file is created in the directory from which you start the program.

`read_file` returns memory on the heap, so you have to free it. The line `defer delete(data);` directly below the call does that at the end of `main`. `all` is a view of `data`: it uses the same bytes and has no memory of its own. That is why you delete only `data`. `catch fatal` ends the program with the error message if a call fails.

Use `read_file` and `write_file` for a file that fits in memory, which is nearly every file. If a file may be larger than that, or if it grows while you write it, open it and work on it in parts.

Cost: `read_file` reserves one block on the heap that you get back. It has 4096 bytes for a small file, and up to twice the size of the file for a larger one. `write_file` gives you no memory that you must free.

### Compared with Java, C and C++

Java reads a whole file with `Files.readString`, and closes a stream with try-with-resources. In C you open a `FILE *` with `fopen`, compare it with `NULL` and read `errno`. C++ has `std::ifstream`. Its destructor closes the file. If something fails, you notice it only when your program asks for it.

### All the rules

| Function | What it does |
|---|---|
| `fs.read_file(path)` | returns the bytes of the whole file, on the heap. For an empty file it returns an empty slice |
| `fs.write_file(path, data)` | writes the whole file. If the file does not exist, it is created. If it exists, it is emptied first |
| `fs.open(path, mode)` | opens a file so that you can read or write it in parts. It returns an `fs.File` |
| `fs.list(dir)` | returns the names in a directory. The slice and each name are on the heap |
| `fs.remove(path)` | removes a file. If the path is a directory, it fails with the code 21 |
| `fs.rename(from, to)` | moves a file, or gives it another name |
| `fs.make_dir(path)` | creates one directory. The directory above it must already exist |
| `fs.remove_dir(path)` | removes an empty directory |

All of these functions may fail with an `os.SystemError`. Its `message` contains the path and the explanation of the operating system. Its `code` is the number that the operating system uses for the error. Three of these numbers are the same on every target, and it is often useful to check for them:

| `e.code` | What it means |
|---:|---|
| 2 | the file or directory does not exist |
| 13 | you do not have permission |
| 17 | from `make_dir`: something with that name already exists. From `remove_dir`: the directory is not empty |

### The lines of a file

`text.split` cuts a text into parts, here at each newline. It returns a slice on the heap, which you delete. The parts themselves are views of the text, so you do not delete those.

Always store the slice in a variable first. If you call `split` directly in a `for`, you have no name for the slice. Then you cannot delete it, and its memory is never freed.

This program counts the lines of a file. It keeps the file in a directory of its own.

```anti
//! name: lines
import anti.fs;
import anti.io;
import anti.text;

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
	fs.make_dir("notes-dir") catch fatal;
	fs.write_file(PATH, text.to_bytes("tea\nmilk\nbread")) catch fatal;
	let n = count_lines(PATH) catch fatal;
	io.println(f"{n} things to buy");
	fs.remove(PATH) catch fatal;
	count_lines(PATH) catch e {
		io.println(e.message);
		yield 0;
	};
	fs.remove_dir("notes-dir") catch fatal;
	return 0;
}
```

```text output
3 things to buy
notes-dir/shopping.txt: No such file or directory
```

The second call of `count_lines` runs after the file has been removed, so it fails. The error message contains the path and the reason.

`fs.make_dir` creates the directory, and `fs.remove_dir` removes it when it is empty again. The programs below work in the same way. Each one writes into its own directory and removes it at the end.

### Counting the words of a file

This program reads a file, counts how often each word occurs and prints the three most frequent words.

```anti
//! name: words
import anti.collection.{List, Map};
import anti.fs;
import anti.io;
import anti.text;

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
	fs.make_dir("words-dir") catch fatal;
	fs.write_file(PATH, text.to_bytes(RHYME)) catch fatal;
	report(PATH, 3) catch fatal;
	fs.remove(PATH) catch fatal;
	fs.remove_dir("words-dir") catch fatal;
	return 0;
}
```

```text output
  3 rain
  2 go
  1 away
9 different words
```

`report` first changes the text to lower case, so that `Rain` and `rain` are the same word. The pattern `re"[a-z]+"` finds each word. The map `counts` stores how often each word was found. After that, the program copies the pairs to a list and sorts them by their count.

- `m.text` is a view of `small`, so no letters are copied. The map uses these views as its keys. Therefore `small` must exist as long as the map. At the end of a function, the last thing that you declared is cleaned up first. That is why the `defer` for `small` is written before the map is declared.
- `counts.get(m.text) ?? 0` gives 0 for a word that is not in the map yet.
- A map remembers the order in which its keys were added. The sort does not change the order of words with the same count. `away` was found before `come`, so it is printed first.

[Chapter 16]({{% relref "16-collections" %}}) describes `Map` and `List`. [Chapter 3]({{% relref "03-values#pattern-literals" %}}) describes patterns.

### A file in parts

`fs.open(path, mode)` opens a file and returns an `fs.File`. There are three modes:

- `fs.Mode.Read` reads the file. You get this mode if you leave the argument out.
- `fs.Mode.Write` writes the file. If the file already exists, it is emptied first.
- `fs.Mode.Append` writes at the end of the file and keeps what is there.

`Write` and `Append` create the file if it does not exist.

The program below writes a table row by row, and then copies the file. It copies through an array of 4096 bytes. So the copy would need no more memory for a file of a gigabyte.

```anti
//! name: table
import anti.fs;
import anti.io;
import anti.lang;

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
	fs.make_dir("copy-dir") catch fatal;
	write_table(FROM, 1000) catch fatal;
	let n = copy_file(FROM, TO) catch fatal;
	io.println(f"{n} bytes copied");
	fs.remove(FROM) catch fatal;
	fs.remove(TO) catch fatal;
	fs.remove_dir("copy-dir") catch fatal;
	return 0;
}
```

```text output
25000 bytes copied
```

- `read` fills the slice you give it and returns the number of bytes it read. At the end of the file it returns 0, and that ends the loop.
- `write` is not marked `may fail`, although the operating system may refuse to write, for example when the disk is full. The file remembers the first failure, and `flush` reports it. So call `try f.flush();` before `close` when you have written to a file. If you call `flush` again later, it reports the same failure again, because the file will never contain those bytes.
- `close` cannot fail. `defer f.close();` closes the file wherever the function ends.
- An `fs.File` is a `lang.Sink`, which is the interface for everything that you can write bytes to. This chapter calls such a value a sink. The function `put` receives an `f"..."` as a `lang.Format`, a text that is not put together yet. `f.write(out)` writes its parts one by one into the sink. So the program never needs memory for the complete text of a row.

One `read` may end in the middle of a line, or in the middle of a character of more than one byte. There are two ways to deal with this. You can work on the bytes only, as the copy does. Or you keep the part after the last newline and put it in front of the next bytes.

`f.size()` returns the size of the file in bytes, including everything you have written so far. It fails if the path refers to something without a size, such as a pipe. A pipe passes the output of one program to another.

### A log that stays small

The next program writes a log. It opens the file with `Append` for each line and closes it again. If the program crashes, the lines before the crash are therefore safe in the file. When the log is larger than a limit, `rename` gives it another name and a new log begins.

```anti
//! name: journal
import anti.fs;
import anti.io;
import anti.lang;
import anti.text;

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
	fs.make_dir("log-dir") catch fatal;
	for hour in 9..14 {
		note(hour, "backup finished") catch fatal;
	}
	show(OLD) catch fatal;
	show(LOG) catch fatal;
	fs.remove(OLD) catch fatal;
	fs.remove(LOG) catch fatal;
	fs.remove_dir("log-dir") catch fatal;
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

Each line has 22 bytes. After three lines the log has 66 bytes, which is more than the limit of 60. So the first three lines are moved to `server.old`, and the next two are in the new `server.log`.

`note` must close the file before it renames it. That is why `close` is written in the code itself and not in a `defer`. The program also needs no `flush`. The bytes that you write first wait in memory, as [how it works](#how-it-works) explains. `size` passes them to the operating system, and it fails if they cannot be written. If you leave out the call of `size`, call `flush` before `close`.

On macOS and Linux, `rename` replaces a file that already has the new name. Windows refuses the call in that case. In a program for Windows, remove the old file first.

### The names in a directory

`fs.list` returns the names in a directory, without the path. The names come in the order that the operating system gives, so sort them if a person will read them. The entries `.` and `..`, which stand for the directory itself and the one above it, are left out.

```anti
//! name: listing
import anti.collection;
import anti.fs;
import anti.io;
import anti.text;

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
	fs.make_dir(DIR) catch fatal;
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
	fs.remove_dir(DIR) catch fatal;
	return 0;
}
```

```text output
draft.txt       5
notes.txt       4
together        9
```

The program creates three files, and `show` lists only those whose names end in `.txt`. It opens each of them to find its size, and prints the total at the end.

The names and the slice are new memory on the heap. So the `defer` deletes each name and then the slice.

If `dir` contains another directory, its name is in the list too. On macOS and Linux, `fs.open` accepts such a name, but `size` and `read` then fail with a message.

### Searching and replacing in a file

You can search the text of a file with a pattern, which [chapter 3]({{% relref "03-values#pattern-literals" %}}) describes. The method `replace` of a pattern writes its result into a sink, so it can write directly into a file.

The program below reads dates such as `2026-09-23` and writes them as `23/09/2026`.

```anti
//! name: dates
import anti.fs;
import anti.io;
import anti.text;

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
	fs.make_dir("dates-dir") catch fatal;
	fs.write_file(FROM, text.to_bytes("tea 2026-09-23\nmilk 2026-10-01\n")) catch fatal;
	turn_dates(FROM, TO) catch fatal;
	let data = fs.read_file(TO) catch fatal;
	defer delete(data);
	let turned = text.from_bytes(data) catch fatal;
	io.print(turned);
	fs.remove(FROM) catch fatal;
	fs.remove(TO) catch fatal;
	fs.remove_dir("dates-dir") catch fatal;
	return 0;
}
```

```text output
tea 23/09/2026
milk 01/10/2026
```

The three pairs of parentheses in the pattern are groups. They match the year, the month and the day. In the replacement, `$3/$2/$1` puts them in the opposite order. The matches and their groups are views of `data`. So you may delete `data` only after the last use of them.

### What the module cannot do

- `make_dir` does not create the directories above it, and `remove_dir` does not remove what is inside. Call them once for each directory. Create directories from the top down, and remove them from the bottom up.
- There is no function that asks whether a file exists. Another program could remove the file between your question and your `open`. Instead, open the file and look at `e.code`, as the program in [the settings](#settings-of-a-user) does.
- You cannot jump to another place in a `File`. You read it from the start to the end.

### How it works

`anti.fs` calls the C library through `src/rt/fs.c`. The C library uses a buffer. This is a block of memory in which it collects the bytes of small reads and writes. So the operating system is not called for each `read` or `write` of yours. It is called when the buffer is full or empty, and when you call `flush`, `size` or `close`.

A `File` is a handle that consists of two numbers of 8 bytes. The first number is the position of the file in a table of the runtime, the code that is linked into every Anti program. The second number counts how often that position has been used again. If you copy a `File`, both copies refer to the same open file. If you use a file that is already closed, the second number no longer matches. The program then ends with "stale handle in `File.read`", in a dev build and in a release build.

Every file is opened as bytes. Windows therefore does not change the ends of lines. The path is passed to the operating system exactly as you wrote it.

In the source of the compiler: `src/std/anti/fs.anti`, `src/rt/fs.c`, `src/rt/handle.c` and `src/rt/platform_posix.c`.

### What it costs

| Operation | Memory on the heap | Calls to the operating system |
|---|---|---|
| `open` with `close` | three blocks: the state of the file, a copy of its path for error messages, and one that is freed when the call returns. The first `open` of a program also makes the table of handles. The C library reserves a buffer of its own | two |
| `read`, `write` | none | one each time the buffer is full or empty |
| `flush` | none | one, if there are bytes waiting |
| `size` | none | one to find out what kind of file it is. Then the position in the file moves to the end and back |
| `read_file` | the blocks of `open`, and one block of 4096 bytes that is doubled until the file fits. Each time, the old block is freed. You get the last block: 4096 bytes for a small file, and up to twice the size of a larger one | those of `open`, and one for each full buffer |
| `write_file` | the blocks of `open` | those of `open`, and the writes |
| `list` | one block for the slice and one for each name, which you delete. The call uses a few more blocks and frees them itself | one pass through the directory |
| `remove`, `rename` | a copy of each path, which is freed immediately | one |
| Storing a `File` | 16 bytes, not on the heap | |
| Locks | each call on a `File` takes the lock of the table of handles once, for one comparison. [Chapter 13]({{% relref "13-threads" %}}) explains locks | |

`read_file` does not ask for the size of the file first. A file may grow while it is read, and a pipe has no size.

### What to watch out for

- A relative path starts at the directory from which the program was started. This is the same in every language. `os.program_dir()` gives the directory of the executable.
- `text.from_bytes(data)` uses the same memory as `data`. After `delete(data)` you can no longer use the text either.
- `write_file` replaces the contents of a file that exists. Use `fs.Mode.Append` to keep them.
- If you never call `flush`, a write can fail without any message, for example because the disk is full. `write_file` calls `flush` for you.
- If the program crashes during `write_file`, only a part of the file may be written. [The settings](#settings-of-a-user) below show how to avoid this.
- If a file is still open when the program ends, a dev build reports ``a `File` was never closed``. A release build closes the file and says nothing.

## Time and random numbers

### In short

`time.now()` reads a clock and returns a number. To measure how long something takes, read the clock before and after it. `time.Duration.between` then gives the time that passed. `time.sleep` lets the program wait.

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

A `time.Duration` is a length of time. When you make one, the name of the function says which unit you use, such as `milliseconds` or `seconds`. When you read one, `as_seconds` and `as_milliseconds` say which unit you get. So you do not mix up seconds and milliseconds.

In the second part, a film of 5400 seconds and a break of 900 seconds together take 105 minutes.

`random.Random(seed)` makes a source of random numbers. The seed is a number that you choose. The same seed always gives the same series of numbers, on every machine.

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

`between(1, 6)` returns a number from 1 to 6, and both 1 and 6 are possible. The program prints the same output each time you start it. That helps when you search for a mistake. For a game that must be different each time, take the seed from the clock: `random.Random(time.wall() as u64)`.

Do not use `Random` for a password or a secret. If somebody sees a few of the numbers, they can calculate the next ones.

Cost: a `Duration` is 8 bytes and a `Random` is 40 bytes. Reading the clock and making a random number reserve no memory.

### Compared with Java, C and C++

Java has `System.nanoTime` and `Instant`, C has `clock_gettime`, and C++ has the clocks of `std::chrono`. All three have one clock to measure a length of time and another one for the date. Anti does the same. `rand` of C and `Math.random` of Java use one hidden generator for the whole program. In Anti you make the generator yourself.

### All the rules

These are the functions of `anti.time`:

| Item | What it gives |
|---|---|
| `time.now()` | the nanoseconds since the program started. This clock never goes back |
| `time.wall()` | the nanoseconds since the start of 1970 in UTC, the time without time zones, according to the clock of the computer |
| `time.sleep(d)` | nothing. It waits for the time `d`. If `d` is 0 or less, it returns immediately |
| `Duration.nanoseconds(n)`, `Duration.milliseconds(n)` | a duration from a whole number |
| `Duration.seconds(s)` | a duration from an `f64`, rounded to the nearest nanosecond |
| `Duration.between(a, b)` | the time from the clock reading `a` to the clock reading `b` |
| `d.add(e)` | the sum of two durations |
| `d.as_milliseconds()`, `d.as_seconds()` | the whole milliseconds as an `int`, and the seconds as an `f64` |
| `d.count` | the nanoseconds, which you can use to compare two durations |

A nanosecond is a billionth of a second. Use `now` to measure how long something takes, and `wall` to find the date.

A duration can be at most 292 years long. A larger number of milliseconds stops a dev build. In a release build it gives a wrong duration, because the number wraps around: it continues at the other end of its range. `Duration.seconds` does not do this and gives the longest possible duration instead.

These are the methods of `Random`:

| Method | What it gives |
|---|---|
| `r.between(low, high)` | an `int` from `low` to `high`, and both are possible. If `high` is lower than `low`, you get `low` |
| `r.below(limit)` | a `u64` from 0 up to `limit`, but never `limit` itself |
| `r.fraction()` | an `f64` from 0.0 up to 1.0, but never 1.0 itself |
| `r.boolean()` | a `bool` that is `true` half the time |
| `r.next()` | a `u64` with 64 random bits |
| `r.reseed(seed)` | nothing. It starts the series of `seed` from the beginning |

### Trying again until a limit

A printer that is busy now may be free a moment later. So this program tries again when the printer refuses. After each failed try it waits, each time twice as long as before. After ten seconds it gives up.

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

The printer in this example is busy for the first two tries, so the third one works.

`limit.count - spent.count` is the time that is left. The program never waits longer than that. Without this check, the program could wait some seconds longer than the limit allows.

The program compares `now` with the moment when it began. It would be wrong to add up the waiting times instead. `sleep` may take longer than you ask, and `start` takes time as well.

### A date from the clock

The library has no calendar, but you can calculate the date yourself. The result is the date in UTC, the time that is the same in the whole world and has no summer time. `wall` gives the nanoseconds since 1970, and a day has 86400 seconds. From these you get the days since 1970. Two small loops then find the year and the month.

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

`date_of` first subtracts whole years, as long as enough days are left. Then it does the same with the months of that year. What is left is the day. `days_of` takes care of leap years, which have 366 days.

`{d.month:02}` writes the month with two digits, with a zero in front if needed. Dates that are written like this are in the right order when you sort them as text.

`wall` knows nothing about the time zone of the user. If your program needs it, call `localtime` of the C library.

### Shuffling

To shuffle cards, go from the last card to the first. Swap each card with a random card that is at the same place or before it. Every place in the pile then has the same chance to get each card.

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

The numbers 0 to 51 stand for the 52 cards. `main` shuffles them and prints the first three.

`shuffle` receives the generator as a parameter. This makes it possible to test the function. A test passes a generator with a fixed seed, so it knows which order must come out.

### Making something happen with a certain chance

`fraction` returns a number from 0.0 up to 1.0. In five of a hundred cases on average, that number is below 0.05. You can use this to make something happen with a certain chance. In this game, a chest contains gold, silver or a rope.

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

The second `if` asks whether the number is below 0.30. The numbers below 0.05 are already handled, because they give gold. So the numbers from 0.05 up to 0.30 give silver, which is a quarter of all cases.

### How it works

`now` and `wall` call `clock_gettime` of the operating system. On Windows they call `QueryPerformanceCounter` and a similar function. The runtime reads the first clock once when the program starts, and `now` returns the difference. A `Duration` is one `i64` that counts nanoseconds. That number is large enough for 292 years.

`Random` contains four numbers of 64 bits, which are calculated from the seed. For each random number, it does two multiplications, a shift, two rotations and five exclusive ors on them. The last three are fast operations on the bits of a number. This generator is known as xoshiro256\*\*.

`below` and `between` must give every result the same chance. The 64-bit numbers cannot always be divided evenly over the possible results. For example, you cannot divide 10 numbers evenly over the 6 results of a dice. Some numbers at the end of the range are therefore left over. When the generator gives one of those, `below` and `between` take a new number. So no result is more likely than another.

In the source of the compiler: `src/std/anti/time.anti`, `src/std/anti/random.anti`, `src/rt/init.c` and `src/rt/platform_posix.c`.

### What it costs

| Operation | What it takes |
|---|---|
| A `Duration` | 8 bytes. Its functions do one or two operations on it |
| `now`, `wall` | one call to the runtime and one to the system library |
| `sleep` | the thread sleeps and uses no processor time |
| A `Random` | 40 bytes: the four numbers, and a pointer to the table that every object has for its class |
| `next`, `boolean`, `fraction` | the operations of the generator, without a call to code outside the program |
| `below`, `between` | the same, and two divisions. If the range is small, they almost never need a second number |
| Memory on the heap, and locks | none in this whole section |

### What to watch out for

- `wall` can go back when somebody sets the clock of the computer. Always use `now` to measure a length of time.
- `sleep` waits at least as long as you ask. The operating system may wake the program later.
- If you make a `Random` inside a loop with the same seed, you get the same first number each time. Make it once, before the loop.
- `r.next() % 6` makes some results a little more likely than others. Use `r.below(6)`, which does not have this problem.
- If two threads use the same `Random`, they change it at the same time, which is a race. The compiler therefore does not let you send one to a worker. Pass a seed to each worker instead, and let the worker make its own `Random`.

## The environment and the user's directories

### In short

The environment is a list of texts that the operating system gives to every program. Each text has a name, such as `HOME`. Such a text is called an environment variable. `os.env(name)` returns the text, or `none` if the variable is not set.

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

`SHOP_THEME` is not set here, so `??` gives `light`. `SHOP_DEBUG` is not set either, so the program does not print `debugging`.

`os.program_dir()` returns the directory that contains the program itself. Use it to find files that you deliver together with the program.

`os.user_config_dir(app)` and two similar functions return the directories for the files of a user. Use them for things such as settings and saved games. Your program then finds these files from whatever directory it is started.

Use an environment variable for something that a person sets once for a computer, such as a colour theme or the address of a server. Use [an option of the command line](#the-command-line) for something that changes from run to run.

Cost: `os.env` reserves one block of memory and frees it before it returns. Each function for a directory returns a text on the heap, which you delete.

### Compared with Java, C and C++

Java reads an environment variable with `System.getenv`, and C and C++ do so with `getenv`. None of these languages knows the directories of the user, so a program has to build the path itself.

### All the rules

| Function | What it returns |
|---|---|
| `os.env(name)` | a `?str`. It is a view of the environment, so you do not delete it |
| `os.args()` | the arguments of the command line. `main` can receive the same ones |
| `os.program_dir()` | the directory of the executable, as a text on the heap. It is empty if the operating system does not tell it |
| `os.user_config_dir(app)` | the directory for settings |
| `os.user_data_dir(app)` | the directory for files that the program needs again |
| `os.user_cache_dir(app)` | the directory for files that the program can make again |
| `os.SystemError.from_errno(subject)` | a new error for the last call to the C library that failed. Its `code` is the number of the operating system. Its message is `subject` followed by the text of the operating system |

The three functions for the directories of the user may fail. This happens when the environment does not contain a home directory. `app` is the name of your program. If `app` is `greet`, you get these directories:

| | macOS and Linux | Windows |
|---|---|---|
| settings | `~/.config/greet` | `%LOCALAPPDATA%\greet\config` |
| data | `~/.local/share/greet` | `%LOCALAPPDATA%\greet` |
| cache | `~/.cache/greet` | `%LOCALAPPDATA%\greet\cache` |

`~` stands for the directory in `HOME`. On macOS and Linux, a user can choose another place for the first part. They do so with the variables `XDG_CONFIG_HOME`, `XDG_DATA_HOME` and `XDG_CACHE_HOME`. The functions use such a variable if it contains an absolute path.

None of these functions creates the directory. Your program does that itself before it writes there for the first time:

```anti
import anti.fs;
import anti.os;

const EXISTS: int = 17;

/// Make the directory `path` unless it is there.
fn need_dir(path: str) may fail
{
	fs.make_dir(path) catch e {
		if e.code != EXISTS {
			fail e;
		}
	};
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

`need_dir` tries to create the directory. If that fails with the number 17, something with that name already exists, and that is nearly always the directory. If it is a file instead, your first attempt to write below it reports the problem.

The directory above it may be missing too, for example if there is no `~/.config`. The call then fails with the number 2. In that case, create the directory above it first, in the same way.

### Settings of a user

This program keeps two settings in a text file, which a person can read and change. A missing file is not an error. When the program starts for the first time, it uses the default values of the struct. The directory is a parameter of `load` and `save`, so that a test can use its own directory. Your program passes the directory that `settings_dir` returns.

```anti
//! name: settings
import anti.fs;
import anti.io;
import anti.os;
import anti.text;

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
	fs.make_dir("settings-dir") catch fatal;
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
	fs.remove_dir("settings-dir") catch fatal;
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

- `load` looks at the code of the error. If the file does not exist, it returns the default values. For every other error, it fails with that error.
- The message for a mistake contains the file and the line, so the person knows where to look. The loop in `main` shows one mistake of each kind. If the bytes are not valid UTF-8, the file cannot be cut into lines yet. That message therefore contains only the name of the file.
- `full_screen` accepts `yes` and `no` and nothing else. If the program treated every other word as `no`, the person would not notice the mistake in `Yes`.
- `save` first writes a second file, and then renames it to the name of the first. If the program crashes, you have either the old settings or the new ones, but never half of a file. This is not guaranteed when the computer loses power. If `save` fails, the second file may stay behind, and the next `save` overwrites it. On Windows, `rename` refuses a name that already exists, so remove that file first.

This way of working is good for a few settings that people edit. For data that only the program reads, [chapter 24]({{% relref "24-json" %}}) shows how to save an object together with everything it owns.

### How it works

`os.env` asks the C library and does not compare the names itself. So on Windows, `Path` and `PATH` are the same variable.

The three functions for the directories of the user are written in Anti. They build the path from the variables in the table above. `os.program_dir` asks the operating system for the path of the running file. The answer is therefore the same if you start the program through a link, or from another directory.

In the source of the compiler: `src/std/anti/os.anti` and `src/rt/process.c`.

### What it costs

| Operation | Memory on the heap |
|---|---|
| `os.env` | a copy of the name, which is freed before the call returns |
| `os.program_dir` and the three directories of the user | one text, which your program deletes |
| `os.args` | none. The texts exist until the program ends |

### What to watch out for

- `os.env` returns a view of the environment. If a C function changes the environment, you can no longer use that view.
- A variable can be set to an empty text. You then get `""` and not `none`.
- An empty name, or a name that contains `=`, cannot be the name of a variable. `os.env` returns `none` for it.

## The command line

### In short

`args.Parser` reads the options that a person types after the name of your program. You first tell the parser which options exist. The parser then reads the command line, reports mistakes, and writes the help text for you.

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

This is the output if you start the program without arguments. `jobs` then has its default value, which is 4. The parser returns every value as a text, so the program converts it to a number with `text.parse_int`. Here is a run with two options and two files:

```sh
./jobs --jobs=8 -v a.txt b.txt
```

```text
8 jobs, 2 files, verbose true
a.txt
b.txt
```

If the value is not a number, the person made a mistake when typing. The program says so and ends with status 2:

```sh
./jobs --jobs=many
```

```text
--jobs takes a number
```

The program still accepts 0 and -3, although neither makes sense for `--jobs`. [A later part](#a-value-that-must-be-a-number) shows how to check the range as well.

There are two kinds of options. `flag` declares an option that is either there or not, such as `--verbose`. `value` declares an option with a value, such as `--jobs=8`. Each option has a long name, a short name of one letter, and a line for the help text. You pass the letter as a byte. `b"v"` gives the bytes of a text with one letter, and `b"v"[0]` is the first of these bytes.

Use the parser as soon as your program has one option. If your program accepts only file names, go through `argv` yourself, as [chapter 1]({{% relref "01-getting-started" %}}) does.

Cost: the parser takes 120 bytes, one block of memory for the options and one for the arguments. Everything is freed at the end of the block of code in which you declare the parser.

### Compared with Java, C and C++

C has `getopt`, which returns one letter after another, and you handle each of them in a `switch`. The standard libraries of Java and C++ have nothing for this, so you use another library.

### All the rules

| Function | What it does |
|---|---|
| `args.Parser(program, about)` | makes a parser. `about` is one line for the help text |
| `p.flag(name, letter, help)` | declares an option without a value. Use 0 as the `letter` if the option has no short name |
| `p.value(name, letter, help, fallback)` | declares an option with a value. `fallback` is the default value |
| `p.parse(argv)` | reads the command line. It may fail |
| `p.given(name)` | says whether the person wrote the option |
| `p.text_of(name)` | returns the value, or the default value if the option was not given. It returns `none` for a name that you never declared |
| `p.int_of(name, fallback)` | returns the value as an `int`. If the value is not a number, or if you never declared the name, it returns the second argument |
| `p.len()`, `p.at(i)` | return how many arguments are not options, and one of these arguments as a `?str` |
| `p.help(out)` | writes the help text into a sink, such as `io.out()` |

The options `-h` and `--help` always exist, so you do not declare them. The program below shows what the parser makes of nine different command lines.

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

The output follows the nine calls of `run` in `main`. These are the rules behind it:

- You write a value after `=` or as the next argument. Both work for the long name and for the letter. The next argument is always used as the value, even if it starts with `-`. So `--top --lower` gives `top` the value `--lower`.
- `--` marks the end of the options. Every argument after it is a file, even if it starts with `-`.
- A single `-` is a normal argument and not an option. The same is true for a negative number such as `-5`, unless you declared a digit as a letter.
- You cannot combine letters. Write `-l -t 3` and not `-lt 3`.
- If an option occurs twice, the last value is used.

When `parse` fails, the error has one of three codes: `args.UNKNOWN_OPTION`, `args.MISSING_VALUE` or `args.FLAG_WITH_VALUE`.

### A value that must be a number

`int_of` does not report a value such as `--top=many`. It returns its second argument, as you saw in the run with that option above. But a person who made a typing mistake should be told about it. To do that, get the value as a text and convert it yourself.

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

`top_of` reports two different mistakes. `many` is not a number, and 0 is a number that makes no sense here.

### How it works

`args.Parser` is written in Anti. It works on the slice that `main` receives and copies no text. The names, the help lines and the values are views of the texts in your program and of the command line. To find an option, the parser goes through all options and compares the names. The runtime has options of its own. It removes those from the slice before `main` starts, as [chapter 15]({{% relref "15-runtime-options" %}}) describes.

In the source of the compiler: `src/std/anti/args.anti`.

### What it costs

| Operation | What it takes |
|---|---|
| A `Parser` | 120 bytes. One block of memory for the options, and one for the arguments that are not options. Each has space for 8 and is doubled when it is full |
| `flag`, `value` | no memory of their own, as long as there is space in the block |
| `given`, `text_of`, `int_of` | a comparison of the name with each option |
| A mistake in the command line | the error, which is an object on the heap, and its message |

### What to watch out for

- `parse` starts at the second entry of the slice, because the first one is the name of the program.
- If you make a typing mistake in your own code, such as `p.given("verbos")`, you get no error. The call returns `false`.
- When `parse` fails, the user made a mistake and not your program. Print `e.message` to the standard error, and end with a status other than 0. Many tools use 2 for this.

## A complete program

### In short

The program `tally` counts the words of the files that you name. It uses most of what this chapter describes: options, files that may be missing, and a status that a script can check.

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

Without a file, the program prints its help text, which is the output that you see above. Suppose you have a file `story.txt` with two lines. The first is "The cat saw the dog." and the second is "The dog ran." The next run prints the two most frequent words. Because of `-l`, `The` and `the` count as one word:

```sh
./tally -l -t 2 story.txt
```

```text
    3 the
    2 dog
```

This run does not use `-l`, so `The` and `the` are different words. It also names a file that does not exist:

```sh
./tally --top=2 story.txt nofile.txt
```

```text
tally: nofile.txt: No such file or directory
    2 The
    2 dog
```

Four things make this program useful as a tool:

- A missing file does not stop the work on the other files. The message goes to the standard error. If you run `./tally story.txt > result.txt`, the message is not mixed with the result.
- The status is 0 if everything went well, 1 if a file failed, and 2 if there was a mistake in the command line. `--top=many` is such a mistake. `top_of` reports it before the program reads the first file.
- The words in `counts` are views of the texts in the list `texts`. So those texts must exist as long as the map. `collection.delete_all` frees them at the end.
- `count_words` and `show` do the work, and they do not use the command line. A test can therefore call `count_words` directly, as [chapter 19]({{% relref "19-tests" %}}) describes.

Cost: one text on the heap for each file, the blocks of the map and of two lists, and those of the parser. The program uses a pattern, so it also contains the library that searches text. That library takes 340 to 390 KB, depending on the target, as [chapter 3]({{% relref "03-values#pattern-literals" %}}) says.
