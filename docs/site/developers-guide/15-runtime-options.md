---
title: "Runtime options"
description: "The three options that the runtime of a program takes from its command line."
summary: "The three options that the runtime of a program takes from its command line, how it reads them and what they cost."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-02T12:00:00+01:00
draft: true
weight: 150
tags: [compilers, programming-languages]
keywords: [runtime options, command line, worker pool, backtrace, hash seed]
---

The runtime of a program has three options of its own, which it takes from the command line before `main` runs.

## The options of the runtime

### What you know

Java reads `-D` properties and the environment, and each library adds a file of its own. A C or C++ program parses `argv` with `getopt` and calls `getenv`. The settings of the runtime of a language, such as the thread count of a pool, are scattered over environment variables.

### The feature

| Option | Value | Read by |
|---|---|---|
| `--anti.threads=<n>` | a count from 1 to 2147483647 | the worker pool, [chapter 13]({{% relref "13-threads" %}}) |
| `--anti.backtrace` | none | the capture of the frames of an error in a release build, [chapter 6]({{% relref "06-errors" %}}) |
| `--anti.hash_seed=<n>` | a number from 0 to 18446744073709551615 | the hashing collections, [chapter 16]({{% relref "16-collections" %}}) |

The runtime takes every argument that starts with `--anti.` and hands the rest to `main` in their order. An option given twice takes its last value.

The runtime refuses each of the following with a message on standard error and the exit status 70, before `main` runs.

- An option under `--anti.` that it does not have.
- A value an option does not take, such as `--anti.threads=many`.
- `--anti.threads` or `--anti.hash_seed` without a value, and `--anti.backtrace` with one.

```anti
//! name: settings
import anti.io;
import anti.text;

fn main(args: []str) -> int
{
	let line = f"{args.len - 1} arguments";
	io.println(line);
	free(line.ptr);
	return 0;
}
```

```text output
0 arguments
```

The test runs the program with no argument. With options and an argument of its own it counts the argument alone.

```sh
./settings --anti.threads=4 --anti.backtrace file.txt
```

```text
1 arguments
```

```sh
./settings --anti.colour=red
```

```text
anti: unknown runtime option `--anti.colour`
```

### How antic builds it

The compiler builds nothing for the options. They are code of the runtime that runs before `main`, in every program.

The start of the runtime walks the arguments once. An argument that does not start with `--anti.` moves down into the slice `main` receives. Each other one is compared with the three names. Its value goes to the place its reader reads, the count of the pool, the flag of the backtraces or the seed. All of it runs on the one thread there is, so no value has a lock.

The pool reads its count when it starts, at the first `dispatch` or `parallel`, and a `parallel` without `by` reads it again for its count of chunks.

Where it lives: `src/rt/start.c` for the walk of the arguments and `src/rt/conf.c` for the options.

### What it costs

The costs are the same in dev and in release.

| Cost | Count |
|---|---|
| At the start of every program | one walk of the arguments, one compare of seven bytes per argument |
| A reader of an option | one load |
| Bytes in the program | the names and the messages of the three options, in every program |
| Allocations, locks, atomic operations | 0 |

The options set the runtime alone. The settings of a program's own go through the modules of the standard library: `anti.args` for its command line and `anti.config` for a file of its own. A setting that never changes after the build is a constant, which costs nothing at run time.

### Pitfalls

For a Java programmer:

- No environment variable and no file sets an option of the runtime. The command line is the one place.
- An unknown option is an error at the start. A mistyped one does not pass silently.

For a C programmer:

- `main` never sees an `--anti.` argument. A program cannot define an option of its own under that prefix.

For a C++ programmer:

- A library for C reads no option, since the `main` of the program is C. Its pool takes the count of the machine.
