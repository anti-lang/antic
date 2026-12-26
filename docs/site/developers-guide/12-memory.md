---
title: "Memory"
description: "Pointers, slices and views, the aliasing of views, the bounds checks, alloc and delete, and --memory-checks."
summary: "Pointers, slices and views with their aliasing, the bounds checks of dev mode, `alloc` and `delete`, and `--memory-checks`, each with how antic builds it and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 120
tags: [compilers, programming-languages]
keywords: [pointers, slices, views, aliasing, bounds checks, AddressSanitizer, memory checks]
---

A program keeps its values somewhere, and it often has to say where. This chapter describes the forms for that. A pointer is the address of one value, and a slice is the address of a row of values with their number. The chapter also covers memory for many copies that end together, and the two ways to find a wrong address.

Each section opens with "In short": what the feature is for, a small program and its cost. Read those five parts first if you are learning the language. The parts after them hold every rule, what the compiler makes of the feature and its exact cost.

| You want to | Section |
|---|---|
| change a value of the caller, or share one value | [Pointers](#pointers) |
| hand on a row of values, or a part of it | [Slices and views](#slices-and-views) |
| know what an index out of range does | [Bounds checks](#bounds-checks) |
| make many copies that end together | [`mem.Arena`](#memarena) |
| find a leak, or a read of memory that has ended | [--memory-checks](#--memory-checks) |

The short form of pointers, arrays and slices stands in [chapter 3]({{% relref "03-values#pointers-arrays-and-slices-in-short" %}}). This chapter goes further.

Memory comes in three kinds. A variable of a function lives in the **frame** of that function and ends with its block. What `alloc` makes lives on the **heap** until a `delete`. A literal such as `"ann"` and a variable of a module stand outside both and stay for the whole run. [Chapter 11]({{% relref "11-ownership" %}}) says who ends each thing, and this chapter says how you reach it. [Chapter 25]({{% relref "25-memory-model" %}}) draws the whole picture, and [chapter 26]({{% relref "26-choosing-memory" %}}) helps you choose a form.

Four rules hold in the whole chapter. `alloc` is a call of `malloc` and `delete` a call of `free`. A pointer or a slice never ends what it leads to. A dev build checks every index of an array, a slice and a `str` against its length, and a release build drops that check. The checker refuses, in every mode, a constant index outside a fixed array.

## Pointers

### In short

A pointer says where a value is. `&x` gives the address of `x`, and the type of that address is `*T`. `*p` reads or writes the value at the address. A function takes a pointer when it has to change something of its caller, or when a copy would cost too much. A `*T` always leads to a value, and `?*T` is the type for one that may be `none`.

```anti
//! name: transfer
import anti.io;

struct Account
{
	name: str,
	cents: int,
}

fn move(from: *Account, to: *Account, cents: int) -> bool
{
	if from.cents < cents {
		return false;
	}
	from.cents -= cents;
	to.cents += cents;
	return true;
}

fn add_one(n: *int)
{
	*n += 1;
}

fn main() -> int
{
	let ann = Account { name: "ann", cents: 5000 };
	let bob = Account { name: "bob", cents: 100 };
	let done = 0;
	if move(&ann, &bob, 1500) {
		add_one(&done);
	}
	io.println(f"{ann.name} {ann.cents}, {bob.name} {bob.cents}, moves {done}");
	return 0;
}
```

```text output
ann 3500, bob 1600, moves 1
```

`move` changes the two accounts of `main`, since it receives their addresses. With `from: Account` it would change a copy, and `main` would see nothing of it. A field behind a pointer is written `from.cents`, without a `*`.

A pointer is an address and nothing more. It keeps nothing alive, it has no arithmetic, and `p[1]` does not compile. Use a slice for a row of values.

Cost: a pointer is 8 bytes, and handing it on copies those 8. Using the value behind it is one read or write of memory. `alloc` adds one call of `malloc` and `delete` one of `free`.

### What you know

A C pointer is an address with arithmetic: `p + 1`, `p - q` and a cast to and from an integer. C++ keeps all of that and adds references. A Java reference is an address without any of it, and the collector may move the object behind it.

### The feature

`*T` is a pointer to a `T`, and `?*T` is one that may hold `none`, as [chapter 7]({{% relref "07-optionals" %}}) gives. The forms that make and use a pointer follow.

| Form | What it gives |
|---|---|
| `&x` | the address of a place: a local, a field `&s.f`, an element `&a[i]` |
| `*p` | the value behind `p`, to read or to assign |
| `p.f` | the field `f` of what `p` points at, without a `*` |
| `alloc T { }` | a new `T` on the heap with the fields of the literal, as a `*T` |
| `alloc [n]T` | `n` values of `T` on the heap, each with the default of `T`, as a `[]T` |
| `delete(p)` | ends what `p` points at and gives the memory of `alloc` back |
| `p as *U` | the same address as a pointer of another type, a view of the next section |
| `p == q` | whether two pointers of one type point at the same place. Two class pointers compare their objects, as [chapter 9]({{% relref "09-classes" %}}) gives |

`alloc` never gives `none`: the program ends with a message when no memory is left. The count `n` is an `int` of the program and may be zero, which gives a slice of length 0. A negative constant is refused, as `alloc [-1]int`. A negative count that the run computes is a failed check of a dev build. A release build has no such check, and a negative count or one whose size passes 64 bits ends the program as memory that has run out.

Every element of `alloc [n]T` holds the default of `T` before the program reads it: zero, `false`, `""`, `none`, an empty slice, or a struct or a class with the defaults of its fields. A `T` without a default is refused, and `alloc [n]?T` holds `n` times `none` in its place.

The memory of `alloc [n]T` stands at the alignment of `T`. It comes from `anti_rt_alloc_aligned` of the runtime. `malloc` aligns to 16, and a type that `align(N)` raises above that takes its memory from the allocation of the platform, which `free` of C releases as well. On Windows that memory stands at 16, since the C library there has none above it that `free` releases.

```anti
fn main() -> int
{
	let n = 4;
	let s = alloc [n]int;
	for i in 1..n {
		s[i] = i * i;
	}
	let v = s[0] + s[n - 1];
	delete(s);
	return v - 9;
}
```

A pointer has no arithmetic. `p + 1` and `q - p` are refused, a pointer does not convert to an integer or back, and `<` does not compare two pointers. A pointer has no index either. Memory that holds `n` values from `p` on is indexed through the slice `[]T { ptr: p, len: n }`.

`delete` takes memory that `alloc` gave: a `*T`, a `[]T`, a `str` or a pointer to an interface. `delete` of `none` and of `[]T { ptr: none, len: 0 }`, the default of a slice, does nothing. `alloc [0]T` takes a block of its own, which a `delete` gives back. A `delete` of an object runs its teardown first, which [chapter 11]({{% relref "11-ownership" %}}) holds. A slice of `alloc [n]T` of a class tears its elements down from the last to the first.

The safety check `escaping-local` of [References to locals and uses after the end]({{% relref "11-ownership#references-to-locals-and-uses-after-the-end" %}}) refuses a pointer to a local that is returned. It refuses one that is stored where it outlives the local. A read through a pointer after `delete` compiles and is an error of the program. `--memory-checks` reports it at run time.

```anti refused
//! error: `&x` refers to the local `x`, which ends at line
fn address(n: int) -> *int
{
	let x = n;
	return &x;
}
```

```anti
//! name: ptrs
import anti.io;

export struct Point { x: int, y: int }

export fn make(x: int) -> *Point
{
	return alloc Point { x: x, y: 0 };
}

fn four(n: int) -> []int
{
	return alloc [n]int;
}

export fn first(n: int) -> int
{
	let s = four(n);
	s[0] = n;
	let v = s[0];
	delete(s);
	return v;
}

export fn drop(p: *Point)
{
	delete(p);
}

export fn y_of(p: *Point) -> *int
{
	return &p.y;
}

export fn at(p: *int) -> int
{
	return *p;
}

fn bump(p: *int)
{
	*p += 1;
}

fn main() -> int
{
	let n = 41;
	let p = &n;
	bump(p);
	let corner = Point { x: 1, y: 2 };
	bump(&corner.y);
	let nums: [4]int = [1, 2, 3, 4];
	let third = &nums[2];
	*third = 30;
	let h = make(5);
	h.x += 1;
	*y_of(h) = 7;
	let raw = four(4);
	raw[3] = 9;
	let last = &raw[3];
	let same = last == &raw[3];
	io.println(f"n {n}, corner.y {corner.y}, nums[2] {nums[2]}, h {h.x} {h.y}, raw {at(&raw[0])} {at(&raw[3])}, same {same}");
	io.println(f"sizes: *int {size_of(*int)}, ?*int {size_of(?*int)}, *Point {size_of(*Point)}, Point {size_of(Point)}");
	delete(raw);
	drop(h);
	return first(4) - 4;
}
```

```text output
n 42, corner.y 3, nums[2] 30, h 6 7, raw 0 9, same true
sizes: *int 8, ?*int 8, *Point 8, Point 16
```

The checker refuses each of the following.

```anti refused
//! error: `-` needs numeric operands, found `*int`
fn distance(p: *int, q: *int) -> int
{
	return q - p;
}
```

```anti refused
//! error: cannot convert `*int` to `int`
fn address(p: *int) -> int
{
	return p as int;
}
```

```anti refused
//! error: `<` needs numeric, `char` or `str` operands, found `*int`
fn before(p: *int, q: *int) -> bool
{
	return p < q;
}
```

```anti refused
//! error: the operands of `==` have the types `*int` and `*f64`
fn same(p: *int, q: *f64) -> bool
{
	return p == q;
}
```

```anti refused
//! error: unary `&` needs a place
fn five() -> *int
{
	return &5;
}
```

```anti refused
//! error: a constant has no address
const LIMIT: int = 5;

fn limit() -> *int
{
	return &LIMIT;
}
```

```anti refused
//! error: unary `*` needs a pointer, found `int`
fn read(n: int) -> int
{
	return *n;
}
```

```anti refused
//! error: expected `*f64`, found `*int`
fn as_float(p: *int) -> *f64
{
	return p;
}
```

```anti refused
//! error: `*int` has no default, write `alloc [n]?*int`
fn pointers(n: int) -> []*int
{
	return alloc [n]*int;
}
```

```anti refused
//! error: `delete` takes memory from `alloc`
fn end()
{
	let n = 1;
	delete(&n);
}
```

```anti refused
//! error: `delete` takes a pointer, a slice or a `str`, found `int`
fn end(n: int)
{
	delete(n);
}
```

### How antic builds it

A pointer is the type `ptr` of LLVM in both forms. `alloc T { }` is a call of `malloc` with the size of `T`, a test of the result and the stores of the literal. A type that `align(N)` raises above 16 takes its memory from `anti_rt_alloc_aligned` instead, as `alloc [n]T` below does.

```llvm excerpt=ptrs target=linux-x86_64 mode=release
define internal noundef nonnull ptr @make(i64 noundef %p0)
b0:
  %v0 = tail call dereferenceable_or_null(16) ptr @malloc(i64 16)
  %v2 = icmp eq ptr %v0, null
  br i1 %v2, label %b1, label %b2

b1:
  tail call void @anti_rt_out_of_memory(i64 16)
  unreachable

b2:
  store i64 %p0, ptr %v0, align 8
  %v9 = getelementptr i8, ptr %v0, i64 8
  store i64 0, ptr %v9, align 8
  ret ptr %v0
```

- `malloc(i64 16)` asks for the 16 bytes of a `Point`. antic calls `malloc` of the C library itself and wraps nothing around it.
- The compare and the branch test for null. `b1` calls `anti_rt_out_of_memory`, which prints the size and ends the program.
- `b2` stores `x` at offset 0 and `y` at offset 8, and returns the address.
- The result is `nonnull`, which the type `*Point` promises every caller.

`alloc [n]T` calls the runtime with the count, the size and the alignment, and tests nothing after it.

```llvm excerpt=ptrs target=linux-x86_64 mode=release
define internal noundef i64 @first(i64 noundef returned %p0)
b0:
  %v1.i = tail call ptr @anti_rt_alloc_aligned(i64 %p0, i64 8, i64 16, i64 1)
  tail call void @free(ptr %v1.i)
  ret i64 %p0
```

- `i64 8` is the size of an `int` and `i64 16` the alignment of `malloc`. A type that `align(N)` raises above 16 passes `N`, and the runtime then takes the memory of `posix_memalign` on macOS and Linux. Windows has no aligned memory that `free` gives back, so a Windows program gets the memory of `malloc` there, aligned to 16 alone.
- The last argument asks for zeroed memory, which every default whose bytes are all zero takes. The runtime then calls `calloc`, or clears the aligned memory with `memset`. Any other default is written into each element by a loop after the call.
- The runtime multiplies. A count below zero, a product past 64 bits and memory that has run out end the program with `anti_rt_out_of_memory`.
- `delete(s)` of a slice whose elements need no teardown is a call of `free`. The store and the read of `s[0]` are gone, since LLVM knows the value.

The other three functions of the example are one instruction each.

```asm excerpt=ptrs target=linux-x86_64 mode=release
<drop>:
jmp 0x5 <drop+0x5>
...
<y_of>:
leaq 0x8(%rdi), %rax
retq
...
<at>:
movq (%rdi), %rax
retq
```

- `drop` is a jump to `free`, since a `Point` has no teardown. The disassembly of an object prints the jump without the name of its target.
- `y_of` is `&p.y`: the address in `%rdi` plus the offset 8.
- `at` is `*p`: one load, in dev mode as well. On arm64 it is `ldr x0, [x0]`.

Dev mode adds nothing to a dereference, to `alloc T { }` or to `delete`. It adds the check of the count to `alloc [n]T`.

Where it lives: the cases `EXPR_ALLOC` and `EXPR_DELETE` of `lower_expr` in `src/antic/lower_expr.c`, and `lower_new_memory` of `src/antic/lower.c`. `anti_rt_out_of_memory` and `anti_rt_alloc_aligned` of `src/rt/mem.c`.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes of a `*T` and of a `?*T` | 8 | 8 |
| `&x`, `&s.f`, `&a[i]` | one address computation | the same |
| `*p` and `p.f` | one load or store | the same |
| `alloc T { }` | one `malloc`, one compare, one branch, one store per field. Above an alignment of 16, one call of `anti_rt_alloc_aligned` in place of `malloc` | the same |
| `alloc [n]T` | one check of the count, one call of the runtime, one multiplication, one `malloc` or `calloc`. Above an alignment of 16, `posix_memalign` on macOS and Linux. One store loop for a default that is not zero | the same without the check |
| `delete(p)` without a teardown | one `free` | the same |
| Checks inserted | one per `alloc [n]T` | none |
| Atomic operations and locks | 0 | 0 |

A program for Linux links statically against musl and takes mimalloc as its `malloc` and `free`. A program for macOS or Windows, and a Linux program that links against glibc, takes the allocator of that C library.

The counts choose where a value lives and how the program reaches it.

- A local lives in the frame and costs no call. It is the form for a value whose life is the block, and the check `escaping-local` keeps every pointer to it inside that life.
- `alloc T { }` costs one `malloc` and one `free`, and is the form for a value that outlives the function that makes it.
- `alloc [n]T` costs one call of the runtime beside the allocation. It is the form for a run of values whose count is known at run time alone.
- A `*T` is 8 bytes and points at one value. A `[]T` is 16 bytes and its index is checked in dev mode. A run of values therefore travels as a slice.

### Pitfalls

For a Java programmer:

- A pointer may outlive its object. A pointer to a local is wrong once the function returns, and a pointer to heap memory is wrong after `delete`.
- `alloc [n]T` is `new T[n]` with the default of `T` in each element. A type without a default is refused, where Java fills an array with `null`.
- `p == q` compares addresses, as `==` on two references does.

For a C programmer:

- Neither `p + 1` nor `p[1]` compiles. A slice of the memory, `[]T { ptr: p, len: n }`, reaches every element.
- A pointer does not convert to an integer, so no tag lives in the low bits of an address.
- `alloc` cannot give `none`, and no test for it is written.
- `p.f` reaches a field through a pointer. No `->` exists.

For a C++ programmer:

- `delete` is one form for an object and for a slice. No `delete[]` exists, since the slice holds its length.
- A `*T` is not a reference: it can be assigned again, and it is copied as an address.

## Slices and views

### In short

An array `[4]int` holds its four values itself, and its length is part of its type. A slice `[]int` says where a row of values starts and how many there are. A function that takes a slice works for a row of any length. `a[1..3]` is the part of `a` from index 1 up to and not including 3, and it is the same memory as `a`.

```anti
//! name: weather
import anti.io;

fn average(values: []f64) -> f64
{
	let sum = 0.0;
	for v in values {
		sum += v;
	}
	return sum / values.len as f64;
}

fn correct(values: []f64, by: f64)
{
	for v in &values {
		*v += by;
	}
}

fn main() -> int
{
	let week = [12.0, 14.0, 13.0, 11.0, 15.0, 19.0, 21.0];
	let weekend = week[5..7];
	io.println(f"week {average(week[0..week.len]):.1}, weekend {average(weekend):.1}");
	correct(weekend, -2.0);
	io.println(f"sunday was {week[6]}");
	return 0;
}
```

```text output
week 15.0, weekend 20.0
sunday was 19
```

`weekend` holds no temperature of its own. `correct` writes through it, and the change shows in `week`. `for v in &values` gives the address of each element, and `for v in values` gives a copy.

`let b = a;` of an array copies every element, where Java and Python give a second name of one array. Of a slice it copies the address and the length alone.

Use an array for a few values whose number never changes. Use a slice for a parameter. Use a `List` of [chapter 16]({{% relref "16-collections" %}}) for a row that grows.

A view, `p as *U`, reads the bytes of a value as another type. A program that reads a file format or talks to a device needs one, and most programs never do.

Cost: a slice is 16 bytes, whatever its length. Taking a part copies no element. An array passed to a function by value is copied whole.

### What you know

A Java array is an object with its length, checked at every index. A C array decays to a pointer and loses its length, and the length travels beside it by convention. C++ has `std::span<T>` for a pointer with a length and `std::array<T, N>` for a fixed run of values. C and C++ forbid, by the strict aliasing rule, most reads of one object through a pointer of another type.

### The feature

`[N]T` is an array: `N` values of `T` in place, where `N` is a constant of at least 1. An array is a value. `=` copies all of it, a parameter of type `[N]T` receives a copy, and a struct holds it inline. `a.len` is `N`, a constant.

`[]T` is a slice: the address of the first element and a length. A slice owns nothing. It refers to elements that live elsewhere, in an array, in memory of `alloc` or in a collection.

| Form | What it gives |
|---|---|
| `[1, 2, 3]` | an array literal of type `[3]T` |
| `[v; N]` | an array of `N` copies of `v`. Of a class value `T { }` it makes each element in its place |
| `a[lo..hi]` | a slice of the array or the slice `a`, from element `lo` up to and not including `hi` |
| `[]T { ptr: p, len: n }` | a slice from a pointer and a length |
| `s.ptr` and `s.len` | the two parts of a slice. `s.ptr` is a `?*T` |
| `s[i]` | the element `i`, to read or to assign |
| `for x in s` | a copy of each element |
| `for x in &s` | a pointer to each element |
| `for i, x in s` | the index and a copy of each element |

A part of a slice **aliases** the slice it came from. Both refer to the same elements, and a write through one is read through the other. No form copies the elements of a slice. An array converts to a slice by `a[0..a.len]` alone, and a slice never converts to an array.

`lo` and `hi` are both written. A slice has no `==`, and its length is not assigned.

A `str` is the same pair for bytes that no program writes through. A part `s[lo..hi]` of a `str` is a `str`. `text.to_bytes(s)` of `anti.text` views a text as a `[]byte` and `text.from_bytes(b)` a slice as a text, both without a copy. `from_bytes` may fail, since the bytes may be no UTF-8, so its call carries `try` or `catch`.

No type says who holds the memory of a text or a slice. The place that made it does:

| Made by | Memory | Given back |
|---|---|---|
| a literal, `"..."` or `b"..."` | constant memory, which no program may write | never |
| `s[lo..hi]`, `text.trim`, `text.to_bytes` | that of the value it was cut from | with that value |
| `alloc [n]T`, `text.format`, `text.copy`, `text.join`, `text.lower`, `text.upper`, `text.to_c`, `io.read_line`, `io.read_all`, `fs.read_file`, `os.program_dir`, `os.user_config_dir`, `os.user_data_dir`, `os.user_cache_dir` | the heap | with `delete` |
| `fs.list` | the heap for the slice and for each name | each name with `delete`, then the slice |
| `text.split`, `split` of a pattern | the heap for the slice, the searched text for each part | the slice with `delete`, the text on its own |
| `copy` of a `mem.Arena`, `mem.slice` | a block of the `Arena` | with the `Arena` |

`delete` of a literal is refused where the compiler sees it. A `delete` of a part is an error that the compiler does not see. `--memory-checks` reports it for a part that starts after the first element. A part from index 0 on has the address of the whole block, so its `delete` frees the block and nothing reports it.

```anti refused
//! error: `delete` takes memory from `alloc`
fn end()
{
	let s = "abc";
	delete(s);
}
```

A **view** is `p as *U`: the address of `p` read as another type. It reinterprets the bytes and converts nothing. Both types are plain data, which is every type without an object or a pointer to an interface in it. A view from or to a type with one of those two is refused, since the table in it belongs to the compiler.

```anti
let one: f32 = 1.0;
let bits = *(&one as *u32);
```

Rules say which two accesses may refer to the same memory once a view exists. A release build assumes that two accesses the rules keep apart never meet, and moves and removes loads and stores by that. A program that breaks a rule is wrong, and a release build of it may give any result.

- Two accesses of the same type may meet. An integer meets the integer of the same width and the other sign.
- An access as `u8` or `i8` may meet any memory. A view as `*byte` reads and writes the bytes of any plain data.
- Every pointer is one type for these rules, a `str` and the `ptr` of a slice included.
- An enum counts as the integer it is stored in, and a `char` as a `u32`.
- A struct, a class, a tuple and a `?T` meet each part they hold. An array meets its elements.
- A field read through its union, as `u.f`, meets every field of that union. A pointer to one field, `&u.f`, reads only what was last written as that field.
- Two structs of which neither holds the other are kept apart, and so are an `int` and an `f64`.
- A view used where it stands, through a local, a field or an element along one path, reaches any memory. The first example reads an `f32` as a `u32` this way.
- A view passed on, as an argument, a result or a stored pointer, is a pointer of its own type. Its accesses follow the rules above.
- Memory of `alloc` holds no type for the optimizer until a store gives it one.

`as` from a class pointer to its base class, or to an interface of its class, is no view. It gives the same object and needs no check. The way down, from the base to the class, is `as?`, the checked conversion of [chapter 9]({{% relref "09-classes" %}}).

```anti
//! name: slices
import anti.io;

export struct Pixel { r: u8, g: u8, b: u8, a: u8 }

export fn sum(p: *int, n: int) -> int
{
	let xs = []int { ptr: p, len: n };
	let total = 0;
	for x in xs {
		total += x;
	}
	return total;
}

export fn inner(p: *int, n: int) -> int
{
	let xs = []int { ptr: p, len: n };
	let mid = xs[1..n - 1];
	return mid.len;
}

export fn bits(x: *f32) -> u32
{
	return *(x as *u32);
}

export fn keep_apart(a: *int, b: *f64) -> int
{
	*a = 1;
	*b = 2.0;
	return *a;
}

export fn may_meet(a: *int, b: *byte) -> int
{
	*a = 1;
	*b = 2;
	return *a;
}

fn double_all(xs: []int)
{
	for x in &xs {
		*x *= 2;
	}
}

fn main() -> int
{
	let nums: [5]int = [1, 2, 3, 4, 5];
	let copy = nums;
	copy[0] = 100;
	let all = nums[0..5];
	let mid = all[1..4];
	mid[0] = 20;
	double_all(mid);
	io.println(f"nums {nums[0]} {nums[1]} {nums[2]} {nums[3]} {nums[4]}, copy[0] {copy[0]}");
	let weighted = 0;
	for i, x in mid {
		weighted += i * x;
	}
	io.println(f"len {all.len} {mid.len} {nums.len}, sum {sum(&nums[0], 5)}, inner {inner(&nums[0], 5)}, weighted {weighted}");
	let one: f32 = 1.0;
	let px = Pixel { r: 1, g: 2, b: 3, a: 4 };
	let bytes = &px as *[4]byte;
	let word = &px as *u32;
	io.println(f"bits {bits(&one):x}, bytes {(*bytes)[0]} {(*bytes)[3]}, word {*word:x}");
	io.println(f"sizes: []int {size_of([]int)}, [5]int {size_of([5]int)}, Pixel {size_of(Pixel)}");
	return 0;
}
```

```text output
nums 1 40 6 8 5, copy[0] 100
len 5 3 5, sum 60, inner 3, weighted 22
bits 3f800000, bytes 1 4, word 4030201
sizes: []int 16, [5]int 40, Pixel 4
```

`copy` is a second array, so the 100 stays out of `nums`. `mid` is a part of `all`, which is a slice of `nums`: the write of 20 and the doubling land in `nums[1]` to `nums[3]`. The word `4030201` is the four bytes of the `Pixel` read as one `u32` on a little-endian target.

The checker refuses each of the following.

```anti refused
//! error: expected `[4]int`, found `[3]int`
fn short() -> int
{
	let a: [4]int = [1, 2, 3];
	return a[0];
}
```

```anti refused
//! error: expected `[]int`, found `[4]int`
fn whole() -> int
{
	let a: [4]int = [1, 2, 3, 4];
	let s: []int = a;
	return s.len;
}
```

```anti refused
//! error: expected `[4]int`, found `[]int`
fn fixed(xs: []int) -> [4]int
{
	return xs;
}
```

```anti refused
//! error: cannot assign to this expression
fn shrink(xs: []int)
{
	xs.len = 2;
}
```

```anti refused
//! error: `==` is not defined on `[]int`
fn same(xs: []int, ys: []int) -> bool
{
	return xs == ys;
}
```

```anti refused
//! error: `x` is a copy, write `for x in &xs`
fn raise(xs: []int)
{
	for x in xs {
		x += 1;
	}
}
```

```anti refused
//! error: `xs.ptr` may be `none`, check it or use `?*T`
fn first(xs: []int) -> *int
{
	return xs.ptr;
}
```

```anti refused
//! error: cannot convert `[]int` to `[]byte`
fn raw(xs: []int) -> []byte
{
	return xs as []byte;
}
```

```anti refused
//! error: an array length is at least 1
fn none_at_all() -> int
{
	return size_of([0]int);
}
```

```anti refused
//! error: a variable is not a constant expression
fn sized(n: int) -> int
{
	let a: [n]int = [0; n];
	return a[0];
}
```

### How antic builds it

A slice is two words wherever it goes. As a parameter it is two integer registers on linux-x86_64 and macos-x86_64.

```llvm excerpt=slices target=linux-x86_64 mode=dev
define hidden void @slices.double_all(i64 %p0.0, i64 %p0.1) #0 {
```

`%p0.0` is the address and `%p0.1` the length. The three arm64 targets pass the two words as one `[2 x i64]`, which is two registers as well. On windows-x86_64 the parameter is one `ptr` to a copy of the two words, which the caller makes in its frame.

An array is its elements in place, in the frame or in the value that holds it, with no header.

A part of a slice is an address computation and a subtraction. A dev build checks the bounds of the part before them, as [Bounds checks]({{% relref "12-memory#bounds-checks" %}}) shows. In the release build of `inner` both fold into the result.

```llvm excerpt=slices target=linux-x86_64 mode=release
  %v3 = add i64 %p1, -2
  ret i64 %v3
```

`xs[1..n - 1]` has the length `(n - 1) - 1`, which is `n - 2`. No memory is touched and nothing is copied.

A view where it stands is a plain load of the other type.

```llvm excerpt=slices target=linux-x86_64 mode=release
define internal noundef i32 @bits(
b0:
  %v1 = load i32, ptr %p0, align 4
  ret i32 %v1
```

The parameter is a `*f32`, and the load reads an `i32` from the same address. No conversion instruction stands between them.

The aliasing rules reach LLVM as type facts on each load and store, the `!tbaa` at the end of a line.

```llvm excerpt=slices target=linux-x86_64 mode=release
define internal noundef i64 @keep_apart(
b0:
  store i64 1, ptr %p0, align 8, !tbaa
  store double 2.000000e+00, ptr %p1, align 8, !tbaa
  ret i64 1
```

- `*a = 1` and `*b = 2.0` are the two stores, each with the fact of its type.
- An `int` and an `f64` are kept apart, so the store through `b` cannot have changed `*a`. The function returns the constant 1 and never loads.

```llvm excerpt=slices target=linux-x86_64 mode=release
define internal noundef i64 @may_meet(
b0:
  store i64 1, ptr %p0, align 8, !tbaa
  store i8 2, ptr %p1, align 1
  %v3 = load i64, ptr %p0, align 8, !tbaa
  ret i64 %v3
```

- The second store writes a byte, and a byte may meet any memory. That store carries no type fact.
- The function loads `*a` again after it.

```asm excerpt=slices target=linux-x86_64 mode=release
<keep_apart>:
movq $0x1, (%rdi)
movabsq $0x4000000000000000, %rax
movq %rax, (%rsi)
movl $0x1, %eax
retq
...
<may_meet>:
movq $0x1, (%rdi)
movb $0x2, (%rsi)
movq (%rdi), %rax
retq
```

`keep_apart` ends in `movl $0x1, %eax`, the constant. `may_meet` ends in `movq (%rdi), %rax`, the second load.

A dev build writes the same facts into its module and runs no optimizer. Every load of the source is a load of the code there.

Where it lives: `ir_type_access` of `src/antic/ir.c` gives each access its type. `src/antic/llvm_emit_facts.c` writes the `!tbaa` facts.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes of a `[]T` | 16 | 16 |
| Bytes of a `[N]T` | `N` times the size of `T`, 40 for `[5]int` | the same |
| `a[lo..hi]` | one address computation, one subtraction, two compares and two branches of the bounds check, no copy, no allocation | one address computation, one subtraction |
| `[]T { ptr: p, len: n }` | two stores | the same |
| `=` of an array, and an array as an argument | a copy of all its bytes | the same |
| `p as *U` | nothing | nothing |
| A load after a store of a type the rules keep apart | one load | none: the optimizer reuses the value it knows |
| Heap allocations | 0 | 0 |

A slice passes in two registers on five targets and as a pointer to a copy of its two words on windows-x86_64. An array of more than 16 bytes passes in memory, as a copy. On windows-x86_64 every array but one of 1, 2, 4 or 8 bytes does. On arm64 an array of three or four `f64` takes vector registers. A function that reads a large array takes a slice or a pointer and copies nothing.

### Pitfalls

For a Java programmer:

- An array is a value. `let b = a;` copies every element, and a change of `b` leaves `a`.
- A slice does not keep its elements alive. The checker refuses the `return` of a slice of a local array. A slice of memory of `alloc` is wrong after its `delete`, and nothing refuses that.
- A part of a slice shares the elements. Java's `Arrays.copyOfRange` copies them, and `s[lo..hi]` refers to the originals.

For a C programmer:

- A `[]byte` from a literal is no buffer. Its bytes stand in constant memory, so the compiler refuses `let b = b"abc"; b[0] = 88;`. Take memory with `alloc` for bytes that change. The compiler does not follow a literal into another function. A write there stops a dev build with a bad access, and a release build may lose it without a message.
- An array does not decay. A function that takes `[4]int` receives 32 bytes by value.
- A view as `*byte` may read anything, as `char *` may. A view as `*u32` of memory that holds an `f32` is safe where it stands and wrong once passed on.
- The length of a slice is trusted. `[]T { ptr: p, len: n }` with a wrong `n` passes every check that reads `len`.

For a C++ programmer:

- The aliasing rules are those of the language and not of C++. A signed and an unsigned integer of one width meet, every pointer type meets every other, and a view where it stands reaches any memory.
- A slice is a `std::span`. It has no capacity and cannot grow. `List<T>` of [chapter 16]({{% relref "16-collections" %}}) is the growing form.
- A dev build does not find a broken aliasing rule. The wrong result shows in a release build alone.

## Bounds checks

### In short

An index that is below zero or past the last element is a mistake of the program. A dev build stops there and names the index, the length and the line. A release build has no such check and reads or writes whatever memory stands at that place. So you find these mistakes with `anti run` and `anti test`, before you ship.

```anti
//! name: menu
import anti.io;

fn dish(dishes: []str, number: int) -> str
{
	if number < 1 || number > dishes.len {
		return "not on the menu";
	}
	return dishes[number - 1];
}

fn main() -> int
{
	let dishes = ["soup", "fish", "cake"];
	for number in [2, 3, 4] {
		io.println(f"{number}: {dish(dishes[0..dishes.len], number)}");
	}
	return 0;
}
```

```text output
2: fish
3: cake
4: not on the menu
```

A number that a person types or a file holds may be anything, so `dish` tests it with an `if`. That test is in every build. Without it a dev build would stop at the number 4 with `index out of bounds: index 3, length 3`.

Write a test for a number that comes from outside. Rely on the check for an index that your own code computes. A `for` over the elements needs neither.

Cost: one comparison and one jump per index in a dev build, and nothing in a release build. `for x in s` has no check in either.

### What you know

Java checks every array index and throws `ArrayIndexOutOfBoundsException`. C checks nothing, and an index past the end is undefined behaviour. C++ checks in `at()` and not in `operator[]`, so the check is a choice at every use.

### The feature

A dev build checks the index of an array, a slice and a `str` against the length. An index below zero or at or past the length ends the program with both numbers and the place.

```text
trap: index out of bounds: index 4, length 4 at main.anti:5:11
```

The `l[i]` of a `List` is a function of the library, so the message names a line of the library there. [Chapter 16]({{% relref "16-collections#list" %}}) shows how to find your own line.

A dev build checks the bounds of a part `a[lo..hi]` as well. `hi` lies between zero and the length, and `lo` between zero and `hi`. A part outside them ends the program with `slice end out of bounds: index 7, length 3`, or with `slice start out of bounds: index 2, length 1`, where the length is `hi`.

A release build drops the check, with every other check of dev mode. An index out of range then reads or writes whatever stands at that address.

The mode of the build decides. `antic --dev`, `anti build`, `anti run` and `anti test` have the check. `antic` without `--dev` has none, and neither has a command of `anti` with `--release` or a library for C. No other option changes it.

The checker refuses a constant index or bound below zero, and one past the end of a fixed array, in every mode. The same holds for a constant `str`. A constant part whose start lies after its end, as `s[2..1]`, is refused as well. Every other index is checked while the program runs.

`for x in s` walks from the first element to the last by the length of the slice and makes no check per element.

```anti
//! name: bounds
import anti.io;

export fn pick(p: *int, n: int, i: int) -> int
{
	let xs = []int { ptr: p, len: n };
	return xs[i];
}

export fn fixed(i: int) -> int
{
	let a: [4]int = [10, 20, 30, 40];
	return a[i];
}

export fn total(p: *int, n: int) -> int
{
	let xs = []int { ptr: p, len: n };
	let sum = 0;
	for i in 0..xs.len {
		sum += xs[i];
	}
	return sum;
}

fn letter(s: str, i: int) -> byte
{
	return s[i];
}

fn main() -> int
{
	let nums: [4]int = [1, 2, 3, 4];
	let name = "anti";
	io.println(f"pick {pick(&nums[0], 4, 3)}, fixed {fixed(2)}, total {total(&nums[0], 4)}, letter {letter(name, 0)}");
	return 0;
}
```

```text output
pick 4, fixed 30, total 10, letter 97
```

The checker refuses an index of another type.

```anti refused
//! error: expected `int`, found `str`
fn named(xs: []int) -> int
{
	return xs["first"];
}
```

### How antic builds it

The model is a test before the access. A dev build reads the length of the slice, the `str` or the array beside the index and compares the two. An index inside the length goes on to the load or the store. Any other index jumps to a call of the runtime that prints the message and ends the program, so the access never runs. A release build has neither the test nor the call: the access is the load or the store alone.

Lowering writes the check in every build. It is one unsigned comparison of the index with the length and a branch to a block that fails.

```ir excerpt=bounds target=linux-x86_64 mode=dev
    %6 = load i64 %5
    %7 = load ptr %3
    %8 = ult i8 %2, %6
    branch %8, b2, b1
b1:
    %9 = addr @bounds.0
    call void @anti_rt_check_failed(%9, 36, 0, %2, %6)
    unreachable
b2:
    %10 = mul i64 %2, size_of i64
    %11 = ptradd %7, %10
    %12 = load i64 %11 !type i64
    ret i64 %12
```

- `%6` is the length of the slice and `%7` its address. `%2` is the index `i`.
- `ult` is an unsigned less-than. A negative index is a large unsigned number, so the one comparison finds both ends.
- `b1` is the failure. `anti_rt_check_failed` takes the text that names the check and its place, its length of 36 bytes, the kind 0 for an index, and the two numbers.
- `b2` is the access: the index times the size of an `int`, added to the address, and the load.

The check of an array compares with the constant `N`. A `str` reads its length beside its pointer, as a slice does.

A release build runs a pass over the IR that replaces the branch into every failing block by a jump to the other arm. The comparison, the call and the text of the message then have no use and go.

```asm excerpt=bounds target=linux-x86_64 mode=dev
<pick>:
...
cmpq %rsi, %rdx
setb -0x1(%rbp)
jae 0x47 <pick+0x47>
```

```asm excerpt=bounds target=linux-x86_64 mode=release
<pick>:
movq (%rdi,%rdx,8), %rax
retq
```

The dev code compares the index in `%rdx` with the length in `%rsi` and jumps to the failure at `jae`, above or equal. The release code is the load alone and never reads `%rsi`. On arm64 the release code is `ldr x0, [x0, x2, lsl #3]`.

Where it lives: `lower_bounds_check` of `src/antic/lower_check.c` writes the check of an index, and `lower_slice_bounds_check` of the same file that of a part. `optimize_drop_failures` of `src/antic/optimize.c` removes it, and `back_end` of `src/antic/driver.c` decides by the mode. `anti_rt_check_failed` of `src/rt/check.c` prints the message.

### What it costs

| Access | Dev | Release |
|---|---|---|
| `s[i]` of a slice or a `str` | one load of the length, one compare, one branch | nothing |
| `a[i]` of an array | one compare with a constant, one branch | nothing |
| `s[i]` in `for i in 0..s.len` | the same as `s[i]` | nothing |
| `s[lo..hi]` of a slice, a `str` or an array | two compares, two branches | nothing |
| `for x in s` | nothing per element | nothing |

Each check adds the text of its message to the read-only data of a build that keeps it, 36 bytes for the check of `pick`. The check calls the runtime only when it fails. It allocates nothing and takes no lock.

A release build gives up the message. An index out of range is then a silent read or write of other memory.

The counts choose the form of an access.

- `for x in s` and `for x in &s` make no check in any mode, and are the form for a walk over every element.
- `s[i]` costs a compare and a branch in dev mode and nothing in release. It is the form for an index that the program computes.
- An index that comes from input takes an `if` of its own, since a release build does not check it.
- Memory of C is indexed through a slice `[]T { ptr: p, len: n }`, whose length the program gives. Its index has the same check.

### Pitfalls

For a Java programmer:

- A release build does not check. A program that relies on the check to stop a bad index is tested in dev mode, or tests the index itself.
- A failed check writes its line and calls `abort`. No `catch` receives it.

For a C programmer:

- The check reads the `len` of the slice. An index within `len` passes even when `len` is larger than the memory behind `ptr`.
- A pointer is never checked. A length that must be checked travels as a slice.

For a C++ programmer:

- `s[i]` is `at()` in a dev build and `operator[]` in a release build, by the mode and not by the spelling.
- No iterator is checked, since a walk makes no check. A collection that changes under a walk is found by the change check of [chapter 4]({{% relref "04-flow" %}}).

## `mem.Arena`

### In short

A `mem.Arena` holds copies that end together. A program that reads a file makes hundreds of small texts, such as names, and needs them all until it is done with the file. Copy them into one `Arena`, and no text needs a `delete`.

```anti
//! name: players
import anti.io;
import anti.mem;
import anti.text;

fn initials(texts: *mem.Arena, first: str, last: str) -> str
{
	let b = text.Builder { };
	b.add(f"{first[0..1]}. {last[0..1]}.");
	return texts.copy(b.text());
}

fn main() -> int
{
	let texts = mem.Arena { };
	let a = initials(&texts, "Ada", "Lovelace");
	let g = initials(&texts, "Grace", "Hopper");
	io.println(f"{a} and {g}");
	return 0;
}
```

```text output
A. L. and G. H.
```

Who ends the texts? `texts` does, at the end of `main`. A `text.Builder` collects the parts of a text. The builder `b` ends with each call of `initials`, so its text is copied first. The caller hands in the `Arena`, and thereby decides how long the texts live.

Use an `Arena` for many small copies with one end. Use `text.copy` for a text that ends on its own, and an `own` field for a text that belongs to one object.

Cost: a copy that fits takes no call of `malloc`. The `Arena` takes one block of 4096 bytes at a time and gives all of them back at its end.

### What you know

In C a parser copies each name with `strdup` and frees them one by one, or takes one large block and cuts the names from it. `mem.Arena` is the second form.

### The feature

A `mem.Arena` of `anti.mem` holds copies of texts and slices that live and go together. `mem.Arena { }` is an empty one.

| Form | What it gives |
|---|---|
| `texts.copy(s)` | a copy of the text `s`, with a NUL after it |
| `mem.slice(&texts, xs)` | a copy of the elements of the slice `xs` |

Every copy lives until the teardown of the `Arena`, at the end of its block or at `delete`. No copy goes back alone. An element is copied as a value, so a pointer or a text inside it still refers to what it did.

```anti
//! name: together
import anti.io;
import anti.mem;
import anti.text;

fn main() -> int
{
	let texts = mem.Arena { };
	let line = text.Builder { };
	let names: [3]str = [""; 3];
	for i in 0..3 {
		line.clear();
		line.add(f"player {i}");
		names[i] = texts.copy(line.text());
	}
	let scores = [10, 20, 30];
	let last = mem.slice(&texts, scores[1..3]);
	scores[2] = 0;
	for name in names {
		io.println(name);
	}
	io.println(f"{last[0]} {last[1]}");
	return 0;
}
```

```text output
player 0
player 1
player 2
20 30
```

`line.text()` is a view that the next `clear` ends, so each name is copied before the builder goes on. `last` keeps its two numbers when `scores` changes. The program writes no `delete`: the teardown of `texts` at the end of `main` gives the block back.

### How antic builds it

`Arena` is a class of `src/std/anti/mem.anti` and no part of the language. It keeps a list of blocks, and a copy takes the next free bytes of the newest one, at the alignment of its type. A generic copy of `mem.slice` stands in the program for each element type.

### What it costs

| Operation | Cost |
|---|---|
| a copy that fits the block | two remainders, two additions, a compare and the copy of the bytes |
| a copy that does not fit | one block of 4096 bytes from the C library, or a larger one for a larger copy |
| the teardown | one `delete` per block |

The end of a block that a copy did not fit stays unused. Many small copies cost less than as many calls of `text.copy`. One text that a program frees early belongs in `text.copy`.

### Pitfalls

- A copy ends with its `Arena`. A text that outlives it needs `text.copy`. antic refuses the `return` of a copy in a local `Arena`, and takes one in the `Arena` of the caller, also of a text the function built itself.
- An `Arena` that lives as long as the program and takes copies in a loop grows without end.
- antic refuses a slice as the argument of `mem.slice` when an element points into a local. The one exception is a slice of copies that lie in the same `Arena`.
- `delete` of a copy is an error, which `--memory-checks` reports.

## --memory-checks

### In short

A program that forgets a `delete`, deletes twice or reads memory after its end still compiles. `--memory-checks` builds the program so that it watches for these mistakes while it runs, stops and names the lines. `anti run` and `anti test` do that without being asked.

```anti
//! name: joined
import anti.io;

class Player
{
	pub name: str,
	pub points: int = 0,
}

fn join(name: str) -> *Player
{
	return alloc Player { name: name };
}

fn main() -> int
{
	let ann = join("ann");
	defer delete(ann);
	ann.points += 10;
	io.println(f"{ann.name} has {ann.points}");
	return 0;
}
```

```text output
ann has 10
```

The program is right, and `anti run` prints the line alone. Take out the line with `defer`, and `anti run` adds a report and ends with status 1. This is a part of it, from a project named `com.example.notes`:

```text
==56613==ERROR: LeakSanitizer: detected memory leaks

Direct leak of 32 byte(s) in 1 object(s) allocated from:
    #0 0x000104d4158c in wrap_malloc (libclang_rt.asan_osx_dynamic.dylib:arm64+0x5558c)
    #1 0x00010493091c in com.example.notes.join notes.anti:11
    #2 0x000104930a0c in com.example.notes.main notes.anti:16
```

Read a report from the top: what happened, and then the first line that names a file of yours. The line `#0` is the function that hands out memory, and you pass over it. Lines of the library, such as `text.anti:151`, may follow, and you pass over those too. Here the first line of yours is line 11, the `alloc` in `join`. The question to ask is who should have ended that player.

The checks see what a run does. A line that no run reaches is not checked, so tests make them more useful. They watch the heap, and an index past the end of a local array is found by the bounds check of a dev build.

Cost: one call before every read and write through a pointer. The checks make a program many times slower, so use them for tests and not for a release. A release build of `anti` has none.

### What you know

AddressSanitizer of clang and gcc instruments a C or C++ program. It reports a use after free, a double free and an access outside a block while the program runs. Valgrind finds them without a rebuild. Java needs neither, since its references cannot dangle and its arrays are checked.

### The feature

`--memory-checks` builds a program that reports memory errors while it runs. `anti run` and `anti test` build with the checks in dev mode, and `--no-memory-checks` turns them off there. `anti build` and `antic` add them with `--memory-checks`. A release build of `anti` has none, and `--release` with `--memory-checks` is refused with "a release build has no memory checks".

A checked program reports six kinds of error.

- A read or a write of heap memory after its `delete`.
- A second `delete` of one block.
- A `delete` of an address inside a block, such as a field of an object or a later part of a slice.
- A `delete` of memory outside the heap, such as a literal, a local or a module variable.
- A read or a write outside a heap block.
- At exit, the heap blocks that the leak checker of AddressSanitizer finds lost, each with the place that allocated it. The Windows runtime reports no leaks.

A report ends the program with status 1, whatever status the program gives. `anti run` and `anti test` put the report through the symbolizer of Anti, so each frame shows the function, the file and the line.

```anti
fn stale() -> int
{
	let p = alloc [4]int;
	p[0] = 7;
	delete(p);
	return p[0];
}
```

`stale` compiles, and the read in its last line is a use after free. Under `anti run` on macos-arm64 the report starts as follows. The addresses differ from run to run.

```text
==12421==ERROR: AddressSanitizer: heap-use-after-free on address 0x603000001c90 at pc 0x000104b88940 bp 0x00016b2767c0 sp 0x00016b2767a8
READ of size 8 at 0x603000001c90 thread T0
    #0 0x000104b8893c in main.stale main.anti:8
    #1 0x000104b8897c in main.main main.anti:13
```

The report goes on with the place of the `delete`, at line 7, and the place of the `alloc`, at line 5.

The checks cover memory of the heap. An access to a local or to a global carries no check. The option therefore does not find an index past the end of a local array, which the bounds check of dev mode finds. Nor does it find a read through a pointer to a local whose block has ended, which `escaping-local` refuses where one function shows it.

The runtime marks the blocks it allocates at start and keeps until exit, so the leak report holds the leaks of the program alone.

The option has three limits.

- windows-arm64 has no runtime of AddressSanitizer. antic refuses the option there with "`--memory-checks` is not available for windows-arm64".
- A build of antic without `--dev` links without LTO when it has the option. On macOS, `--lto` together with the option is refused.
- The runtime of AddressSanitizer for x86_64 runs under Rosetta. It does not run under `qemu-x86_64` or under the x64 emulation of Windows on ARM.

```anti
//! name: checked
import anti.io;

export fn read(p: *int, n: int, i: int) -> int
{
	let xs = []int { ptr: p, len: n };
	return xs[i];
}

export fn write(p: *int, n: int, i: int, v: int)
{
	let xs = []int { ptr: p, len: n };
	xs[i] = v;
}

export fn local(i: int) -> int
{
	let a: [4]int = [1, 2, 3, 4];
	return a[i & 3];
}

fn main() -> int
{
	let s = alloc [4]int;
	let p = &s[0];
	for i in 0..4 {
		write(p, 4, i, i * i);
	}
	io.println(f"read {read(p, 4, 3)}, local {local(2)}");
	delete(p);
	return 0;
}
```

```text output
read 9, local 3
```

### How antic builds it

The back end puts a call before every load and every store of the program: `__asan_loadN(address, bytes)` or `__asan_storeN(address, bytes)`. A copy of a whole value takes one call with all its bytes for each side. That holds for an argument and a result as well, such as a `str` or a struct that a call copies out of an object. The call is a function of the AddressSanitizer runtime. It looks the address up in its map of the heap and reports when the bytes are not allocated.

```llvm excerpt=checked target=linux-x86_64 mode=release option=memory-checks
define dso_local noundef i64 @read(
b0:
  %v2 = shl i64 %p2, 3
  %v5 = getelementptr i8, ptr %p0, i64 %v2
  tail call void @__asan_loadN(ptr %v5, i64 8)
  %v8 = load i64, ptr %v5, align 8
...
define dso_local void @write(
b0:
  %v2 = shl i64 %p2, 3
  %v5 = getelementptr i8, ptr %p0, i64 %v2
  tail call void @__asan_storeN(ptr %v5, i64 8)
  store i64 %p3, ptr %v5, align 8
```

- `%v5` is the address of `xs[i]`.
- The call passes that address and 8, the bytes of an `int`. It returns when the 8 bytes are valid and reports otherwise.
- The load or the store follows the call.

An access whose address is a slot of the frame or a global gets no call. The same holds for a struct or another aggregate that the function got as a parameter or as the result of a call. Each is a copy of the function's own, which no `delete` frees.

```llvm excerpt=checked target=linux-x86_64 mode=release option=memory-checks
define dso_local noundef i64 @local(
b0:
  %s1 = alloca [32 x i8], align 8
...
  %v17 = getelementptr i8, ptr %s1, i64 %v14
  %v19 = load i64, ptr %v17, align 8
```

`%s1` is the array in the frame. The load from it stands without a call before it.

The machine code of `read` shows what the call costs around the one load.

```asm excerpt=checked target=linux-x86_64 mode=release option=memory-checks
<read>:
pushq %rbp
movq %rsp, %rbp
pushq %r14
pushq %rbx
movq %rdx, %rbx
movq %rdi, %r14
leaq (%rdi,%rdx,8), %rdi
movl $0x8, %esi
callq 0x1b <read+0x1b>
movq (%r14,%rbx,8), %rax
popq %rbx
popq %r14
popq %rbp
retq
```

Without the option `read` is two instructions, the load and `retq`. With it, the function saves two registers to keep `p` and `i` across the call, computes the address, calls and then loads.

A call of `anti_rt_check_free` stands before each `free`. It reports an address that `alloc` did not give, such as that of a literal or of a later part of a slice.

The rest of the option is in the link and in the module that holds `main`.

- The program links the runtime of AddressSanitizer from the runtime archive, and `malloc` and `free` become those of that runtime.
- `anti_rt_object_checks.o` of the runtime archive stands before the library of the runtime. It holds the functions of the runtime that read an object, compiled with the checks. A read of a deleted object by `delete`, `type_name`, `to_text`, `json.write` or a format value is found there. `libanti_rt_checks.a` beside it holds the files that read a `str` or JSON, and the linker opens it for a program that needs one of them. `hash`, `text.parse_float`, `text.from_bytes` and `json.read` find a deleted value there. The first frame of such a report is then a function of the runtime, and the line of the program follows below it. PCRE2 carries no check, so the runtime checks the text, the template and the pattern of a search before PCRE2 reads them.
- A Linux program links dynamically against glibc 2.35, since the runtime of AddressSanitizer is built against glibc. Without the option it links statically against musl.
- The module that holds `main` defines `__asan_default_options`, which turns the leak check on and makes the report of an access or of a `free` exit with status 1.
- The object of that module names `anti_rt_leaks_start` of the runtime as a constructor. It registers the leak check with `atexit` of C before `main`, so the check runs after every function that the program registers. After a report the runtime writes out the standard output and the standard error and ends the process with status 1, whatever status the program gave. What other open streams of C still hold is lost then, and exit functions registered before the check do not run.
- The same module defines `anti_rt_memory_kept`, which the runtime calls for each block it keeps. It hands the block to `__lsan_ignore_object`. It also defines `anti_rt_leaks_found`, through which the check at exit calls `__lsan_do_recoverable_leak_check`.
- The build writes the lines of `-g`, so a report names files and lines.

A Windows program gets the checks of each access and each `delete`. It gets no part of the leak check, since the AddressSanitizer runtime of Windows has none.

Where it lives: `memcheck_declare` and the pass over each function in `src/antic/memcheck.c`, with the design in `src/antic/memcheck.h`. The leak check at exit is `src/rt/leaks.c`. `lto_mode` of `src/antic/driver.c` and the link in `src/antic/driver_link.c`.

### What it costs

| Cost | Without the option | With `--memory-checks` |
|---|---|---|
| A load or a store through a pointer | one instruction | one call of `__asan_loadN` or `__asan_storeN` before it |
| A `str`, a slice, a struct or another aggregate behind a pointer, as an argument or a result | a copy | one call of `__asan_loadN` for the whole value before it |
| The same from a local, a parameter or the result of a call | a copy | none |
| A load or a store of a local or a global | one instruction | the same |
| `alloc` and `delete` | the C library | those of the AddressSanitizer runtime, and one call of `anti_rt_check_free` per `delete` |
| The link of a release build | full LTO of the program and the runtime | no LTO, unless `--lto` asks for it. A macOS target refuses `--lto` with the option |
| Checks of dev mode | by the mode | by the mode, unchanged |

The check is a call and never an inline test. A loop over a slice therefore makes one call per element.

The checks make a program many times slower. Use them for tests and not for a release.

The checks are a tool for a run of a program under development and not for a program that ships. They are on in `anti run` and `anti test` in dev mode alone, and every other build has them when the option is given.

### Pitfalls

For a Java programmer:

- The option reports an error when the program reaches it. Code that a run does not execute is not checked.
- A leak is reported at exit and not where the last pointer to the block was dropped. The report names the place of the `alloc`.

For a C programmer:

- An access outside a local array or a global is not found, and neither is a read through a stale pointer into a frame. The checks cover the heap.
- A checked program is far slower than a plain one. A long test under the option needs a smaller input.
- The option replaces `malloc`. A program for Linux then runs on the allocator of AddressSanitizer and not on mimalloc, and links against glibc and not against musl.

For a C++ programmer:

- A `push` inside `for p in list.refs()` may free the room that `p` points into. A dev build stops the loop with the change check, and a release build with the option reports a use after free.
- No report comes from a Windows build about leaks, and windows-arm64 cannot build with the option at all.
- A release build with the option is not the release build that ships: it has no LTO, and it carries the lines of `-g`.
