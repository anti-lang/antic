---
title: "Runtime options"
description: "Three options that every Anti program accepts on its command line. They set the number of threads, stack traces for errors and the seed of the hashes."
summary: "Three options that every Anti program accepts on its command line. When you use each of them, with example programs, what happens when an option is wrong, and what the options cost."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 150
tags: [compilers, programming-languages]
keywords: [runtime options, command line, worker pool, backtrace, hash seed]
---

Every Anti program contains the runtime, a small library written in C. The runtime starts your program, manages its threads and creates its errors. You can change three things about the runtime when you start a program. You do not have to build the program again.

You do this with options on the command line. Their names start with `--anti.`. Every Anti program accepts them, and you do not have to write any code for this.

| You want to | Option |
|---|---|
| use fewer threads, or find out if a mistake is caused by threads | [`--anti.threads`](#the-number-of-threads) |
| see which function calls led to an error in a release build | [`--anti.backtrace`](#a-stack-trace-for-each-error) |
| run a test twice with exactly the same tables in memory | [`--anti.hash_seed`](#the-seed-of-the-hashes) |

These options are only for the runtime. If your program needs options of its own, use `args.Parser`, which [chapter 14]({{% relref "14-files-time-system#the-command-line" %}}) describes.

## The options of the runtime

### In short

You write the option after the name of the program. It can be before or after the arguments of the program itself. The runtime removes the option before `main` runs, so your program does not see it.

This program prints how many arguments it received, and then the arguments:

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

Now start it with two options of the runtime and one argument of its own:

```sh
./settings --anti.threads=4 --anti.backtrace file.txt
```

The program only counts its own argument:

```text
1 arguments
file.txt
```

If you start the program with `anti run`, write the options after `--`. Everything after `--` is passed to your program: `anti run -- --anti.threads=4 file.txt`.

You do not need these options in daily use. This is what a program does without them:

- It uses one thread for each processor of the computer.
- A release build stores no stack trace with an error. A stack trace is the list of function calls that led to the error.
- It chooses a new random seed each time it starts. The seed is a number that the collections `Map` and `Set` use. It is explained below.

Cost: before `main`, every program looks once at the start of each of its arguments. If you do not use the options, there is no other cost.

### Compared with Java, C and C++

In Java you set such things with `-D` properties or environment variables, and many libraries also read a file of their own. A C or C++ program reads its options from `argv`, for example with `getopt`, and environment variables with `getenv`. Settings of the language's own runtime, such as the number of threads in a pool, are spread over different environment variables.

### All the rules

| Option | Value | Without the option | Used by |
|---|---|---|---|
| `--anti.threads=<n>` | a number from 1 to 2147483647 | one thread for each processor | the thread pool, [chapter 13]({{% relref "13-threads" %}}) |
| `--anti.backtrace` | none | on in a dev build, off in a release build | the stack traces of errors, [chapter 6]({{% relref "06-errors#finding-where-an-error-came-from" %}}) |
| `--anti.hash_seed=<n>` | a number from 0 to 18446744073709551615 | a random number from the system | `Map` and `Set`, [chapter 16]({{% relref "16-collections#hashing-and-its-seed" %}}) |

The runtime removes every argument that starts with `--anti.`. `main` receives the other arguments in their original order.

Write the value directly after the `=`. You cannot write it as a separate argument. If you give the same option twice, the last value counts.

### The number of threads

`thread.parallel` and `thread.start` from [chapter 13]({{% relref "13-threads" %}}) run work on a pool of threads. A pool is a group of threads that the program keeps and uses again. The thread that calls `parallel` also does a part of the work. If you count that thread too, there is one thread for each processor of the computer.

There are three reasons to choose a smaller number:

- The computer also has other work to do, and your program should not use all processors.
- You want to measure how much faster the program is with two or four threads than with one.
- The program sometimes gives a wrong answer, and you want to know if the threads are the cause. With one thread, `parallel` does all parts of the work one after the other, in the thread that called it. If the answer is still wrong, the mistake has another cause.

This program adds a million numbers. `parallel` splits the numbers into parts of 50000, which are called chunks. The number of threads does not change the chunks, so the answer is always the same.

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

`./adding --anti.threads=1` prints the same line, but starts no extra thread.

You can also choose a number that is higher than the number of processors. The program then uses that many threads, including the thread that calls `parallel`. Not all of them can run at the same moment, so they take turns. This is only useful if the threads spend most of their time waiting.

### A stack trace for each error

An error in Anti always contains the file and the line of the `fail` that created it. A stack trace also shows which function calls led to that line. A dev build stores a stack trace with each error, but a release build does not. If a user reports an error that you cannot explain, ask them to run the program with `--anti.backtrace`.

The option also helps with failures that stop the program. An example is calling `join` a second time on the same job, which stops the program with a message about a "stale handle". With the option, a release build prints the function calls below such a message. Without it, a release build prints only the message.

In this program, `price_of` fails for an item without a price. `total` passes the error on to `main`, which prints it:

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

`f"{e}"` gives the text of the whole error. If the error has a stack trace, that is included. Now start the same program with the option:

```sh
./basket --anti.backtrace
```

The output then looks like this. The addresses are different each time you run the program, and the path of the program is shortened here.

```text
no price for salt
module 0 9aeac628531e07beed5a5fd65eb1553ab98e3f03d5a7e100cbb57fe915a8c89f 0x00000001004a8000 basket
module 1 - 0x00000001864a5000 /usr/lib/dyld
0x00000001004a8884 0+0x884
0x00000001004aa2bc 0+0x22bc
0x00000001864c54e4 1+0x204e4
```

The two lines that start with `module` name the files whose code was running: your program and a part of macOS. Each of the last three lines is one function call. It is shown as an address in memory, because a release build does not contain what is needed to show a name and a line.

You can turn the addresses into names and lines on your own computer, with `anti symbols resolve`. [Chapter 18]({{% relref "18-the-tool#anti-symbols" %}}) explains how. For this you need the file `<program>-symbols.zip`, which `anti build --release` made together with the program. Keep this zip file for every version that you give to others.

The trace shows fewer calls than you see in the source code. The reason is that a release build often copies the code of a small function into the function that calls it. Then there is no call any more.

### The seed of the hashes

`Map` and `Set` have to find a key quickly. For this they calculate a number from the key, which is called a hash. The hash determines the place of the key in a table.

Without protection, somebody who sends data to your program could choose keys that all get the same place in the table. Searching the table would then become slow. To prevent this, the runtime uses a secret number in the calculation of each hash. This number is called the seed. The runtime chooses a new one each time the program starts.

The seed only changes where the keys are stored in memory. It does not change the results of your program. A loop over a map always gives the keys in the order in which you added them, with any seed.

This program prints a map. With the argument `seed` it also prints the seed:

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

With the option you choose the seed yourself:

```sh
./tables --anti.hash_seed=7 seed
```

```text
{"cas": 31, "ann": 28}
seed 7
```

Set the seed when two runs of a program must be the same in every detail, for example when you measure its speed. Do not set it for a program that receives data from people you do not know, because the seed is then no longer secret.

`lang.hash_seed()` returns the seed. If you may want to repeat a run later, print the seed in the report of that run.

### Mistakes in an option

If an option is wrong, the program stops before `main` runs. It prints a message to the standard error, and its exit status is 70. This happens in three cases:

- The runtime does not know the option, for example `--anti.colour`.
- The value is not allowed, for example in `--anti.threads=many`.
- `--anti.threads` or `--anti.hash_seed` has no value, or `--anti.backtrace` has one.

This is what an unknown option gives:

```sh
./settings --anti.colour=red
```

```text
anti: unknown runtime option `--anti.colour`
```

And this is what a wrong value gives:

```sh
./settings --anti.threads=many
```

```text
anti: --anti.threads takes a count from 1 to 2147483647, found many
```

### How the compiler implements it

The compiler does nothing special for these options. The runtime contains the code for them, in every program, and this code runs before `main`.

When the program starts, the runtime goes through the arguments once. An argument that does not start with `--anti.` stays in the slice that `main` receives. If the runtime removed an option before it, the argument moves forward to fill the gap. If an argument does start with `--anti.`, the runtime compares it with the names of the three options. It then stores the value in a variable of the runtime. There is one such variable for the number of threads, one for the stack traces and one for the seed. At this moment the program has only one thread, so no lock is needed.

Other parts of the runtime read these variables later:

- The thread pool reads the number of threads when it starts, and each time it receives work.
- A `Map` or `Set` reads the seed when it reserves memory for the first time.
- `fail` reads the variable for stack traces when it creates an error.

In the source of the compiler: `src/rt/start.c` goes through the arguments, and `src/rt/conf.c` contains the options.

### What it costs

The costs are the same in a dev build and in a release build.

| What | Cost |
|---|---|
| At the start of every program | the runtime goes through the arguments once, and compares at most seven bytes of each |
| Reading the value of an option later | one read from memory. For the seed this is an atomic read, a kind of read that is safe in a program with more than one thread |
| Bytes in the program | the names of the three options and their messages, in every program |
| Memory reserved and locks taken | 0 |
| `--anti.threads=<n>` | up to `n` threads, which start at the first call that needs the pool |
| `--anti.backtrace` | for each new error, the program goes through the active function calls and reserves two blocks of memory. [Chapter 6]({{% relref "06-errors#finding-where-an-error-came-from" %}}) has the details |
| `--anti.hash_seed=<n>` | nothing |

Use these options only for the runtime. Your program reads its own settings from the command line with the module `anti.args`. If a setting never changes after you build the program, make it a constant, because a constant costs nothing while the program runs.

### What to watch out for

- In many programs, `--` means that no more options follow. The runtime of Anti does not work like that. It also removes arguments that start with `--anti.` after a `--`. If you have a file with such a name, write `./--anti.txt`.

For a Java programmer:

- You can set the options only on the command line. The runtime does not read them from a file or an environment variable.
- If you make a typing mistake in the name of an option, the program stops with an error. The mistake is not ignored.

For a C programmer:

- `main` does not receive arguments that start with `--anti.`, and `os.args()` does not return them either. For that reason, the options of your own program cannot start with `--anti.`.

For a C++ programmer:

- If you build a library in Anti for a C program, it does not read these options, because the `main` function is then written in C. The thread pool of the library uses one thread for each processor.
