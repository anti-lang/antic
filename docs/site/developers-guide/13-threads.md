---
title: "Threads"
description: "Workers, jobs, atomics, locks and channels: when to use each, how each works inside, what it costs and what the checker refuses."
summary: "`worker fn` and `anti.thread`: a slice worked on in chunks, a job beside the program, atomics, locks and channels. A real task for each, how the pool, a lock and a channel work inside, what each costs and what the checker refuses."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 130
tags: [compilers, programming-languages]
keywords: [threads, workers, atomics, locks, channels]
---

A thread is a line of work that runs at the same time as others. A processor with eight cores runs eight of them at once. A program that uses one leaves seven idle.

Threads help with two problems. A long computation ends sooner when each thread does a part of it. And a program goes on with one thing, such as answering its user, while another thread does something slow.

The danger of threads is a value that two of them change at the same moment. The result then depends on which came first, and it differs from run to run. That mistake is called a race. In Anti a function that runs on another thread is marked `worker fn`. The compiler refuses every parameter through which two threads could change one value unseen. The module `anti.thread` starts workers and holds what they share. No statement of the language belongs to threads.

Each section opens with "In short": what the feature is for, a small program and its cost. Read those parts first if you are learning the language.

| You want to | Take | Section |
|---|---|---|
| do one computation over a large slice | `thread.parallel` | [Workers](#workers) |
| run one task beside the program and fetch its result | `thread.start`, a job | [Workers](#workers) |
| count, give out numbers or raise a flag from more than one thread | `thread.Atomic<int>` | [Atomics](#atomics) |
| let more than one thread change a struct, a list or a map | `thread.Locked<T>` | [Locks and channels](#locks-and-channels) |
| hand values from one thread to another as they come | `thread.Channel<T>` | [Locks and channels](#locks-and-channels) |
| find a mistake between threads | a dev build and `--anti.threads` | [Finding mistakes between threads](#finding-mistakes-between-threads) |

Take the first row that fits. A worker of `parallel` shares nothing, so nothing can go wrong between two of them. Each row below it shares more and asks more care of you.

Three rules hold in the whole chapter. A worker gets everything it needs through its parameters. Its answer is its result. The program ends when `main` returns, also while a worker runs.

The words "heap" and "lock" stand in every section. The heap is the memory that `alloc` gives and `delete` takes back, as [chapter 12]({{% relref "12-memory" %}}) describes. A lock is a mark that one thread at a time can hold, and every other thread that wants it waits.

## Workers

### In short

Mark a function with `worker` and another thread may run it. `thread.parallel` cuts a slice into chunks and runs the worker on each. It comes back when all are done, with one result per chunk.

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

`measure` sees one chunk and knows nothing of the others. `main` puts the four answers together afterwards. That is the form of most parallel work: cut, compute, combine.

`thread.start` runs a worker once, as a job, while the program goes on. `join` waits for the job and gives its result.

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

The worker of a job takes one parameter. Put two values into a tuple, as `(0, 50000)` here.

`main` counts one half itself while the job counts the other. `count_primes` is an ordinary function there, called directly.

Use `parallel` for many elements that get the same treatment. Use a job for one task that differs from what `main` does. Use neither for a few instructions of work. Each hand-over takes locks and may wake a sleeping thread.

Cost: `parallel` allocates one block for the results, and takes a lock at most twice per chunk. A job allocates two blocks. The threads start once per program and stay.

### What you know

Java starts a `Thread` with any `Runnable`, and C++ and C start one with any function. None of the three checks what the function reaches.

### The feature

`worker` stands directly before `fn` at module level, after `pub` or `export`. A worker takes no type parameters and cannot fail. The body of a worker names no module variable, which is one declared outside every function. An anonymous function inside the worker is part of its body, so the rule holds there too. A `const` of the module is allowed. A function that the worker calls may name a module variable, and the checker makes no claim about that race.

Each parameter and the result are of a type that may be sent:

- a number, a `bool`, a `char` or an enum
- a struct, a tuple, an array or a `?T` of such types
- `*thread.Atomic<T>`, and `*thread.Locked<T>` and `*thread.Channel<T>` of a `T` that may be sent
- `*thread.Locked<T>` where `T` is a `List`, a `Map` or a `Set` of such elements

A slice, a `str`, a pointer to anything else, a class, a union, a function and a handle may not. A handle is a value such as an open file, a window or a job. The one exception is the chunk of `thread.parallel`, a worker with one parameter `[]T`. Its `T` is a type that may be sent, so a chunk of `str` or of slices is refused.

A worker of `parallel` and of `start` has a result. One that has nothing to say gives an `int`, such as the count of what it did.

A worker may print. A text of up to 256 bytes goes out whole, its newline included, so two threads do not mix their lines. The order of the lines differs from run to run.

`thread.parallel(items, size, work)` cuts a slice into chunks of `size` elements and runs the worker over each. It returns when every chunk is done, with the results in the order of the chunks. `thread.start(work, arg)` runs a worker of one parameter as a job and gives a `Job<R>`, whose `join()` waits and gives the result. The job keeps `arg`, so `start(work, &x)` for a local `x` is refused, by [chapter 11]({{% relref "11-ownership" %}}). A worker that needs two values or more takes a tuple or a struct.

A worker sees what stood in memory before the `start` or `parallel` that began it. After `join`, or once `parallel` returns, the caller sees what the worker wrote. While both run, they share data only through an `Atomic`, a `Locked` or a `Channel`. For any other memory, nothing says when one thread sees what another wrote. [Chapter 25]({{% relref "25-memory-model#memory-and-threads" %}}) has the whole list.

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

The checker refuses each of the following.

```anti refused
//! error: `names: []str` cannot be sent to a worker
worker fn longest(names: []str) -> int { return names.len; }
```

```anti refused
//! error: a `worker fn` takes no type parameters
worker fn first<T>(chunk: []T) -> int { return chunk.len; }
```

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

```anti refused
//! error: a worker does not name the module variable `hits`
pub let hits: int = 0;

worker fn count() { hits += 1; }
```

### A chunk that a worker changes

A chunk is a view of the slice of the caller, and no two chunks overlap. A worker may therefore write into its chunk. The program below makes the pixels of a grey image lighter, one row per chunk, in place.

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

### Text in a worker

A `str` cannot be sent, since a view says nothing about how long its bytes live. The bytes of a text go through `parallel` as a `[]byte`, because `parallel` returns before they can end. The program below counts the lines of a long text.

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

A chunk may start in the middle of a line or of a character. Counting the byte of a newline works across such a cut. Counting words does not, since a word on the border would count twice.

### The size of a chunk

A chunk should hold enough work to make the locks around it disappear. Thousands of elements per chunk suit a loop with a few instructions per element. A chunk of one element suits a worker that computes for long on each, such as a row of an image.

Make more chunks than there are threads when the work per element differs. A thread that ends early then takes the next chunk, and none sits idle.

### How antic builds it

The code of a worker is that of any other function, and a program may call it directly. Its type is `worker fn(A) -> R`, which `start` and `parallel` take. A worker converts to the plain function type, and a plain function does not convert to the type of a worker. The library file carries the mark, which `anti doc` prints.

The runtime keeps one pool of threads, which the first call starts and which lives until the program ends. It holds at most as many threads as the option `--anti.threads` says, or as there are processors. `parallel` starts one less, since the caller works as well. One lock guards the state of the pool.

`parallel` works in these steps:

1. It allocates room for one result per chunk.
2. It takes the lock, publishes the slice and the number of chunks, and wakes the threads that sleep.
3. Each thread takes the lock, notes the number of the next free chunk and gives the lock back. It runs the worker, writes the result into the place of that chunk, and takes the lock again to say that the chunk is done.
4. The thread that called `parallel` takes chunks as well. It notes the end of one chunk and takes the next under one lock. With `n` threads in the count, `n - 1` threads of the pool help it.
5. When no chunk is left it sleeps until the last one is done.

An empty slice gives an empty result at once. A system that gives no thread changes nothing but the time, since the caller takes chunks until none is left.

A `parallel` inside a worker of `parallel` finds the pool busy. It then runs its own chunks one after the other in its own thread, and gives the same result.

`start` puts the job at the end of a queue and wakes the threads. The first free one takes it. `join` looks in the queue first. When no thread has taken the job yet, the thread that joins runs it itself. Otherwise it sleeps until the job is done. A free thread of the pool takes a job before it takes a chunk.

A `Job<R>` is a handle, two numbers of 8 bytes. One is the place of the job in a table of the runtime. The other counts how often that place was used again. `join` ends the entry and the count moves on, so a second `join` no longer matches and the runtime reports it.

Where it lives: `sema_check_worker` of `src/antic/sema_thread.c`, `sema_refuse_worker_variable` of `src/antic/sema_expr.c`, `src/std/anti/thread.anti` and `src/rt/threads.c`.

### What it costs

| Cost | Count |
|---|---|
| A direct call of a worker | the call of a function |
| `parallel` | one allocation for the results. Per chunk one lock in the calling thread, or two in a thread of the pool |
| `start` with `join` | two allocations and an entry in the table of handles. `start` and `join` each take the lock of the pool and that of the table, and the thread that runs the job takes the lock of the pool twice |
| Bytes of a `Job<R>` | 16 |
| The first call | the start of the threads, as many as the count for a job and one less for `parallel` |
| A thread with no work | it sleeps and takes no time of a processor |
| `parallel` with `--anti.threads=1` | no thread at all. The caller runs every chunk |

### Pitfalls

- The chunks of `parallel` follow `size` alone and never the number of threads, so the results are the same on every machine. A small `size` spends its time in the pool.
- A second `join` ends the program with "stale handle in `Job.join`".
- The program ends when `main` does, also while a job runs. A dev build reports a job that nothing joined.
- A job that waits for another one through a channel or an atomic needs a free thread for it. Jobs that wait for each other so need as many threads as there are such jobs. A `join` needs no free thread, since it runs a job that nobody took.
- The results of `parallel` are heap memory, and the program deletes them.
- A `delete` of an atomic, a lock or a channel while a job still uses it is a use after the end. Look at each `return` between `start` and `join`: a `try` there leaves the function while the job runs on.
- `catch fatal` in a worker ends the whole program.
- A function that a worker calls may read and write a module variable, and the compiler says nothing about it. Two threads that do so race.

## Atomics

### In short

An atomic is one integer that two threads or more may change at once. Each change happens as a whole, so none gets lost. Use it for a count, for giving out numbers and for a flag.

Here four jobs share the rows of a picture. `next` gives each row to one job. `add` returns the value before it added, so no two jobs get the same number.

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

Row 199 has far more dots than row 1. A job that gets short rows comes back for the next one sooner, so the four stay busy until the end.

What jobs share comes from `alloc`. The compiler refuses the address of a local there, also when a `join` stands in the same block, since it does not compare when the two end. Delete what jobs share after the last `join`, as the two `defer` lines do at the end of `main`.

`next += 1` on a plain `int` reads, adds and writes. Two threads could read the same number and both write one more than it. An atomic closes that gap.

Use a `Locked` when two values must change together. An atomic holds one integer alone.

Cost: 16 bytes, and one instruction per operation. When two cores or more use the same atomic they hand its value to each other. The instruction then takes longer than a plain addition.

### What you know

Java has `AtomicInteger` as an object with methods. C++ has `std::atomic<T>` with a memory order per operation, and C11 has `_Atomic`. In C and C++ the operators `++` and `=` work on an atomic.

### The feature

`thread.Atomic<T>` is a class that holds one integer and starts at 0. It stands in place as a field of a class, or on the heap where more than one thread reaches it.

| Operation | Gives | Does |
|---|---|---|
| `x.load()` | the value | reads |
| `x.store(v)` | nothing | writes |
| `x.swap(v)` | the value before | writes `v` |
| `x.add(v)` | the value before | adds |
| `x.sub(v)` | the value before | subtracts |
| `x.compare_swap(old, new)` | a `bool` | writes `new` when the value is `old`, and says whether it did |

`T` is an integer type of any width. A `bool` and a float are refused, so a flag is an `Atomic<int>` that is 0 or 1.

Every operation is sequentially consistent: all threads see all operations on all atomics in one order. No form names a weaker one. `add` and `sub` wrap in both modes and have no overflow check.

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

### A flag that stops the others

Two jobs look for a number in two halves of a range. The one that finds it raises `found`, and the other one stops.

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

The jobs read the flag once per thousand numbers. A read for every number would add a load to each step of the loop.

### A change that depends on the value

`compare_swap` writes only when the value is still the one you read. In a loop it builds any change that the class does not have. This one keeps the largest value that any thread has seen.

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

When another thread changed the value between the `load` and the `compare_swap`, the call gives `false` and the loop reads again.

### What the checker refuses

```anti refused
//! error: `f64` is no integer type, which `Atomic` holds
import anti.thread;

fn run()
{
	let level = thread.Atomic<f64> { };
}
```

### How antic builds it

The operations of `Atomic<T>` name functions of `src/rt/atomic.c`, with the address, the width and the value. The emitter writes a call of one as the atomic instruction of LLVM, so a release build holds no call.

```llvm excerpt=counters target=linux-x86_64 mode=release
  %v4.i = getelementptr inbounds nuw i8, ptr %p0, i64 8
  %v9.i = atomicrmw add ptr %v4.i, i64 1 seq_cst, align 8
  ret i64 %v9.i
...
  %v15.i = cmpxchg ptr %v7.i, i64 0, i64 1 seq_cst seq_cst, align 8
  %v16.i = extractvalue { i64, i1 } %v15.i, 1
```

- The word stands at offset 8 of an `Atomic<int>`, after the table pointer. `atomicrmw add` adds 1 and gives the value before.
- `cmpxchg` gives the value it found and a flag, which `claim` returns.

x86-64 has one instruction for each.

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

- `lock xaddq` adds and leaves the old value in `%rax`.
- A load is a plain `movq`, which is sequentially consistent on x86-64.
- `lock cmpxchgq` compares with `%rax` and sets the zero flag, which `sete` copies.

macos-arm64 builds at the level `armv8.5`, which has the instructions of LSE.

```asm excerpt=counters target=macos-arm64 mode=release
<_counters.bump>:
add x8, x0, #0x8
mov w9, #0x1
ldaddal x9, x0, [x8]
ret
```

- `ldaddal` adds `x9` to the value at `[x8]` and leaves the value before in `x0`.

A level without LSE writes a loop of a load, the operation, a store and a branch. [Chapter 20]({{% relref "20-targets" %}}) describes the levels and `--cpu`, which chooses one.

Where it lives: `atomic_call` of `src/antic/llvm_emit_call.c` and `src/rt/atomic.c`.

### What it costs

| Cost | Count |
|---|---|
| Bytes of an `Atomic<T>` | the table pointer and one word |
| An operation at a level with atomic instructions | one instruction |
| Calls, allocations and locks | 0 |

### Pitfalls

- `add` gives the value before, as `getAndAdd` of Java does. No form gives the value after.
- A `load` followed by a `store` is two operations, and another thread may run between them. A `compare_swap` loop is the form for a change that reads the value first.
- A counter that would take `memory_order_relaxed` in C++ costs the same on x86-64, where both are `lock xaddq`. On ARM64 it pays for `ldaddal`, which orders the memory around it, where `ldadd` would do.

## Locks and channels

### In short

A lock guards a value that is larger than one integer. `thread.Locked<T>` holds the value, and you reach it through `with`. While one thread is inside `with`, every other thread that calls it waits.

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

The three fields change together, so no thread ever sees a `count` without its `sum`. The function inside `with` reads and changes the variables around it, as any anonymous function does. `took` is computed before the lock is taken, so the other thread waits for those few lines and no more.

A channel is a queue between threads. One thread sends values in, another receives them in the same order. The receiver sleeps while the channel is empty, and the sender sleeps while it is full. Neither has to ask whether the other is ready.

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

`close` says that nothing more comes. `recv` then gives what is left, and `none` after that, which ends the loop.

Use a lock for a value that stays in one place and that many threads look at. Use a channel for values that move on, such as jobs, events and results. Use `parallel` in place of both when the work is known before it starts.

Cost: a `with` that nobody waits for is two atomic operations. It takes no memory and puts no thread to sleep. A channel is three blocks of the heap, and each `send` and `recv` takes a lock and copies one value.

### What you know

Java marks a method `synchronized` or uses a `ReentrantLock`, and has `BlockingQueue` for a queue. C has `pthread_mutex_t`, and C++ has `std::mutex` with `std::lock_guard`. In all three the lock stands beside the value, and a line that forgets the lock compiles. None of the three has a channel in the language, and C and C++ have none in the library.

### The feature

`thread.Locked<T>` holds a value behind a lock, and starts at the default of `T`. `with(f)` holds the lock while `f` runs on the value. `f` gets a pointer to the value, so a number is written as `*v = 4`. `with` gives no result. A value that the program needs afterwards goes into a variable around the call, as `sum` below.

`f` cannot fail, so a `try` inside it is refused. Handle the failure there with `catch`, or note it in a variable around the call.

A number starts at 0 and a struct with the defaults of its fields. A struct with a field that has no default is refused where the lock is made.

`thread.Channel<T>(capacity)` is a queue between threads. `send(v)` waits while the channel is full. The channel keeps `v`, so the address of a local is refused there. `recv()` waits while it is empty, and gives `none` once the channel is closed and empty. `close()` may be called twice. A capacity below 1 ends the program in both modes.

Any number of threads may send into one channel or receive from it. Each value goes to one of them.

The pointer that `f` gets is good for that call alone. The compiler refuses to store it outside `f`, and so it does for a field or a part of the value.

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

The same holds for what a call or a loop gives you. With a list behind the lock, `l.items()` gives a view of its elements and `l.refs()` gives pointers to them. The next thread may change the list or move its elements, so neither may leave `f`:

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

Copy out what you need. A number leaves as it is, as `sum` does below, and a text leaves as `text.copy(name)`. A pointer to a `Channel`, a `Locked` or an `Atomic` that you keep in the value may leave too, since each of the three guards itself.

The compiler does not know when a function gives you new memory. If `s.line()` makes a text with `text.format`, bind it inside `f`, copy it out and delete the first text. For an object, make it before the lock and fill it inside `f`:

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

Inside `f` you may collect parts in a `List`, a `Map` or a `Set` that you make there. You may also assign a part to a field of a local object, or of one that you make with `alloc`. Such an object may then go into the value and nowhere else. So a new first element of a linked list needs no more than this:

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

Fill the object before anything else holds it. After `also = node` the compiler refuses a part in `node`.

A part is refused at a `keep` parameter of any other function, also of a `construct`, since that function may store it anywhere. The `push` of your own class below `List` is refused too. Assign the field yourself instead, as `node.next = c.first` does. A private field of a class from another module leaves no such way.

The same rules hold for a function that you write inside `f`. In `s.each(fn(x) { })` the `x` is a part, so `x.next` may not leave either.

A generic function that hands a `T` out of `f` takes a number, a struct without pointers or a `*Channel`. `pop<int>` compiles, and `pop<str>` is refused where you write it.

The compiler misses a part of the value in eight cases, so take care there:

- You pass a named function to `with`. Write `f` in the call, as every example here does.
- Your own function takes a function and hands it on to `with`.
- You pass the value to a function that stores a part of it, in another argument or in a module variable.
- The value holds a `*List` that leads to your own class below `List`. Its `push` stores the element elsewhere.
- A pointer leads to a part of the value on one path and outside the lock on another. You store a part through it.
- A local holds parts of two values, each behind a lock of its own. You put them into one of the two.
- You pass an object from outside the lock and a part of the value to one function, together with a function literal. The literal gets both and stores the part in the object.
- You pass a new object to a function that stores it by way of a second function. A part that you assign to the object later leaves with it.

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

```anti refused
//! error: `str` cannot be sent to a worker, so `Channel` does not take it
import anti.thread;

fn run()
{
	let names = alloc thread.Channel<str>(4);
	delete(names);
}
```

### How antic builds it

A lock is one word of memory, in the eight bytes before the value. The word is 0 while nobody holds the lock. On Linux `with` changes it from 0 to 1 with one atomic instruction, and back at the end. A thread that finds it held sets it to 2 and asks the system to let it sleep on that word. The thread that gives a lock back and finds 2 wakes one sleeper. macOS and Windows have such a word of their own, `os_unfair_lock` and `SRWLOCK`, and the runtime uses those.

So a lock that nobody waits for puts no thread to sleep. One that others wait for costs a sleep and a wake-up, which are calls into the system.

A dev build passes each `with` the name of the lock and its place in the source. The runtime then keeps the order in which each thread takes its locks. It reports two locks taken in opposite orders once, with both places, and the program goes on. A release build has no record.

A channel is a ring. It has room for `capacity` values in one block, the place of the oldest value and a count. A lock stands beside it, and two conditions. A condition is a place where threads sleep until another thread wakes them.

- `send` takes the lock. While the ring is full it sleeps on the condition "not full". Then it copies the value behind the newest one, wakes one receiver and gives the lock back.
- `recv` takes the lock. While the ring is empty and open it sleeps on the condition "not empty". Then it copies the oldest value out, wakes one sender and gives the lock back.
- `close` sets a mark and wakes every thread that sleeps on either condition.

The places are used again and again, so a channel allocates nothing after it is made.

A dev build stops a `with` on a lock that its thread holds already, with "the lock is held by this thread". It stops a `send` on a closed channel as well, and a release build ends the program there.

Where it lives: `src/std/anti/thread.anti`, `src/rt/lock.c`, `src/rt/sync.c` and `src/rt/platform_posix.c`.

### What it costs

| Cost | Count |
|---|---|
| A `Locked<T>` | the table pointer, one word and the value |
| `with` that no other thread waits for | two atomic operations and two calls |
| `with` in a dev build | the same, a walk of the locks that the thread holds, and one more lock when it holds any |
| A `Channel<T>` | 24 bytes for the object and three allocations: the state, the lock with its two conditions, and the room of `capacity` values |
| `send` and `recv` | one lock, one copy of a `T` and one wake-up each. No allocation |
| A thread that waits | it sleeps and takes no time of a processor |

### Pitfalls

- A release build does not look for a `with` inside a `with` on the same lock. On Linux the thread waits for ever. macOS kills the program, with no message.
- A `send` with nobody left to receive waits for ever once the channel is full. The program `bills` works because its three orders fit into `orders`, so `main` reaches the loop that receives. With hundreds of them `main` would fill `orders` while the worker waits for room in `bills`. Let a second job send, or receive between two sends.
- Forget the `close`, and a receiver waits for ever after the last value.
- Keep slow work out of `with`, such as a file, a `sleep` or a `send`. Every other thread waits for it.
- Never call `join` inside `with`. The job may want the same lock, which your thread holds until the job ends. Both then wait for ever, or macOS kills the program. It goes well in some runs, so a test may miss it. Join first, and take the lock after that.

## Finding mistakes between threads

### In short

A mistake between threads may show in one run of a thousand. A dev build looks for the common ones in every run, and tells you which lock or job is wrong. The option `--anti.threads=1` helps to find out whether threads are the cause at all.

Two locks taken in two orders can stop a program for ever. One thread holds `stock` and wants `orders`, the other holds `orders` and wants `stock`. The program below does nothing wrong in one thread, and it still has the mistake.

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

`anti run` prints the same line, and this one before it:

```text
anti: the lock of `stock` taken after `orders` at com/example/shop.anti:22, and before it at com/example/shop.anti:12
```

Take the locks in the same order everywhere, and the report is gone.

Cost: a release build keeps no record. A dev build pays for each `with`, as the table above says.

### What you know

Java shows a deadlock in a thread dump, after it happened. C and C++ have ThreadSanitizer, a build of its own that finds races and lock orders. None of the three compilers reports either.

### The feature

| Mistake | A dev build | A release build |
|---|---|---|
| two locks taken in opposite orders | reports it once, with both places, and goes on | says nothing. It may stop for ever |
| a `with` inside a `with` on one lock | stops with `the lock is held by this thread` and the place | waits for ever, or macOS kills it |
| a job that nothing joined | reports ``a `Job` was never joined`` at the end | says nothing |
| a `size` below 1 for `parallel` | stops with the value and the place. The compiler refuses a constant one | takes it as 1 |
| a second `join` | stops with ``stale handle in `Job.join` `` | the same message, and ends |
| a `send` after `close` | stops with `` `send` on a closed channel`` | the same message, and ends |

What no build finds is a race through a function that a worker calls. The compiler checks what you hand to a worker and what the worker names. It does not follow the calls.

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

`walk` names no module variable, so the compiler takes it. `note` changes one, and two threads that do so lose counts. Give the sum back as the result of the worker, or send it an `Atomic`.

A way to work through a program that sometimes gives a wrong answer:

1. Run it with `--anti.threads=1`, as `anti run -- --anti.threads=1`. The chunks of `parallel` then run one after the other in the calling thread. An answer of `parallel` that is still wrong has nothing to do with threads. A job still runs beside `main`. A `join` of a job that waits in the queue runs it in the joining thread, so two jobs may still overlap.
2. Look for module variables in the functions that your workers call.
3. Look for a `load` followed by a `store` on one atomic, and for two values behind two locks that belong together.
4. Run it in dev mode with real data, and read the standard error for the reports above.

### How antic builds it

In a dev build the compiler puts one more call before each `with`. It hands the runtime the name of the lock, the file, the line and the column. The runtime keeps a stack of the locks that each thread holds, up to 32 deep. For each pair it sees, it records which one came first, in a table with a lock of its own. A pair that the table holds the other way round is the report.

Where it lives: `src/rt/lock.c` for the record of the locks, and `src/rt/handle.c` for the jobs that are open at the end.

### What it costs

| Cost | Count |
|---|---|
| A release build | no record. Each `with` reads two values of its thread, which stay empty |
| A `with` in a dev build, no other lock held | one call more, and a push on the stack of the thread |
| A `with` in a dev build, another lock held | one lock and two lookups for each lock held. The first pair takes a block of the heap, which doubles when it is half full |
| `--anti.threads` | one load each time the pool is asked for work |

### Pitfalls

- The report of two orders comes when the second order first runs. A path that no run takes is not reported.
- With `--anti.threads=1` the pool has one thread for jobs. Two jobs that wait for each other may then wait for ever.
