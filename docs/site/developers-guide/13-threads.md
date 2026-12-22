---
title: "Threads"
description: "Workers, atomics, and what the checker refuses."
summary: "`worker fn`, atomics, and what the checker refuses of each, with how antic builds it and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-10-26T12:00:00+01:00
draft: true
weight: 130
tags: [compilers, programming-languages]
keywords: [threads, workers, atomics]
---

A function marked `worker fn` may run on another thread, and the checker holds it to rules of its own. The module `anti.thread` is to start the threads, and this version of antic has none yet. An atomic operation is one instruction of the processor.

## Workers

### What you know

Java starts a `Thread` with any `Runnable`, and C++ and C start one with any function. None of the three checks what the function reaches.

### The feature

`worker` stands directly before `fn`, after `pub` or `export`. A worker is an ordinary function as well, and a call runs it on the calling thread. It may take any parameter a function takes, may fail, and may be a function value.

The checker walks every function of the module that a worker reaches by name.

- The checker refuses a `delete` of an object, since another worker may hold it. It does not enter a function that the worker receives, so such a function may `delete`.
- The body of a worker, and a function literal inside it, names no module variable. A function that the worker calls may.

A worker takes a function that captures nothing. A closure shares its variables with the thread that made it, so the call refuses one.

```anti
//! name: workers
import anti.io;
import anti.text;

class Image
{
	pub rows: int = 0,
	pub atomic done: int = 0,
}

worker fn scale(image: *Image, by: int, f: fn(int) -> int) -> int
{
	let sum = 0;
	for row in 0..image.rows {
		sum += f(row) * by;
		image.done.add(1);
	}
	return sum;
}

fn main() -> int
{
	let image = alloc Image { rows: 4 };
	let sum = scale(image, 2, fn(row) { return row + 1; });
	let line = f"sum {sum}, rows {image.done.load()}";
	io.println(line);
	free(line.ptr);
	delete(image);
	return 0;
}
```

```text output
sum 20, rows 4
```

The checker refuses each of the following.

```anti refused
//! error: a worker takes a function that captures nothing
worker fn scale(n: int, f: fn(int) -> int) -> int { return f(n); }

fn run() -> int
{
	let base = 2;
	return scale(1, fn(x) { return x + base; });
}
```

```anti refused
//! error: `finish` is a `worker fn` and cannot `delete` an object another one may hold
class Cell { pub n: int = 0, }

worker fn finish(own c: *Cell) { delete(c); }
```

```anti refused
//! error: a worker does not name the module variable `hits`
pub let hits: int = 0;

worker fn count() { hits += 1; }
```

### How antic builds it

The code of a worker is that of any other function. The library file carries the mark, which `anti doc` prints.

Where it lives: `sema_walk_worker` of `src/antic/sema_stmt.c`, `sema_refuse_worker_closure` of `src/antic/sema_closure.c` and `sema_refuse_worker_variable` of `src/antic/sema_expr.c`.

### What it costs

Nothing at run time. A call of a worker costs what the call of a function costs.

### Pitfalls

- The rules of a worker say nothing about a field that is no atomic. Two threads that change one lose changes.

## Atomics

### What you know

Java has `AtomicInteger` and `AtomicReference` as objects with methods. C++ has `std::atomic<T>` with a memory order per operation, and C11 has `_Atomic` with the functions of `stdatomic.h`. In C and C++ the operators `++` and `=` work on an atomic and are sequentially consistent.

### The feature

`atomic` marks a field of a class that is read and written by atomic operations alone.

| Place | Written |
|---|---|
| A field of a class | `pub atomic hits: int = 0,` |
| A static field of a class | `static atomic total: int = 0;` |

An atomic field holds an integer of 8, 16, 32 or 64 bits, a `bool`, a `char`, a pointer or a plain function value, which is one C function pointer. A struct takes no atomic field, and no local, parameter or result is atomic.

Every static field is atomic. The parser refuses one without the word, since a static field is a global that every thread reaches. [Chapter 9]({{% relref "09-classes" %}}) describes static fields.

Eight operations exist, written as calls on the field.

| Operation | Gives | Does |
|---|---|---|
| `x.load()` | the value | reads |
| `x.store(v)` | nothing | writes |
| `x.swap(v)` | the value before | writes `v` |
| `x.add(v)` | the value before | adds |
| `x.sub(v)` | the value before | subtracts |
| `x.and(v)` | the value before | bitwise and |
| `x.or(v)` | the value before | bitwise or |
| `x.compare_swap(old, new)` | a `bool` | writes `new` when the value is `old`, and says whether it did |

Every operation is sequentially consistent. No form names a weaker order.

Not every type takes all eight.

| Type | Operations |
|---|---|
| An integer, a `char` | all eight |
| `bool` | `load`, `store`, `swap`, `and`, `or` and `compare_swap` |
| A pointer, a nullable pointer, a function value | `load`, `store`, `swap` and `compare_swap` |

A `bool` has no arithmetic, so `and` and `or` keep it 0 or 1. A pointer has none either, so it never holds an address the program did not take, nor `none` where its type holds none.

A plain read, an assignment and `&x` of an atomic are refused. `add` and `sub` wrap in both modes and have no overflow check.

```anti
//! name: counters
import anti.io;
import anti.text;

pub class Stats
{
	pub atomic hits: int = 0,
	pub atomic busy: bool = false,
	pub atomic small: i8 = 0,
	pub plain: int = 0,

	pub static atomic total: int = 0;
}

worker fn tally(chunk: []int) -> int
{
	for x in chunk {
		Stats.total.add(x);
	}
	return chunk.len;
}

pub fn bump(s: *Stats) -> int
{
	return s.hits.add(1);
}

pub fn read(s: *Stats) -> int
{
	return s.hits.load();
}

pub fn write(s: *Stats, v: int)
{
	s.hits.store(v);
}

pub fn claim(s: *Stats) -> bool
{
	return s.busy.compare_swap(false, true);
}

pub fn mask(s: *Stats, m: int) -> int
{
	return s.hits.and(m);
}

fn main() -> int
{
	let s = alloc Stats { };
	let after = bump(s);
	let before_swap = s.hits.swap(41);
	write(s, 40);
	let sub = s.hits.sub(8);
	let and = mask(s, 48);
	let or = s.hits.or(3);
	let line = f"add {after}, swap {before_swap}, sub {sub}, and {and}, or {or}, load {read(s)}";
	io.println(line);
	free(line.ptr);

	let first = claim(s);
	let second = claim(s);
	let moved = s.hits.compare_swap(35, 100);
	let stale = s.hits.compare_swap(35, 200);
	line = f"claims {first} {second}, compare_swap {moved} {stale}, hits {s.hits.load()}";
	io.println(line);
	free(line.ptr);

	s.small.store(127);
	let old = s.small.add(1);
	line = f"an i8 at 127: add gives {old} and leaves {s.small.load()}";
	io.println(line);
	free(line.ptr);

	let numbers: [8]int = [1, 2, 3, 4, 5, 6, 7, 8];
	let seen = tally(numbers[0..4]) + tally(numbers[4..8]);
	line = f"total {Stats.total.load()} of {seen}";
	io.println(line);
	free(line.ptr);
	line = f"sizes: Stats {size_of(Stats)}";
	io.println(line);
	free(line.ptr);
	free(s);
	return 0;
}
```

```text output
add 0, swap 1, sub 40, and 32, or 32, load 35
claims true false, compare_swap true false, hits 100
an i8 at 127: add gives 127 and leaves -128
total 36 of 8
sizes: Stats 32
```

Each of `add`, `swap`, `sub`, `and` and `or` gives the value before it. Both calls of `tally` add to one static field, which every thread reaches.

The checker refuses each of the following.

```anti refused
//! error: `n` is atomic, so it is read with `load()` and written with `store(v)`
class Cell { pub atomic n: int = 0, }

fn run(c: *Cell) -> int
{
	return c.n;
}
```

```anti refused
//! error: `n` is atomic, so it is read with `load()` and written with `store(v)`
class Cell { pub atomic n: int = 0, }

fn run(c: *Cell)
{
	c.n += 1;
}
```

```anti refused
//! error: `n` is atomic, so it is read with `load()` and written with `store(v)`
class Cell { pub atomic n: int = 0, }

fn run(c: *Cell) -> *int
{
	return &c.n;
}
```

```anti refused
//! error: `hits` is atomic, so it is read with `load()` and written with `store(v)`
class Stats { pub atomic hits: int = 0, }

fn next(s: *Stats) -> int
{
	return s.hits + 1;
}
```

```anti refused
//! error: an atomic field holds an integer, a `bool`, a `char` or a pointer, found `f64`
class Gauge { pub atomic level: f64 = 0.0, }
```

```anti refused
//! error: `add` takes an atomic integer, and `on` holds `bool`
class Flags { pub atomic on: bool = false, }

fn flip(f: *Flags) -> bool
{
	return f.on.add(true);
}
```

```anti refused
//! error: `add` takes an atomic integer, and `last` holds `?*int`
class Slot { pub atomic last: ?*int = none, }

fn bump(s: *Slot, p: *int)
{
	s.last.add(p);
}
```

```anti refused
//! error: an atomic field has no `fetch`
class Cell { pub atomic n: int = 0, }

fn run(c: *Cell) -> int
{
	return c.n.fetch();
}
```

```anti refused
//! error: `add` takes 1 argument
class Cell { pub atomic n: int = 0, }

fn run(c: *Cell) -> int
{
	return c.n.add();
}
```

```anti refused
//! error: `compare_swap` takes an atomic field, and `n` is a plain one
class Cell { pub n: int = 0, }

fn take(c: *Cell) -> bool
{
	return c.n.compare_swap(0, 1);
}
```

```anti refused
//! error: `total` is `static` and must be `atomic`
class Stats
{
	static total: int = 0;
}
```

### How antic builds it

An atomic operation is a call of the runtime in antic's own IR, `anti_rt_atomic_add` and its seven siblings, with the address, the width and the value. The emitter writes each as the atomic instruction of LLVM. The module below holds four functions of the example after opt.

```llvm excerpt=counters target=linux-x86_64 mode=release keep=functions
  %v1 = getelementptr inbounds nuw i8, ptr %p0, i64 8
  %v3 = atomicrmw add ptr %v1, i64 1 seq_cst, align 8
  ret i64 %v3
...
  %v3 = load atomic i64, ptr %v1 seq_cst, align 8
...
  store atomic i64 %p1, ptr %v1 seq_cst, align 8
...
  %v1 = getelementptr inbounds nuw i8, ptr %p0, i64 16
  %v5 = cmpxchg ptr %v1, i8 0, i8 1 seq_cst seq_cst, align 1
  %v6 = extractvalue { i8, i1 } %v5, 1
  %v7 = zext i1 %v6 to i8
  ret i8 %v7
```

- `hits` is at offset 8 of a `Stats`, after the table pointer. `atomicrmw add` adds 1 and gives the value before, which `bump` returns.
- `load atomic` and `store atomic` are `read` and `write`.
- `busy` is one byte at offset 16. `cmpxchg` compares it with 0 and writes 1 on a match. It gives the value it found and a flag, and `claim` returns the flag as a byte.
- `seq_cst` on every line is the sequentially consistent order.

x86-64 has one instruction for each.

```asm excerpt=counters target=linux-x86_64 mode=release keep=functions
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
<counters.write>:
xchgq %rsi, 0x8(%rdi)
retq
...
<counters.claim>:
movb $0x1, %cl
xorl %eax, %eax
lock
cmpxchgb %cl, 0x10(%rdi)
sete %al
```

- `lock xaddq` adds and leaves the old value in `%rax`.
- A load is a plain `movq`, which is sequentially consistent on x86-64.
- A store is `xchgq`, which locks the bus without the prefix and is a full barrier.
- `lock cmpxchgb` compares with `%al` and sets the zero flag, which `sete` copies.

x86-64 has no instruction that gives the value before an `and` or an `or`. `mask` returns it, so its `and` is a loop of `lock cmpxchgq`.

```asm excerpt=counters target=linux-x86_64 mode=release keep=functions
<counters.mask>:
movq 0x8(%rdi), %rax
...
movq %rax, %rcx
andq %rsi, %rcx
lock
cmpxchgq %rcx, 0x8(%rdi)
jne 0x10 <counters.mask+0x10>
retq
```

- The `nopw` left out aligns the head of the loop. The loop computes the new value in `%rcx` from the value in `%rax` and stores it when the word still holds `%rax`.
- A failed `cmpxchgq` loads what it found into `%rax`, and `jne` goes round again.
- An `and` or an `or` whose value the program drops is one `lock andq` or `lock orq`, since it needs no value back.

linux-arm64 builds at the level `armv8.0`, which has no atomic add in one instruction. Each operation that reads and writes is a loop there.

```asm excerpt=counters target=linux-arm64 mode=release keep=functions
<counters.bump>:
add x8, x0, #0x8
ldaxr x0, [x8]
add x9, x0, #0x1
stlxr w10, x9, [x8]
cbnz w10, 0x4 <counters.bump+0x4>
ret
...
<counters.read>:
add x8, x0, #0x8
ldar x0, [x8]
ret
...
<counters.write>:
add x8, x0, #0x8
stlr x1, [x8]
ret
```

- `ldaxr` loads the value and marks the address. `stlxr` stores the sum when no other thread wrote in between and sets `w10` to zero. `cbnz` tries again otherwise.
- `ldar` and `stlr` are the load and the store with the barrier.

macos-arm64 builds at `armv8.5` and windows-arm64 at `armv8.2`. Both levels have the instructions of LSE, so the loop is one instruction.

```asm excerpt=counters target=macos-arm64 mode=release keep=functions
<_counters.bump>:
add x8, x0, #0x8
mov w9, #0x1
ldaddal x9, x0, [x8]
ret
...
<_counters.claim>:
mov w8, #0x0
add x9, x0, #0x10
mov w10, #0x1
casalb w8, w10, [x9]
cmp w8, #0x0
cset w0, eq
ret
```

- `ldaddal` adds `x9` to the value at `[x8]` and leaves the value before in `x0`.
- `casalb` compares the byte with `w8` and writes `w10` on a match. `w8` then holds what it found, and `cmp` with `cset` makes the flag.

[Chapter 20]({{% relref "20-targets" %}}) describes the levels and `--cpu`, which chooses one.

The runtime keeps `anti_rt_atomic_load` and its siblings as C functions for its own code. No program calls them for an atomic of 1, 2, 4 or 8 bytes.

Where it lives: `sema_atomic_call` of `src/antic/sema_thread.c`, the case `EXPR_ATOMIC` of `src/antic/lower_expr.c`, `atomic_call` of `src/antic/llvm_emit_call.c`, and `src/rt/atomic.c`.

### What it costs

The costs are the same in dev and in release.

| Cost | Count |
|---|---|
| Bytes of an atomic | the bytes of its type. `Stats` is 32: the table pointer, `hits`, `busy` and `small` in one word, and `plain` |
| An operation on x86-64 | one instruction, with the `lock` prefix where it reads and writes. `and` and `or` whose value the program uses: a loop of a load, the operation, a `lock cmpxchg` and a branch |
| An operation on arm64 at `armv8.2` and above | one instruction, after a `neg` for `sub` and an `mvn` for `and` |
| `add`, `sub`, `and`, `or`, `swap` and `compare_swap` on arm64 at `armv8.0` | a loop of a load, the operation, a store and a branch |
| Calls of the runtime | 0 |
| Allocations and locks | 0 |
| Checks | 0, in both modes |

A dev build adds its overflow check to a plain `+` and none to `add` of an atomic.

An atomic is the cheapest shared state for one word that each operation changes alone. A counter, a flag and a pointer published once are such words. Two words that must change together belong to one thread. A run of `load` and `store` is two operations, and another thread may run between them. A `compare_swap` loop is the form for a change that reads the value first.

### Pitfalls

For a Java programmer:

- `add` gives the value before, as `getAndAdd` does. No form gives the value after.
- An atomic is a marked variable in place. It is no object, and `size_of` counts the bytes of its type alone.

For a C programmer:

- `n++` and `n = 5` on an atomic are refused. Every access is written as a call.
- A static field without `atomic` does not parse. A module variable is a plain global, which the body of a worker never names. A function that a worker calls may still name one, and the checker makes no claim about that race, by `K-9`.

For a C++ programmer:

- No operation takes a memory order. A counter that would take `memory_order_relaxed` pays for a full barrier on every `add`.
- `compare_swap` gives a `bool` and does not hand back the value it found. A retry loop calls `load` again.
- No atomic holds an `f64` or an `f32`. A float that threads share goes into an atomic integer as a scaled value.
