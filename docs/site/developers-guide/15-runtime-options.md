---
title: "Runtime options"
description: "The three options that every Anti program takes from its command line: the threads of the pool, a stack trace per error and the seed of the hashes."
summary: "The three options that the runtime of a program takes from its command line. When to use each, a program that shows it, how the runtime reads them and what they cost."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 150
tags: [compilers, programming-languages]
keywords: [runtime options, command line, worker pool, backtrace, hash seed]
---

The runtime is the small library in C that is part of every Anti program. It starts the program, keeps the threads and makes the errors. Three things about it can be set when a program starts, without building the program again.

You set them on the command line, with options that start with `--anti.`. Every program has them, and you write no code for it.

| You want to | Option |
|---|---|
| use fewer threads, or find out whether threads cause a mistake | [`--anti.threads`](#the-number-of-threads) |
| know which calls led to an error in a release program | [`--anti.backtrace`](#a-stack-trace-for-each-error) |
| run a test twice with the same tables in memory | [`--anti.hash_seed`](#the-seed-of-the-hashes) |

These options belong to the runtime alone. The options of your own program go through `args.Parser`, which [chapter 14]({{% relref "14-files-time-system#the-command-line" %}}) describes.

## The options of the runtime

### In short

Write the option after the name of the program, before or after its own arguments. The runtime takes it away before `main` runs, so your program never sees it.

```anti
//! name: settings
import anti.io;

fn main(args: []str) -> int
{
	io.println(f"{args.len - 1} arguments");
	for arg in args[1..args.len] {
		io.println(arg);
	}
	return 0;
}
```

```text output
0 arguments
```

With two options of the runtime and an argument of its own it counts the argument alone:

```sh
./settings --anti.threads=4 --anti.backtrace file.txt
```

```text
1 arguments
file.txt
```

`anti run` hands on what stands after `--`, so there you write `anti run -- --anti.threads=4 file.txt`.

You need none of the options in daily use. Without them a program uses all cores, keeps no trace in a release build, and draws a new seed each time.

Cost: every program looks at the start of each of its arguments once, before `main`. An option that you do not give costs nothing more.

### What you know

Java reads `-D` properties and the environment, and each library adds a file of its own. A C or C++ program parses `argv` with `getopt` and calls `getenv`. The settings of the runtime of a language, such as the thread count of a pool, are scattered over environment variables.

### The feature

| Option | Value | Without it | Read by |
|---|---|---|---|
| `--anti.threads=<n>` | a count from 1 to 2147483647 | one thread per processor | the worker pool, [chapter 13]({{% relref "13-threads" %}}) |
| `--anti.backtrace` | none | on in a dev build, off in a release build | the capture of the frames of an error, [chapter 6]({{% relref "06-errors#error-origins-and-stack-traces" %}}) |
| `--anti.hash_seed=<n>` | a number from 0 to 18446744073709551615 | a random number of the system | the hashing collections, [chapter 16]({{% relref "16-collections#hashing-and-its-seed" %}}) |

The runtime takes every argument that starts with `--anti.` and hands the rest to `main` in their order. An option given twice takes its last value. The value stands after `=`, and never as the next argument.

### The number of threads

`thread.parallel` and `thread.start` of [chapter 13]({{% relref "13-threads" %}}) run their work on a pool of threads. Together with the thread that calls `parallel` there is one for each processor of the machine. Give a smaller number for these reasons:

- The machine has other work, and your program should leave some of it free.
- You measure how the time falls with one, two and four threads.
- An answer is sometimes wrong. With one thread `parallel` runs every chunk in order in the calling thread. An answer that stays wrong has another cause.

The program adds a million numbers in chunks. Its answer is the same with any number of threads, since the chunks do not depend on it.

```anti
//! name: adding
import anti.io;
import anti.thread;

worker fn sum(chunk: []int) -> int
{
	let total = 0;
	for n in chunk {
		total += n;
	}
	return total;
}

fn main() -> int
{
	let numbers = alloc [1000000]int;
	defer delete(numbers);
	for i in 0..numbers.len {
		numbers[i] = i;
	}
	let parts = thread.parallel(numbers, 50000, sum);
	defer delete(parts);
	let total = 0;
	for p in parts {
		total += p;
	}
	io.println(f"{total} from {parts.len} chunks");
	return 0;
}
```

```text output
499999500000 from 20 chunks
```

`./adding --anti.threads=1` prints the same line and starts no thread.

A number above the count of processors gives you that many threads, the one that calls `parallel` among them. They then take turns. That helps only when the threads wait most of the time.

### A stack trace for each error

An error of Anti knows the file and the line of its `fail`. A stack trace adds the calls that led there. A dev build keeps one for each error, and a release build does not. When a user reports a failure that you cannot explain, ask for a run with `--anti.backtrace`.

With the option a release build also writes the calls after a failure that ends the program, such as the stale handle of a second `join`. Without it, the message stands alone.

```anti
//! name: basket
import anti.io;

fn price_of(item: str) -> int may fail
{
	if item == "tea" {
		return 3;
	}
	fail f"no price for {item}";
}

fn total(items: []str) -> int may fail
{
	let sum = 0;
	for item in items {
		let price = try price_of(item);
		sum += price;
	}
	return sum;
}

fn main() -> int
{
	let basket = ["tea", "salt"];
	let cost = total(basket[0..2]) catch e {
		io.println(f"{e}");
		return 0;
	};
	io.println(f"{cost}");
	return 0;
}
```

```text output
no price for salt
```

`f"{e}"` writes the whole error, with its trace when it has one. The same program, started with the option, shows this. The addresses differ from run to run, and the path is shortened here.

```sh
./basket --anti.backtrace
```

```text
no price for salt
module 0 9aeac628531e07beed5a5fd65eb1553ab98e3f03d5a7e100cbb57fe915a8c89f 0x00000001004a8000 basket
module 1 - 0x00000001864a5000 /usr/lib/dyld
0x00000001004a8884 0+0x884
0x00000001004aa2bc 0+0x22bc
0x00000001864c54e4 1+0x204e4
```

Each of the last three lines is one call, as an address. `anti symbols resolve` turns the addresses into names and lines on your own machine, as [chapter 18]({{% relref "18-the-tool#anti-symbols" %}}) describes. It needs the file `<program>-symbols.zip` that `anti build --release` wrote with the program. Keep that file for every version you give away. There are fewer lines than calls in the source, since a release build puts small functions into their callers.

### The seed of the hashes

A `Map` and a `Set` find a key by a number computed from it, the hash. The runtime mixes a secret number into each hash, the seed, and draws a new one at each start. Without it a person who sends data to your program could choose keys that all land in the same place. The table would then be slow to search.

The seed changes where the keys lie in memory and nothing else. A walk over a map gives the keys in the order they came in, with any seed.

```anti
//! name: tables
import anti.collection.{Map};
import anti.io;
import anti.lang;

fn main(args: []str) -> int
{
	let ages = Map<str, int> { };
	ages.set("cas", 31);
	ages.set("ann", 28);
	io.println(f"{ages}");
	if args.len > 1 && args[1] == "seed" {
		io.println(f"seed {lang.hash_seed()}");
	}
	return 0;
}
```

```text output
{"cas": 31, "ann": 28}
```

```sh
./tables --anti.hash_seed=7 seed
```

```text
{"cas": 31, "ann": 28}
seed 7
```

Fix the seed when you compare two runs in every detail, as in a measurement. A program that takes data from strangers should run without the option.

`lang.hash_seed()` gives the seed. Print it in a report of a run that you may want to repeat.

### What the runtime refuses

The runtime refuses each of the following with a message on standard error and the exit status 70, before `main` runs.

- An option under `--anti.` that it does not have.
- A value an option does not take, such as `--anti.threads=many`.
- `--anti.threads` or `--anti.hash_seed` without a value, and `--anti.backtrace` with one.

```sh
./settings --anti.colour=red
```

```text
anti: unknown runtime option `--anti.colour`
```

```sh
./settings --anti.threads=many
```

```text
anti: --anti.threads takes a count from 1 to 2147483647, found many
```

### How antic builds it

The compiler builds nothing for the options. They are code of the runtime that runs before `main`, in every program.

The start of the runtime walks the arguments once. An argument that does not start with `--anti.` moves down into the slice `main` receives. Each other one is compared with the three names. Its value goes to the place its reader reads, the count of the pool, the flag of the backtraces or the seed. All of it runs on the one thread there is, so no value has a lock.

The pool reads its count when it starts and at each piece of work it is given. A `Map` or a `Set` reads the seed when it takes its first memory. `fail` reads the flag when it makes an error.

Where it lives: `src/rt/start.c` for the walk of the arguments and `src/rt/conf.c` for the options.

### What it costs

The costs are the same in dev and in release.

| Cost | Count |
|---|---|
| At the start of every program | one walk of the arguments, one compare of up to seven bytes per argument |
| A reader of an option | one load, which is atomic for the seed |
| Bytes in the program | the names and the messages of the three options, in every program |
| Allocations and locks | 0 |
| `--anti.threads=<n>` | up to `n` threads, at the first call that needs the pool |
| `--anti.backtrace` | a walk of the stack and two blocks of the heap per new error, as [chapter 6]({{% relref "06-errors#error-origins-and-stack-traces" %}}) counts |
| `--anti.hash_seed=<n>` | nothing |

The options set the runtime alone. The settings of a program's own go through its own command line, which the module `anti.args` reads. A setting that never changes after the build is a constant, which costs nothing at run time.

### Pitfalls

- A `--` does not end the options of the runtime. It takes `--anti.` arguments after it as well. Write `./--anti.txt` for a file with such a name.

For a Java programmer:

- No environment variable and no file sets an option of the runtime. The command line is the one place.
- An unknown option is an error at the start. A mistyped one does not pass silently.

For a C programmer:

- `main` never sees an `--anti.` argument, and `os.args()` does not hold it either. A program cannot define an option of its own under that prefix.

For a C++ programmer:

- A library for C reads no option, since the `main` of the program is C. Its pool takes the count of the machine.
