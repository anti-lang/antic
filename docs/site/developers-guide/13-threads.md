---
title: "Threads"
description: "How to do several things at the same time in Anti: workers, jobs, atomics, locks and channels. When to use each, what each costs and which mistakes the compiler finds."
summary: "How a program does several things at the same time with `worker fn` and the module `anti.thread`. For workers, jobs, atomics, locks and channels you see a real task, how it works inside, what it costs and what the compiler does not accept."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 130
tags: [compilers, programming-languages]
keywords: [threads, workers, atomics, locks, channels]
---

A program normally does one thing after another. With threads it can do several things at the same time. Each thread runs its own part of the code. A core is the part of a processor that runs code. A processor with eight cores can run eight threads at once. A program with only one thread uses one core and leaves the other seven idle.

Threads help with two problems:

- A long computation finishes sooner when each thread does a part of it.
- A program can go on with one thing, such as answering its user, while another thread does something slow.

Threads also bring a danger. Two threads may change the same value at the same moment. The result then depends on which thread was first, so it can differ from run to run. This mistake is called a race.

Anti helps you to avoid races. A function that runs on another thread is declared with `worker fn`, and this chapter calls it a worker. The compiler checks the parameters of such a function. It gives an error for every parameter through which two threads could change the same value without protection.

Everything else about threads is in the module `anti.thread`. It starts the workers, and it has the types for data that threads share. The language itself has no special statements for threads.

Each section starts with a part called "In short". It says what the feature is for, shows a small program and gives the cost. If you are learning the language, read only those parts first.

| What you want to do | What to use | Section |
|---|---|---|
| do the same computation on all elements of a large slice | `thread.parallel` | [Workers](#workers) |
| run one task while the program goes on, and get its result later | `thread.start`, which starts a job | [Workers](#workers) |
| count something, give out numbers or set a flag from more than one thread | `thread.Atomic<int>` | [Atomics](#atomics) |
| let more than one thread change a struct, a list or a map | `thread.Locked<T>` | [Locks and channels](#locks-and-channels) |
| pass values from one thread to another, one by one | `thread.Channel<T>` | [Locks and channels](#locks-and-channels) |
| find a mistake between threads | a dev build and `--anti.threads` | [Finding mistakes between threads](#finding-mistakes-between-threads) |

The `T` in `Locked<T>` and `Channel<T>` stands for the type of the values that you want to store. For example, `Locked<int>` contains an `int`.

Start at the top of the table and use the first row that fits your problem. The workers of `parallel` share nothing, so they cannot disturb each other. With each row below it, the threads share more, and you must be more careful.

Three rules apply in the whole chapter:

- A worker receives everything it needs through its parameters.
- A worker gives its answer back as its return value.
- The program ends when `main` returns, even if a worker is still running.

You will meet two words in every section. The heap is the part of memory where `alloc` reserves space and where `delete` frees it. [Chapter 12]({{% relref "12-memory" %}}) describes it. A lock makes sure that only one thread at a time uses some data. One thread takes the lock, and every other thread that wants it must wait until it is free again.

## Workers

### In short

Write `worker` in front of a function, and it may run on another thread. The function `thread.parallel` cuts a slice into parts, which are called chunks. It runs the worker once for each chunk. When all chunks are done, it returns one result for each chunk.

This program finds the lowest, the highest and the mean value of 10000 readings.

```anti
//! name: readings
import anti.io;
import anti.thread;

struct Range
{
	low: f64,
	high: f64,
	sum: f64,
}

worker fn measure(chunk: []f64) -> Range
{
	let r = Range { low: chunk[0], high: chunk[0], sum: 0.0 };
	for x in chunk {
		if x < r.low { r.low = x; }
		if x > r.high { r.high = x; }
		r.sum += x;
	}
	return r;
}

fn main() -> int
{
	let readings = alloc [10000]f64;
	defer delete(readings);
	for i in 0..readings.len {
		readings[i] = 15.0 + (i % 100) as f64 / 10.0;
	}
	let parts = thread.parallel(readings, 2500, measure);
	defer delete(parts);
	let all = parts[0];
	for p in parts[1..parts.len] {
		if p.low < all.low { all.low = p.low; }
		if p.high > all.high { all.high = p.high; }
		all.sum += p.sum;
	}
	let mean = all.sum / readings.len as f64;
	io.println(f"{parts.len} chunks: low {all.low}, high {all.high}, mean {mean:.2}");
	return 0;
}
```

```text output
4 chunks: low 15, high 24.9, mean 19.95
```

`measure` receives one chunk of 2500 readings and knows nothing about the other chunks. It returns the lowest value, the highest value and the sum of its own chunk. `main` then combines the four results into one. Most parallel work has these three steps: cut the data into chunks, compute each chunk, and combine the results.

With `thread.start` you run a worker once, while the program goes on. This is called a job. The method `join` waits until the job is done and returns its result.

```anti
//! name: primes
import anti.io;
import anti.thread;

worker fn count_primes(range: (int, int)) -> int
{
	let (low, high) = range;
	let found = 0;
	for n in low..high {
		let prime = n > 1;
		let d = 2;
		while d * d <= n do {
			if n % d == 0 {
				prime = false;
				break;
			}
			d += 1;
		}
		if prime {
			found += 1;
		}
	}
	return found;
}

fn main() -> int
{
	let job = thread.start(count_primes, (0, 50000));
	let above = count_primes((50000, 100000));
	let below = job.join();
	io.println(f"{below} below 50000, {above} above, {below + above} in all");
	return 0;
}
```

```text output
5133 below 50000, 4459 above, 9592 in all
```

The job counts the prime numbers below 50000. At the same time, `main` counts the other half itself. It does so by calling `count_primes` directly, because a worker is also an ordinary function that you can call. `job.join()` then returns the result of the job.

The worker of a job has exactly one parameter. If you need to pass two values, put them in a tuple, such as `(0, 50000)`.

Use `parallel` when many elements need the same work. Use a job for one task that is different from what `main` does. Use neither for work of a few instructions. Giving work to another thread takes locks and may have to wake a sleeping thread, which takes longer than the work itself.

Cost: `parallel` reserves one block of memory for the results. It takes a lock at most twice for each chunk. A job reserves two blocks of memory. The threads are started once and stay until the program ends.

### Compared with Java, C and C++

In Java you start a `Thread` with any `Runnable`. In C++ and C you start a thread with any function. None of these languages checks which data the function uses.

### All the rules

**Declaring a worker.** The word `worker` is written directly before `fn`, and after `pub` or `export` if you use one of them. These rules apply:

- A worker is declared at module level, so outside every other function.
- A worker has no type parameters.
- A worker cannot be marked `may fail`.
- The body of a worker does not use a module variable. That is a variable that is declared outside every function, so all threads would share it. The rule also applies to an anonymous function inside the worker. A `const` of the module is allowed, because it never changes.

The compiler checks only the worker itself. A function that the worker calls may use a module variable. The compiler does not warn you about the race that this can cause.

**What you can pass.** The type of each parameter and of the result must be a type that can be sent to another thread. These types can be sent:

- a number, a `bool`, a `char` or an enum
- a struct, a tuple, an array or a `?T` whose parts can all be sent
- `*thread.Atomic<T>`
- `*thread.Locked<T>` and `*thread.Channel<T>`, if `T` itself can be sent
- `*thread.Locked<T>` where `T` is a `List`, a `Map` or a `Set`, if its elements can be sent

The last three are safe because these types protect their own contents.

These types cannot be sent: a slice, a `str`, any other pointer, a class, a union, a function and a handle. A handle is a value that refers to something like an open file, a window or a job.

There is one exception. The worker of `thread.parallel` has one parameter of type `[]T`, which is its chunk. The elements `T` must be of a type that can be sent. So a chunk of `str` or a chunk of slices is not allowed.

A worker that you use with `parallel` or `start` must return a result. If yours has nothing to return, let it return an `int`, such as the number of elements it handled.

**Printing.** A worker may print. A text of up to 256 bytes, including its newline, is written in one piece, so the lines of two threads do not get mixed up. The order of the lines can differ from run to run.

**Starting a worker.** There are two functions:

- `thread.parallel(items, size, work)` cuts the slice `items` into chunks of `size` elements and runs the worker on each chunk. The last chunk can be shorter. The call returns when every chunk is done. It returns the results in a slice on the heap. They are in the same order as the chunks.
- `thread.start(work, arg)` runs a worker as a job and returns a `Job<R>`, where `R` is the type of the result. Its method `join()` waits for the job and returns the result. If the worker needs two or more values, pass them as a tuple or a struct.

A job stores `arg` until it is done. So you cannot write `start(work, &x)` for a local variable `x`, because `x` might no longer exist when the job uses it. [Chapter 11]({{% relref "11-ownership" %}}) explains this rule.

**When one thread sees the changes of another.** A processor does not always show the writes of one thread to other threads immediately. You can rely on this:

- A worker sees everything that was in memory before the `start` or `parallel` that started it.
- After `join`, or after `parallel` returns, the caller sees everything that the worker wrote.
- While both are running, they can share data only through an `Atomic`, a `Locked` or a `Channel`.

For any other memory, nothing says when one thread sees what another thread wrote. [Chapter 25]({{% relref "25-memory-model#memory-and-threads" %}}) has the complete list of these rules.

This program uses both functions. `sum` runs on chunks of a slice, and `power` runs as a job with a tuple.

```anti
//! name: workers
import anti.io;
import anti.thread;

worker fn sum(chunk: []int) -> int
{
	let total = 0;
	for x in chunk {
		total += x;
	}
	return total;
}

worker fn power(given: (int, int)) -> int
{
	let (base, exponent) = given;
	let got = 1;
	for 0..exponent {
		got *= base;
	}
	return got;
}

fn main() -> int
{
	let numbers = [1, 2, 3, 4, 5, 6, 7];
	let parts = thread.parallel(numbers[0..7], 3, sum);
	let job = thread.start(power, (3, 4));
	io.println(f"{parts.len} chunks: {parts[0]} {parts[1]} {parts[2]}, a job: {job.join()}");
	delete(parts);
	return 0;
}
```

```text output
3 chunks: 6 15 7, a job: 81
```

The seven numbers are cut into chunks of three, so there are three chunks and the last one has only one element. The program deletes `parts`, because the results are on the heap.

The compiler gives an error for each of the following programs. In the first one, the chunk contains texts.

```anti refused
//! error: `names: []str` cannot be sent to a worker
worker fn longest(names: []str) -> int { return names.len; }
```

A worker cannot be generic:

```anti refused
//! error: a `worker fn` takes no type parameters
worker fn first<T>(chunk: []T) -> int { return chunk.len; }
```

A worker cannot fail, because `join` has no place where you could handle the error:

```anti refused
//! error: a worker cannot fail
import anti.lang;

worker fn half(n: int) -> int may fail
{
	if n % 2 != 0 {
		fail "odd";
	}
	return n / 2;
}
```

A worker cannot use a module variable:

```anti refused
//! error: a worker does not name the module variable `hits`
pub let hits: int = 0;

worker fn count() { hits += 1; }
```

### A chunk that a worker changes

A chunk is not a copy. It is a view of a part of the original slice, and two chunks never overlap. A worker may therefore write into its chunk. The program below makes the pixels of a grey image lighter. Each chunk is one row of the image, and the worker changes the pixels where they are.

```anti
//! name: lighter
import anti.io;
import anti.thread;

const WIDTH: int = 4;

worker fn lighten(row: []u8) -> int
{
	let full = 0;
	for i in 0..row.len {
		if row[i] > 205 {
			row[i] = 255;
			full += 1;
		} else {
			row[i] += 50;
		}
	}
	return full;
}

fn main() -> int
{
	let pixels: [8]u8 = [10, 20, 210, 30, 255, 40, 206, 0];
	let full = thread.parallel(pixels[0..8], WIDTH, lighten);
	defer delete(full);
	for i, n in full {
		let row = pixels[i * WIDTH..(i + 1) * WIDTH];
		io.println(f"{row[0]:>4}{row[1]:>4}{row[2]:>4}{row[3]:>4}   {n} white");
	}
	return 0;
}
```

```text output
  60  70 255  80   1 white
 255  90 255  50   2 white
```

The image has two rows of four pixels. The worker adds 50 to each pixel, but not above 255, which is white. It returns how many pixels of its row became white. `main` prints the changed rows from `pixels` itself, because that is where the workers wrote.

### Text in a worker

You cannot send a `str` to a worker. A `str` only refers to bytes that are stored somewhere else, and nothing in it says how long those bytes will exist. You can pass the bytes of a text to `parallel` as a `[]byte`. That is safe, because the text cannot be freed before `parallel` returns. The program below counts the lines of a long text.

```anti
//! name: newlines
import anti.io;
import anti.text;
import anti.thread;

worker fn count_lines(chunk: []byte) -> int
{
	let newline = b"\n"[0];
	let lines = 0;
	for b in chunk {
		if b == newline {
			lines += 1;
		}
	}
	return lines;
}

fn main() -> int
{
	let log = text.Builder { };
	for i in 0..1000 {
		log.add(f"line {i}\n");
	}
	let parts = thread.parallel(text.to_bytes(log.text()), 4096, count_lines);
	defer delete(parts);
	let total = 0;
	for n in parts {
		total += n;
	}
	io.println(f"{total} lines in {parts.len} chunks");
	return 0;
}
```

```text output
1000 lines in 3 chunks
```

`main` builds a text of 1000 lines. `text.to_bytes` gives its bytes, and `parallel` cuts them into chunks of 4096 bytes. The worker counts the newlines in its chunk, and `main` adds the counts together.

A chunk can start in the middle of a line, or in the middle of a character. That is no problem when you count newlines, because a newline is one byte and is always in exactly one chunk. It is a problem when you count words. A word that is cut in two would be counted twice.

### The size of a chunk

Choose chunks that contain enough work. Taking a chunk needs a lock, and that time must be small compared to the work in the chunk. If the worker does only a few instructions for each element, use thousands of elements per chunk. If the worker computes for a long time on each element, a chunk of one element is fine. A row of an image is an example of such an element.

Some elements may need more work than others. In that case, make more chunks than there are threads. A thread that finishes early then takes the next chunk, so no thread has to sit idle.

### How the compiler implements it

The compiler makes the same machine code for a worker as for any other function, so a program can also call it directly. What differs is the type, which is `worker fn(A) -> R`. The functions `start` and `parallel` accept only this type. You can use a worker where a plain function is expected, but you cannot use a plain function where a worker is expected. The library file is the compiled form of a module that other modules import. It records which functions are workers, and `anti doc` shows this in the documentation.

The threads belong to a pool. This is a group of threads that are started once and then used again for all work. The pool is part of the runtime, the code that is linked into every Anti program. The first call of `start` or `parallel` starts the threads, and they live until the program ends. The pool has at most as many threads as the option `--anti.threads` says. Without the option, that is the number of processors. `parallel` starts one thread less than that, because the calling thread works as well. One lock protects the data of the pool, such as the list of waiting jobs.

`parallel` works in these steps:

1. It reserves memory for one result per chunk.
2. It takes the lock, stores the slice and the number of chunks where the pool can find them, and wakes the sleeping threads.
3. Each thread takes the lock, takes the number of the next free chunk and releases the lock. It runs the worker and writes the result to the place for that chunk. Then it takes the lock again to say that the chunk is done.
4. The thread that called `parallel` handles chunks as well. It reports one chunk as done and takes the next one under a single lock. If the number of threads is `n`, then `n - 1` threads of the pool help it.
5. When no chunk is left, the calling thread sleeps until the last chunk is done.

If the slice is empty, `parallel` returns an empty result at once. If the operating system does not give the program any threads, the result is still the same. It only takes longer, because the calling thread handles all chunks itself.

A worker of `parallel` can call `parallel` again. The pool is busy at that moment, so the inner call runs its chunks one after the other in the thread that made the call. The result is the same.

`start` puts the job at the end of a queue and wakes the threads. The first free thread takes it. `join` first looks in the queue. If no thread has taken the job yet, the thread that calls `join` runs the job itself. Otherwise it sleeps until the job is done. A free thread of the pool takes a waiting job before it takes a chunk.

A `Job<R>` is a handle that consists of two numbers of 8 bytes. The first number is the position of the job in a table of the runtime. The second number counts how often that position has been used again. `join` removes the job from the table and increases the count. If you call `join` a second time, the count no longer matches, and the runtime reports the mistake.

In the source of the compiler: `sema_check_worker` of `src/antic/sema_thread.c`, `sema_refuse_worker_variable` of `src/antic/sema_expr.c`, `src/std/anti/thread.anti` and `src/rt/threads.c`.

### What it costs

| What you do | What it takes |
|---|---|
| Call a worker directly | a function call |
| `parallel` | one block of memory for the results. For each chunk, one lock in the calling thread, or two in a thread of the pool |
| `start` with `join` | two blocks of memory and an entry in the table of handles. `start` and `join` each take the lock of the pool and the lock of the table. The thread that runs the job takes the lock of the pool twice |
| Store a `Job<R>` | 16 bytes |
| The first call | starting the threads: as many as the option or the processors say for a job, and one less for `parallel` |
| A thread without work | it sleeps and uses no processor time |
| `parallel` with `--anti.threads=1` | no thread is started. The caller runs every chunk |

### What to watch out for

- The chunks of `parallel` depend only on `size`, never on the number of threads. So the results are the same on every machine. If you choose a small `size`, most of the time goes to the pool and not to your work.
- If you call `join` twice on the same job, the program ends with "stale handle in `Job.join`".
- The program ends when `main` returns, even if a job is still running. A dev build reports a job that was never joined.
- A job may wait for another job through a channel or an atomic. That other job then needs a free thread to run on. If jobs wait for each other, you need as many threads as there are such jobs. A `join` does not need a free thread, because it runs the job itself if no thread has taken it.
- The results of `parallel` are on the heap. Your program must `delete` them.
- Do not `delete` an atomic, a lock or a channel while a job still uses it. The job would then use memory that is already freed. Check each way out of the function between `start` and `join`. For example, a `try` there can leave the function while the job is still running.
- `catch fatal` in a worker ends the whole program, including all other threads.
- A function that a worker calls may read and write a module variable, and the compiler says nothing about it. If two threads do this, you have a race.

## Atomics

### In short

An atomic is an integer that several threads can safely change at the same time. Each change is done in one piece, so no change gets lost. Use an atomic to count, to give out numbers, or as a flag.

In this program, four jobs compute the rows of a picture together. The atomic `next` contains the number of the next row. Each job calls `next.add(1)` to get a row. `add` returns the value from before the addition, so two jobs never get the same number.

```anti
//! name: rows
import anti.collection.{List};
import anti.io;
import anti.thread;

const ROWS: int = 200;

worker fn render(shared: (*thread.Atomic<int>, *thread.Atomic<int>)) -> int
{
	let (next, lit) = shared;
	let done = 0;
	while true do {
		let row = next.add(1);
		if row >= ROWS {
			return done;
		}
		let count = 0;
		for x in 0..row {
			if x % 3 == 0 {
				count += 1;
			}
		}
		lit.add(count);
		done += 1;
	}
}

fn main() -> int
{
	let next = alloc thread.Atomic<int> { };
	defer delete(next);
	let lit = alloc thread.Atomic<int> { };
	defer delete(lit);
	let jobs = List<thread.Job<int>> { };
	for 0..4 {
		jobs.push(thread.start(render, (next, lit)));
	}
	let rows = 0;
	for job in jobs {
		rows += job.join();
	}
	io.println(f"{rows} rows, {lit.load()} dots");
	return 0;
}
```

```text output
200 rows, 6700 dots
```

Row 199 needs far more work than row 1. A job that gets short rows is finished sooner and comes back for the next row sooner. All four jobs therefore stay busy until the last rows. The second atomic, `lit`, counts the dots of all rows together.

You make the values that jobs share with `alloc`. The compiler does not accept the address of a local variable there. This is also true if you call `join` in the same block, because the compiler does not check that the job is done before the variable is gone. Delete the shared values after the last `join`. In this program, the two `defer` lines do that at the end of `main`.

You need an atomic because `next += 1` on a normal `int` takes three steps: read, add and write. Two threads could read the same number, and both would write that number plus one. One of the two additions would then be lost. An atomic does the three steps as one, so nothing can happen in between.

An atomic contains only one integer. If two values must change together, use a `Locked`, which the next section describes.

Cost: an atomic of an `int` takes 16 bytes, and each operation is one instruction. When two or more cores use the same atomic, they have to pass its value back and forth. The instruction then takes longer than a normal addition.

### Compared with Java, C and C++

Java has `AtomicInteger`, an object with methods. C++ has `std::atomic<T>`, where you can choose a memory order for each operation. C11 has `_Atomic`. In C and C++ you can also use the operators `++` and `=` on an atomic.

### All the rules

`thread.Atomic<T>` is a class that contains one integer. The integer starts at 0. You can use an atomic as a field of a class. If you want to pass it to a job, make it on the heap with `alloc`.

| Operation | Returns | What it does |
|---|---|---|
| `x.load()` | the value | reads the value |
| `x.store(v)` | nothing | writes `v` |
| `x.swap(v)` | the value before the change | writes `v` |
| `x.add(v)` | the value before the change | adds `v` |
| `x.sub(v)` | the value before the change | subtracts `v` |
| `x.compare_swap(old, new)` | a `bool` that says whether it wrote | writes `new`, but only if the value is `old` |

`T` can be an integer type of any size. A `bool` and a floating point number are not allowed. For a flag, use an `Atomic<int>` that is 0 or 1.

Every operation is sequentially consistent: all threads see all operations on all atomics in the same order. C++ also has weaker orders that promise less, but Anti does not offer them. When the result of `add` or `sub` does not fit in `T`, it wraps around: it continues at the other end of the range. This happens in a dev build and in a release build, because these two operations have no overflow check.

```anti
//! name: counters
import anti.io;
import anti.thread;

worker fn bump(hits: *thread.Atomic<int>) -> int
{
	return hits.add(1);
}

worker fn read(hits: *thread.Atomic<int>) -> int
{
	return hits.load();
}

worker fn claim(hits: *thread.Atomic<int>) -> bool
{
	return hits.compare_swap(0, 1);
}

worker fn tally(total: *thread.Atomic<int>) -> int
{
	for 0..500 {
		total.add(1);
	}
	return 500;
}

fn main() -> int
{
	let hits = alloc thread.Atomic<int> { };
	let first = thread.start(claim, hits).join();
	let second = thread.start(claim, hits).join();
	let before = thread.start(bump, hits).join();
	let after = thread.start(read, hits).join();
	io.println(f"claims {first} {second}, add gives {before} and leaves {after}");
	delete(hits);

	let total = alloc thread.Atomic<int> { };
	let one = thread.start(tally, total);
	let two = thread.start(tally, total);
	let done = one.join() + two.join();
	io.println(f"{total.load()} of {done}");
	delete(total);
	return 0;
}
```

```text output
claims true false, add gives 1 and leaves 2
1000 of 1000
```

The first `claim` finds the value 0, writes 1 and returns `true`. The second `claim` finds 1, so it changes nothing and returns `false`. `bump` then returns 1, the value before the addition, and `read` returns 2. In the last part, two jobs each add 1 five hundred times, and the total is exactly 1000.

### A flag that stops the others

Here two jobs search for a number, each in one half of a range. The job that finds the number sets the flag `found` to 1. The other job sees the flag and stops.

```anti
//! name: search
import anti.io;
import anti.thread;

worker fn search(given: (int, int, *thread.Atomic<int>)) -> ?int
{
	let (from, to, found) = given;
	for n in from..to {
		if n % 1000 == 0 && found.load() != 0 {
			return none;
		}
		if n * n == 160801 {
			found.store(1);
			return n;
		}
	}
	return none;
}

fn main() -> int
{
	let found = alloc thread.Atomic<int> { };
	defer delete(found);
	let low = thread.start(search, (0, 500000, found));
	let high = thread.start(search, (500000, 1000000, found));
	let a = low.join();
	let b = high.join();
	io.println(f"the root is {a ?? b ?? 0}");
	return 0;
}
```

```text output
the root is 401
```

Each job looks at the flag only once for every thousand numbers. If it did so for every number, each step of the loop would have an extra read from memory.

### A change that depends on the value

`compare_swap` writes a new value only if the atomic still contains the value that you read before. If you use it in a loop, you can make any change that the class itself does not offer. The function `raise_to` below keeps the largest value that any thread has seen.

```anti
//! name: highest
import anti.io;
import anti.thread;

fn raise_to(top: *thread.Atomic<int>, v: int)
{
	while true do {
		let seen = top.load();
		if v <= seen || top.compare_swap(seen, v) {
			return;
		}
	}
}

worker fn play(given: (int, *thread.Atomic<int>)) -> int
{
	let (seed, top) = given;
	let points = seed;
	for 0..1000 {
		points = (points * 31 + 7) % 1009;
		raise_to(top, points);
	}
	return points;
}

fn main() -> int
{
	let top = alloc thread.Atomic<int> { };
	defer delete(top);
	let ann = thread.start(play, (1, top));
	let bob = thread.start(play, (2, top));
	ann.join();
	bob.join();
	io.println(f"highest {top.load()}");
	return 0;
}
```

```text output
highest 1008
```

`raise_to` first reads the current value with `load`. If `v` is not larger, there is nothing to do. Otherwise it tries to replace the value it has seen by `v`. Another thread may have changed the value between the `load` and the `compare_swap`. In that case `compare_swap` returns `false`, and the loop reads the value again.

### What the compiler does not accept

An atomic of a floating point number is not allowed:

```anti refused
//! error: `f64` is no integer type, which `Atomic` holds
import anti.thread;

fn run()
{
	let level = thread.Atomic<f64> { };
}
```

### How the compiler implements it

The methods of `Atomic<T>` call functions of `src/rt/atomic.c`. They pass the address, the size and the value. The compiler does not produce real calls for these functions. It writes the matching atomic instruction in LLVM IR, so a release build contains no call. LLVM IR is the form in which antic passes your program to LLVM, the software that makes the machine code.

These lines show the IR of `bump` and of `claim`:

```llvm excerpt=counters target=linux-x86_64 mode=release
  %v4.i = getelementptr inbounds nuw i8, ptr %p0, i64 8
  %v9.i = atomicrmw add ptr %v4.i, i64 1 seq_cst, align 8
  ret i64 %v9.i
...
  %v15.i = cmpxchg ptr %v7.i, i64 0, i64 1 seq_cst seq_cst, align 8
  %v16.i = extractvalue { i64, i1 } %v15.i, 1
```

- The integer is stored at offset 8 of an `Atomic<int>`. The first 8 bytes contain a pointer to the table of the class. The first line computes the address of the integer.
- `atomicrmw add` adds 1 and gives the value before the addition. `ret` returns that value.
- `cmpxchg` is `compare_swap`. It writes 1 if the value is 0. Its result consists of the value that it found and a flag that says whether it wrote. `extractvalue` takes the flag out, and `claim` returns it.
- `seq_cst` stands for sequentially consistent.

An x86-64 processor has one instruction for each of these operations. This is the machine code of `bump`, `read` and `claim`:

```asm excerpt=counters target=linux-x86_64 mode=release
<counters.bump>:
movl $0x1, %eax
lock
xaddq %rax, 0x8(%rdi)
retq
...
<counters.read>:
movq 0x8(%rdi), %rax
retq
...
<counters.claim>:
movl $0x1, %ecx
xorl %eax, %eax
lock
cmpxchgq %rcx, 0x8(%rdi)
sete %al
retq
```

- `lock xaddq` adds and puts the old value in the register `%rax`. A register is a small storage place inside the processor. A function returns its result in `%rax`.
- A `load` is a normal `movq`. On x86-64 that is already sequentially consistent.
- `lock cmpxchgq` compares the value with `%rax`. If they are equal, it writes the new value and sets the zero flag, which is one bit in the processor. `sete` copies that bit into the result.

A processor level says which instructions the compiler may use. For macos-arm64 the default level is `armv8.5`. That level has the group of atomic instructions called LSE, so an operation is one instruction there too.

```asm excerpt=counters target=macos-arm64 mode=release
<_counters.bump>:
add x8, x0, #0x8
mov w9, #0x1
ldaddal x9, x0, [x8]
ret
```

- `ldaddal` adds `x9` to the value at the address in `x8`. It puts the value from before the addition in `x0`, which is the result of the function.

A processor level without LSE has no such instruction. The compiler then produces a loop that reads the value, computes, writes the new value and tries again if another thread was in between. [Chapter 20]({{% relref "20-targets" %}}) describes the levels and the option `--cpu`, which chooses one.

In the source of the compiler: `atomic_call` of `src/antic/llvm_emit_call.c` and `src/rt/atomic.c`.

### What it costs

| What you use | What it takes |
|---|---|
| Memory for an `Atomic<T>` | a pointer to the table of the class, and one word for the integer |
| An operation, at a processor level with atomic instructions | one instruction |
| Calls, blocks of memory and locks | 0 |

### What to watch out for

- `add` returns the value before the addition, as `getAndAdd` of Java does. No operation returns the value after it.
- A `load` followed by a `store` is two operations, and another thread can change the value in between. If the new value depends on the old one, use a loop with `compare_swap`.
- In C++ you may know `memory_order_relaxed` for counters, which is weaker. On x86-64 that makes no difference, because both forms are `lock xaddq`. On ARM64, Anti uses `ldaddal`, which also keeps the reads and writes around it in order. C++ could use the cheaper `ldadd` there.

## Locks and channels

### In short

Use a lock when threads share something larger than one integer. A `thread.Locked<T>` contains a value together with its lock. You can reach the value only through the method `with`, to which you pass a function. While one thread is inside `with`, every other thread that calls `with` on the same lock waits.

```anti
//! name: served
import anti.io;
import anti.thread;

struct Stats
{
	count: int = 0,
	sum: int = 0,
	longest: int = 0,
}

worker fn serve(job: (int, *thread.Locked<Stats>)) -> int
{
	let (first, stats) = job;
	for n in first..first + 100 {
		let took = n * 7 % 90;
		stats.with(fn(s) {
			s.count += 1;
			s.sum += took;
			if took > s.longest {
				s.longest = took;
			}
		});
	}
	return 100;
}

fn main() -> int
{
	let stats = alloc thread.Locked<Stats> { };
	defer delete(stats);
	let one = thread.start(serve, (0, stats));
	let two = thread.start(serve, (100, stats));
	let served = one.join() + two.join();
	stats.with(fn(s) {
		io.println(f"{served} served, mean {s.sum / s.count}, longest {s.longest}");
	});
	return 0;
}
```

```text output
200 served, mean 43, longest 89
```

Two jobs each serve 100 customers and record how long each customer took. The three fields of `Stats` change together inside `with`. No other thread can read them in between, so it never sees a new `count` with an old `sum`. The function that you pass to `with` can read and change the variables around it, as any anonymous function can. `took` is computed before the lock is taken. The other thread therefore has to wait only for the few lines inside `with`.

A channel is a queue between threads. One thread sends values into it, and another thread receives them in the same order. If the channel is empty, the receiver sleeps until a value arrives. If the channel is full, the sender sleeps until there is space. Neither of them has to check whether the other one is ready.

```anti
//! name: bills
import anti.io;
import anti.thread;

struct Order
{
	number: int,
	cents: int,
}

worker fn add_tax(ends: (*thread.Channel<Order>, *thread.Channel<Order>)) -> int
{
	let (orders, bills) = ends;
	let handled = 0;
	while true do {
		let order = orders.recv() else {
			break;
		};
		order.cents += order.cents * 21 / 100;
		bills.send(order);
		handled += 1;
	}
	bills.close();
	return handled;
}

fn main() -> int
{
	let orders = alloc thread.Channel<Order>(4);
	defer delete(orders);
	let bills = alloc thread.Channel<Order>(4);
	defer delete(bills);
	let job = thread.start(add_tax, (orders, bills));
	for i, cents in [1000, 250, 4999] {
		orders.send(Order { number: i + 1, cents: cents });
	}
	orders.close();
	while true do {
		let bill = bills.recv() else {
			break;
		};
		io.println(f"order {bill.number}: {bill.cents} cents");
	}
	io.println(f"{job.join()} handled");
	return 0;
}
```

```text output
order 1: 1210 cents
order 2: 302 cents
order 3: 6048 cents
3 handled
```

`main` sends three orders into the channel `orders`. The job receives each order, adds the tax and sends the result into the channel `bills`. `main` then receives the bills and prints them.

`close` says that no more values will be sent. After that, `recv` still returns the values that are left in the channel. When the channel is empty, `recv` returns `none`, and that ends the loop.

How to choose:

- Use a lock for a value that stays in one place and that many threads use.
- Use a channel for values that move from one thread to the next, such as jobs, events and results.
- Use `parallel` and neither of these if you know all the work before you start.

Cost: a `with` that does not have to wait is two atomic operations. It reserves no memory and no thread has to sleep. A channel is three blocks of memory on the heap. Each `send` and each `recv` takes a lock and copies one value.

### Compared with Java, C and C++

Java marks a method with `synchronized` or uses a `ReentrantLock`. For a queue it has `BlockingQueue`. C has `pthread_mutex_t`, and C++ has `std::mutex` with `std::lock_guard`. In all three languages the lock is separate from the value, so code that forgets to take the lock still compiles. None of the three has channels in the language, and C and C++ have none in their library.

### All the rules

**The lock.** `thread.Locked<T>` contains a value of type `T` and a lock. The value starts at the default of its type. A number starts at 0, and a struct starts with the defaults of its fields. If a field of the struct has no default, the compiler gives an error at the place where you make the lock.

`with(f)` takes the lock, runs `f` on the value and releases the lock. `f` receives a pointer to the value, so you write to a number with `*v = 4`. `with` itself returns nothing. If you need something from the value afterwards, store it in a variable that you declared before the call. The variable `sum` in the program `queue` below is an example.

The function `f` cannot fail, so you cannot use `try` inside it. Handle the error there with `catch`, or store it in a variable outside the call.

**The channel.** `thread.Channel<T>(capacity)` makes a queue that can contain `capacity` values. A capacity below 1 ends the program, in a dev build and in a release build. A channel has three methods:

- `send(v)` adds a value. It waits while the channel is full. The channel stores `v`, so you cannot send the address of a local variable.
- `recv()` takes out the oldest value. It waits while the channel is empty. It returns `none` when the channel is closed and empty.
- `close()` says that no more values will come. You may call it twice.

Any number of threads can send into the same channel or receive from it. Each value is received by exactly one of them.

**What may leave the lock.** You may use the pointer that `f` receives only during that call. After it, another thread may change the value. The compiler therefore does not let you store the pointer outside `f`. The same applies to a pointer that you read from the value, or to a pointer to a field. This chapter calls every such pointer, view or text a part of the value.

```anti refused
//! error: `v` is not marked `keep` and cannot be stored
import anti.thread;

fn peek(best: *thread.Locked<int>) -> int
{
	let at: ?*int = none;
	best.with(fn(v) { at = v; });
	if let p = at {
		return *p;
	}
	return 0;
}
```

The rule also covers pointers that you get from a call or a loop. Suppose the lock protects a list. Then `l.items()` gives a view of its elements, and `l.refs()` gives pointers to them. The next thread may change the list or move its elements to another place in memory. So neither the view nor the pointers may leave `f`:

```anti refused
//! error: `q` may be a part of `l`, which `with` unlocks at line 10
import anti.collection.{List};
import anti.thread;

fn last(scores: *thread.Locked<List<int>>) -> int
{
	let at: ?*int = none;
	scores.with(fn(l) {
		for q in l.refs() { at = q; }
	});
	if let p = at {
		return *p;
	}
	return 0;
}
```

While you are inside `f`, copy everything that you need later. How you do that depends on the type:

- Assign a number directly, as the program `queue` below does with `sum`.
- Copy a text with `text.copy(name)`.
- Assign a pointer to a `Channel`, a `Locked` or an `Atomic` directly, if the value contains one. This is safe because each of these three types protects its own contents.

Suppose you call a function on the value, and it returns a text. The compiler does not know whether that text is in new memory or is a part of the value. So it treats the result as a part of the value, and you must copy it. In the program below, `s.line()` makes such a text with `text.format`. The program stores it in `line`, copies it to `shown` outside, and deletes the first text.

If you need an object, make it before you take the lock and fill it inside `f`, as the program does with `report`:

```anti
//! name: copyout
import anti.collection.{List};
import anti.io;
import anti.text;
import anti.thread;

class Stats
{
	pub names: List<str>,

	pub fn line(self) -> str
	{
		return text.format(f"{self.names.len()} names");
	}
}

class Report
{
	pub count: int = 0,
}

fn main() -> int
{
	let stats = thread.Locked<Stats> { };
	let shown = "";
	let report = Report { };
	stats.with(fn(s) {
		s.names.push("Ada");
		let line = s.line();
		shown = text.copy(line);
		delete(line);
		report.count = s.names.len();
	});
	io.println(f"{shown}, {report.count}");
	delete(shown);
	return 0;
}
```

```text
1 names, 1
```

`shown` receives a copy of the text, and the original `line` is deleted inside `f`. `report` was made before the lock was taken, and `f` only stores a number in it.

**Collecting parts inside `f`.** Inside `f` you are free to work with parts of the value. You can collect them in a `List`, a `Map` or a `Set` that you make there. You can also assign a part to a field of an object that you make inside `f`. The object can be a local variable of `f`, or you can make it with `alloc`. From then on, the object counts as a part too. You may store it in the locked value, but not outside the lock. This is enough to put a new element at the start of a linked list. In such a list, each element has a pointer to the next one:

```anti
//! name: linkedlock
import anti.io;
import anti.thread;

class Node
{
	pub n: int = 0,
	pub next: ?*Node = none,
}

class Chain
{
	pub first: ?*Node = none,
}

fn main() -> int
{
	let chain = thread.Locked<Chain> { };
	let sum = 0;
	chain.with(fn(c) {
		for i in 1..4 {
			let node = alloc Node { n: i };
			node.next = c.first;
			c.first = node;
		}
	});
	chain.with(fn(c) {
		while c.first != none do {
			let node = c.first else { break; };
			sum = sum * 10 + node.n;
			c.first = node.next;
			delete(node);
		}
	});
	io.println(f"{sum}");
	return 0;
}
```

```text
321
```

The first `with` adds the nodes 1, 2 and 3, each one at the start of the list. The second `with` removes them again from the start, so it finds 3, 2 and 1. It builds the number 321 from them.

There are more rules about parts of the value:

- Assign the fields of a new object before you store the object anywhere else. After a line such as `let also = node;`, the compiler does not let you assign a part to a field of `node` any more.
- The word `keep` before a parameter says that the function may store the argument, and it could store it anywhere. So you cannot pass a part to a `keep` parameter. This applies to every function except those of the collections named above, and also to a `construct`. The `push` of your own class that extends `List` is not allowed either. Assign the field yourself instead, as `node.next = c.first` does.
- A class of another module may have a private field that only its functions can set. You cannot assign that field yourself, so you cannot store a part in it.
- The same rules apply to a function that you write inside `f`. In `s.each(fn(x) { })`, the `x` is a part of the value, so `x.next` may not leave either.
- You can write a generic function that copies a `T` from the value to a variable outside the lock. `T` can then be a number, a struct without pointers or a `*Channel`. Suppose you call the function `pop<T>`. Then `pop<int>` compiles, but `pop<str>` gives an error at the place where you write it.

**What the compiler does not find.** In eight cases a part of the value can leave the lock without a compiler error. You have to watch for these yourself.

All eight are described here with the same situation. A lock protects a team, and the team contains pointers to its players. Such a pointer is a part of the value. Suppose you still have it after `with` has returned. Another thread may then change or delete the player while you use it.

1. You write `team.with(save)`, where `save` is a function that you declared somewhere else. It can store a player in a module variable. The compiler checks only a function that you write in the call itself, as every example here does. So always write the function there.
2. You write your own function `twice`, which has a parameter `f` and calls `team.with(f)`. The compiler does not check the functions that you pass to `twice`.
3. Inside `f`, you pass the team and a report from outside the lock to a function `save`. That function stores a player in the report, or in a module variable. The compiler checks `f` and `save` separately, so it does not see that the player leaves the lock.
4. You write a class that extends `List`, and its `push` stores the element in some other place. The team contains a `*List` that points to such an object. When you `push` a player through that pointer, the compiler assumes that it is the `push` of `List`.
5. You have a pointer `p`. Because of an `if`, it sometimes refers to an object in the team, and sometimes to an object outside the lock. You then assign a player to a field of `p`. If `p` refers to the object outside, the player has left the lock.
6. You have two teams, each with its own lock, and you call `with` on the second inside `with` on the first. You collect players of both teams in one local list, and then store them all in the second team. That team now contains players that the first lock protects.
7. Inside `f`, you call a function with three arguments: the team, a report from outside the lock, and a function that you write in that call. The function you wrote receives the team and the report, and stores a player in the report. The compiler wrongly treats the report as a part of the team, so it accepts this.
8. Inside `f`, you make a new object and pass it to a function `stash`. In turn, `stash` passes it to a second function that returns it, and stores that result in a module variable. The compiler does not notice that the object is now stored outside. If you then assign a player to a field of the object, the player has left the lock.

This program uses a channel and a lock together. The channel `work` brings numbers to the job, and the job adds the squares to a list behind the lock `done`.

```anti
//! name: queue
import anti.collection.{List};
import anti.io;
import anti.thread;

worker fn square(ends: (*thread.Channel<int>, *thread.Locked<List<int>>)) -> int
{
	let (work, done) = ends;
	let count = 0;
	while true do {
		let n = work.recv() else {
			break;
		};
		done.with(fn(l) { l.push(n * n); });
		count += 1;
	}
	return count;
}

fn main() -> int
{
	let work = alloc thread.Channel<int>(2);
	let done = alloc thread.Locked<List<int>> { };
	let job = thread.start(square, (work, done));
	for n in 1..5 {
		work.send(n);
	}
	work.close();
	let count = job.join();
	let sum = 0;
	done.with(fn(l) {
		for n in l {
			sum += n;
		}
	});
	io.println(f"{count} squares, sum {sum}");
	delete(done);
	delete(work);
	return 0;
}
```

```text output
4 squares, sum 30
```

You can only send values through a channel that you could also pass to a worker. A `str` is therefore not allowed:

```anti refused
//! error: `str` cannot be sent to a worker, so `Channel` does not take it
import anti.thread;

fn run()
{
	let names = alloc thread.Channel<str>(4);
	delete(names);
}
```

### How the compiler implements it

**The lock.** A lock is one word in memory. It is stored in the eight bytes before the value. The word is 0 as long as no thread has the lock.

On Linux, `with` changes the word from 0 to 1 with one atomic instruction, and changes it back at the end. If a thread finds that the lock is taken, it sets the word to 2 and asks the operating system to let it sleep. The thread that releases the lock then sees the 2 and wakes one sleeping thread. macOS and Windows have such a word of their own, called `os_unfair_lock` and `SRWLOCK`, and the runtime uses those.

If no other thread wants the lock, no thread has to sleep. If other threads do wait, each wait takes a sleep and a wake-up, and both are calls to the operating system.

In a dev build, the compiler also passes the name of the lock and the line in the source to each `with`. The runtime uses this to record the order in which each thread takes its locks. If two locks are taken in opposite orders, it reports this once, with both places, and the program continues. A release build records nothing.

**The channel.** A channel is a ring: a block of memory with places for `capacity` values, where the first place follows after the last. The channel remembers which place has the oldest value and how many values there are. It also has a lock and two conditions. A condition is something that threads can wait for, asleep, until another thread wakes them.

- `send` takes the lock. While the ring is full, it sleeps on the condition "not full". Then it copies the value to the place after the newest one, wakes one receiver and releases the lock.
- `recv` takes the lock. While the ring is empty and not closed, it sleeps on the condition "not empty". Then it copies the oldest value out, wakes one sender and releases the lock.
- `close` marks the channel as closed and wakes every thread that sleeps on one of the two conditions.

The places are used again and again. A channel therefore reserves no more memory after it is made.

**Checks.** A thread may call `with` on a lock that it already has. A dev build then stops the program with "the lock is held by this thread". A `send` on a closed channel stops a dev build and ends a release build as well.

In the source of the compiler: `src/std/anti/thread.anti`, `src/rt/lock.c`, `src/rt/sync.c` and `src/rt/platform_posix.c`.

### What it costs

| What you use | What it takes |
|---|---|
| A `Locked<T>` | memory for a pointer to the table of the class, for one word and for the value |
| `with`, when no other thread wants the lock | two atomic operations and two calls |
| `with` in a dev build | the same, and a search through the locks that the thread already has. If it has any, one more lock |
| A `Channel<T>` | 24 bytes for the object and three blocks of memory: the state, the lock with its two conditions, and the places for `capacity` values |
| `send` and `recv` | one lock, one copy of a `T` and one wake-up each. No memory is reserved |
| A thread that waits | it sleeps and uses no processor time |

### What to watch out for

- A release build does not check for a `with` inside another `with` on the same lock. On Linux the thread then waits for ever. macOS stops the program without a message.
- If nobody receives any more, a `send` waits for ever once the channel is full. The program `bills` works because its three orders fit into the channel `orders`, so `main` reaches the loop that receives. With hundreds of orders, both channels would fill up. `main` would wait for space in `orders`, while the worker waits for space in `bills`. To prevent this, let a second job do the sending, or receive between two sends.
- If you forget `close`, a receiver waits for ever after the last value.
- Keep slow work out of `with`, such as reading a file, a `sleep` or a `send`. Every other thread has to wait for it.
- Never call `join` inside `with`. The job may need the same lock, but your thread has it until the job is done. Then both wait for ever, or macOS stops the program. In some runs it goes well, so a test may not find the mistake. Call `join` first, and take the lock after that.

## Finding mistakes between threads

### In short

A mistake between threads may show up in only one run out of a thousand. A dev build therefore looks for the common mistakes in every run, and tells you which lock or job is wrong. With the option `--anti.threads=1` you can find out whether threads cause the problem at all.

One such mistake is to take two locks in different orders. Suppose one thread has the lock of `stock` and waits for `orders`. Another thread has the lock of `orders` and waits for `stock`. Both then wait for ever. This is called a deadlock. The program below uses only one thread, so it runs without a problem. The mistake is still in the code, and a dev build finds it.

```anti
//! name: two_orders
import anti.io;
import anti.thread;

struct Shop
{
	stock: *thread.Locked<int>,
	orders: *thread.Locked<int>,

	fn sell(self)
	{
		self.stock.with(fn(s) {
			self.orders.with(fn(o) {
				*o += 1;
				*s -= 1;
			});
		});
	}

	fn cancel(self)
	{
		self.orders.with(fn(o) {
			self.stock.with(fn(s) {
				*o -= 1;
				*s += 1;
			});
		});
	}
}

fn main() -> int
{
	let shop = Shop {
		stock: alloc thread.Locked<int> { },
		orders: alloc thread.Locked<int> { },
	};
	shop.stock.with(fn(s) { *s = 10; });
	shop.sell();
	shop.sell();
	shop.cancel();
	shop.stock.with(fn(s) { io.println(f"{*s} in stock"); });
	delete(shop.orders);
	delete(shop.stock);
	return 0;
}
```

```text output
9 in stock
```

`sell` takes the lock of `stock` first and then the lock of `orders`. `cancel` takes them the other way round. When you run the program with `anti run`, it prints the same output, with this line before it:

```text
anti: the lock of `stock` taken after `orders` at com/example/shop.anti:22, and before it at com/example/shop.anti:12
```

The report names both locks and both lines. Take the locks in the same order everywhere, and the report disappears.

Cost: a release build records nothing about locks. A dev build does extra work for each `with`, as the table in the section before this one shows.

### Compared with Java, C and C++

Java shows a deadlock in a thread dump, after it has happened. C and C++ have ThreadSanitizer, a separate build that finds races and wrong lock orders. The compilers of these three languages report neither.

### All the rules

This table shows what happens for each mistake in the two kinds of build.

| Mistake | Dev build | Release build |
|---|---|---|
| two locks taken in opposite orders | reports it once, with both places, and continues | says nothing. The program may wait for ever |
| a `with` inside another `with` on the same lock | stops with `the lock is held by this thread` and the place | waits for ever, or macOS stops the program |
| a job that was never joined | reports ``a `Job` was never joined`` when the program ends | says nothing |
| a `size` below 1 for `parallel` | stops with the value and the place. If the size is a constant, the compiler already gives an error | uses 1 |
| a second `join` | stops with ``stale handle in `Job.join` `` | ends with the same message |
| a `send` after `close` | stops with `` `send` on a closed channel`` | ends with the same message |

There is one mistake that no build finds: a race through a function that a worker calls. The compiler checks what you pass to a worker, and which names the worker itself uses. It does not look into the functions that the worker calls.

```anti
//! name: unseen
import anti.thread;

pub let seen: int = 0;

fn note(n: int)
{
	seen += n;
}

worker fn walk(chunk: []int) -> int
{
	for x in chunk {
		note(x);
	}
	return chunk.len;
}
```

The worker `walk` uses no module variable itself, so the compiler accepts it. But it calls `note`, which changes the module variable `seen`. If two threads do this at the same time, some of the additions get lost. To repair it, return the sum as the result of the worker, or pass the worker an `Atomic`.

If your program sometimes gives a wrong answer, work through these steps:

1. Run it with one thread, as `anti run -- --anti.threads=1`. The chunks of `parallel` then run one after the other in the calling thread. If an answer of `parallel` is still wrong, threads are not the cause. For jobs this test says less, because a job still runs at the same time as `main`. Two jobs can also still overlap. If a job waits in the queue, `join` runs it in the calling thread, while the thread of the pool runs another one.
2. Look for module variables in the functions that your workers call.
3. Look for a `load` followed by a `store` on the same atomic. Also look for two values that belong together but have two separate locks.
4. Run the program as a dev build with real data. Read the standard error for the reports described above.

### How the compiler implements it

In a dev build, the compiler adds one call before each `with`. The call passes the name of the lock, the file, the line and the column to the runtime.

The runtime keeps a list for each thread of the locks that the thread has at the moment, up to 32 of them. When a thread takes a lock while it already has another one, the runtime records which of the two came first. These pairs are stored in one table, which has a lock of its own. If the table already contains the same pair in the opposite order, the runtime prints the report.

In the source of the compiler: `src/rt/lock.c` for the record of the locks, and `src/rt/handle.c` for the jobs that are still open when the program ends.

### What it costs

| What you use | What it takes |
|---|---|
| A release build | nothing is recorded. Each `with` reads two values that belong to its thread. In a release build they are always empty |
| `with` in a dev build, when the thread has no other lock | one more call, and one entry in the list of the thread |
| `with` in a dev build, when the thread has another lock | one lock, and two searches in the table for each lock that the thread has. The first pair reserves a block on the heap. The block doubles in size when it is half full |
| `--anti.threads` | one read from memory each time the pool is asked for work |

### What to watch out for

- The report about two orders comes when the second order runs for the first time. If no run reaches that code, nothing is reported.
- With `--anti.threads=1` the pool has one thread for jobs. Two jobs that wait for each other may then wait for ever.
