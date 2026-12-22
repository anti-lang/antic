---
title: "Threads"
description: "Workers, jobs, atomics, locks, channels, and what the checker refuses."
summary: "`worker fn`, `anti.thread` and what the checker refuses of each, with how antic builds it and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-22T12:00:00+01:00
draft: true
weight: 130
tags: [compilers, programming-languages]
keywords: [threads, workers, atomics, locks, channels]
---

A function marked `worker fn` runs on another thread, and the checker refuses every parameter that two threads could change at once. The module `anti.thread` starts workers and holds what they share. No statement of the language belongs to threads.

## Workers

### What you know

Java starts a `Thread` with any `Runnable`, and C++ and C start one with any function. None of the three checks what the function reaches.

### The feature

`worker` stands directly before `fn` at module level, after `pub` or `export`. A worker takes no type parameters and cannot fail. The body of a worker names no module variable. A function that the worker calls may, and the checker makes no claim about that race, by `K-9`.

Each parameter and the result are of a type that may be sent:

- a number, a `bool`, a `char` or an enum
- a struct, a tuple, an array or a `?T` of such types
- `*thread.Atomic<T>`, and `*thread.Locked<T>` and `*thread.Channel<T>` of a `T` that may be sent
- `*thread.Locked<T>` where `T` is a `List`, a `Map` or a `Set` of such elements

A slice, a `str`, a pointer to anything else, a class, a function and a handle may not. The one exception is the chunk of `thread.parallel`, a worker with one parameter `[]T`.

`thread.parallel(items, size, work)` cuts a slice into chunks of `size` elements and runs the worker over each. It returns when every chunk is done, with the results in the order of the chunks. `thread.start(work, arg)` runs a worker of one parameter as a job and gives a `Job<R>`, whose `join()` waits and gives the result.

```anti
//! name: workers
import anti.io;
import anti.text;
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
	let line = f"{parts.len} chunks: {parts[0]} {parts[1]} {parts[2]}, a job: {job.join()}";
	io.println(line);
	free(line.ptr);
	free(parts.ptr);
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

### How antic builds it

The code of a worker is that of any other function, and a program may call it directly. Its type is `worker fn(A) -> R`, which `start` and `parallel` take. A worker converts to the plain function type, and a plain function does not convert to the type of a worker. The library file carries the mark, which `anti doc` prints.

The runtime keeps one pool of threads, which the first call starts. It holds the count of the option `--anti.threads`, or one thread for each processor. The thread that calls `parallel` runs chunks as well.

Where it lives: `sema_check_worker` of `src/antic/sema_thread.c`, `sema_refuse_worker_variable` of `src/antic/sema_expr.c`, `src/std/anti/thread.anti` and `src/rt/threads.c`.

### What it costs

| Cost | Count |
|---|---|
| A direct call of a worker | the call of a function |
| `parallel` | one allocation for the results, and a lock taken twice per chunk |
| `start` with `join` | two allocations and a lock and an entry in the table of handles |

### Pitfalls

- The chunks of `parallel` follow `size` alone and never the number of threads, so the results are the same on every machine. A small `size` spends its time in the pool.
- A second `join` ends the program with "stale handle in `Job.join`".
- The program ends when `main` does, also while a job runs. A dev build reports a job that nothing joined.

## Atomics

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

Every operation is sequentially consistent, and no form names a weaker order. `add` and `sub` wrap in both modes and have no overflow check.

```anti
//! name: counters
import anti.io;
import anti.text;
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
	let line = f"claims {first} {second}, add gives {before} and leaves {after}";
	io.println(line);
	free(line.ptr);
	delete(hits);

	let total = alloc thread.Atomic<int> { };
	let one = thread.start(tally, total);
	let two = thread.start(tally, total);
	let done = one.join() + two.join();
	line = f"{total.load()} of {done}";
	io.println(line);
	free(line.ptr);
	delete(total);
	return 0;
}
```

```text output
claims true false, add gives 1 and leaves 2
1000 of 1000
```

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
  %v8.i = getelementptr inbounds nuw i8, ptr %p0, i64 8
  %v13.i = atomicrmw add ptr %v8.i, i64 1 seq_cst, align 8
  ret i64 %v13.i
...
  %v23.i = cmpxchg ptr %v15.i, i64 0, i64 1 seq_cst seq_cst, align 8
  %v24.i = extractvalue { i64, i1 } %v23.i, 1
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
- A counter that would take `memory_order_relaxed` in C++ pays for a full barrier on every `add`.

## Locks and channels

### The feature

`thread.Locked<T>` holds a value behind a lock, and starts at the default of `T`. `with(f)` holds the lock while `f` runs on the value, and nothing else reaches it.

`thread.Channel<T>(capacity)` is a queue between threads. `send(v)` waits while the channel is full. `recv()` waits while it is empty, and gives `none` once the channel is closed and empty.

```anti
//! name: queue
import anti.collection.{List};
import anti.io;
import anti.text;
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
	let line = f"{count} squares, sum {sum}";
	io.println(line);
	free(line.ptr);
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

A lock is one word of the operating system, held in the eight bytes before the value. A dev build passes each `with` the name of the lock and its place in the source. The runtime then keeps the order in which each thread takes its locks. It reports two locks taken in opposite orders once, with both places, and the program goes on. A release build has no record.

A dev build stops a `with` on a lock that its thread holds already, with "the lock is held by this thread". It stops a `send` on a closed channel as well, and a release build ends the program there.

Where it lives: `src/std/anti/thread.anti`, `src/rt/lock.c` and `src/rt/sync.c`.

### What it costs

| Cost | Count |
|---|---|
| A `Locked<T>` | the table pointer, one word and the value |
| `with` that no other thread waits for | two atomic operations and two calls |
| A `Channel<T>` | three allocations, and a lock per `send` and per `recv` |

### Pitfalls

- In a release build a `with` inside a `with` on the same lock waits for ever.
- A `send` with nobody left to receive waits for ever once the channel is full.
