---
title: "Memory"
description: "Pointers, slices and views, when two pointers may lead to the same memory, bounds checks, many copies in one Arena, and finding memory mistakes with --memory-checks."
summary: "How a program refers to values in memory: pointers, slices and views. How a dev build checks an index, how a `mem.Arena` stores many copies, and how `--memory-checks` finds memory mistakes. Each part shows how antic builds the feature and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 120
tags: [compilers, programming-languages]
keywords: [pointers, slices, views, aliasing, bounds checks, AddressSanitizer, memory checks]
---

Every value of a program is stored somewhere in memory. Often one part of a program must tell another part where a value is. For example, a function needs this to change a variable of its caller. This chapter explains how you do that.

A pointer is the address of one value. A slice is the address of a row of values, together with the number of values. The chapter also explains the `mem.Arena`, which stores many copies that you can free all at once. The last subjects are the two ways to find a wrong address: bounds checks and `--memory-checks`.

Each section starts with a part called "In short". It explains what the feature is for, shows a small program and tells you the cost. If you are learning the language, first read these five parts. The other parts of a section contain all the rules, how the compiler implements the feature and its exact cost.

| You want to | Section |
|---|---|
| change a value of the caller, or use one value in more places | [Pointers](#pointers) |
| pass a row of values to a function, or a part of a row | [Slices and views](#slices-and-views) |
| know what happens when an index is too large | [Bounds checks](#bounds-checks) |
| make many copies and free them together | [`mem.Arena`](#memarena) |
| find memory that you forgot to free, or used after it was freed | [--memory-checks](#--memory-checks) |

[Chapter 3]({{% relref "03-values#pointers-arrays-and-slices-in-short" %}}) contains a short introduction to pointers, arrays and slices. This chapter goes further.

A program has three kinds of memory.

- **The frame**: the memory that a function uses for its local variables while it runs. A local exists until the end of its block. The frames of all running functions together are called the stack.
- **The heap**: memory that you reserve with `alloc`. It stays reserved until you call `delete`.
- **Memory of the program itself**: here you find literals such as `"ann"` and the variables of a module. They exist for as long as the program runs.

[Chapter 11]({{% relref "11-ownership" %}}) explains who must free the memory. This chapter explains how you use what is in it. [Chapter 25]({{% relref "25-memory-model" %}}) gives the complete picture of the memory of a program, and [chapter 26]({{% relref "26-choosing-memory" %}}) helps you choose where to store something.

Four rules are true everywhere in this chapter.

- `alloc` calls the C function `malloc`, and `delete` calls `free`.
- A pointer or a slice is only an address. When it disappears, the thing it leads to is not freed.
- A dev build checks every index of an array, a slice and a `str` against the length. A release build does not.
- If you use a constant as the index of an array with a fixed length, the compiler checks it. A constant that is negative or too large is a compiler error in every build.

## Pointers

### In short

A pointer tells you where a value is in memory. You need one when a function must change something that belongs to its caller. You also use one when a value is so large that you do not want to copy it.

- `&x` returns the address of `x`. If `x` has the type `T`, the address has the type `*T`.
- `*p` is the value at the address `p`. You can read it and you can assign to it.
- A `*T` always leads to a value. If there may be no value, use the type `?*T`, which can also be `none`.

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

`move` receives the addresses of the two accounts, so it changes the accounts of `main` itself. With a parameter `from: Account`, it would receive a copy. It would change that copy, and `main` would not see any of it. `add_one` does the same with a number: `*n += 1` adds 1 to the variable `done` of `main`.

To read a field through a pointer, write `from.cents`. You do not need a `*` there.

A pointer is an address and nothing else. This has three consequences.

- A pointer does not keep the value alive. You have to make sure yourself that the value still exists.
- You cannot calculate with a pointer. `p + 1` does not compile.
- A pointer has no index. `p[1]` does not compile either. Use a slice for a row of values.

Cost: a pointer is 8 bytes, so passing it to a function copies 8 bytes. Using the value behind it is one read or write of memory. `alloc` calls `malloc` once, and `delete` calls `free` once.

### Compared with Java, C and C++

In C you can calculate with pointers. You can write `p + 1` and `p - q`, and you can convert a pointer to an integer and back. C++ can do all of that too, and it also has references. A Java reference is an address with which you cannot do any of this. The garbage collector of Java may even move the object to another address.

### All the rules

`*T` is a pointer to a `T`. `?*T` is a pointer that can also be `none`, as [chapter 7]({{% relref "07-optionals" %}}) explains. This table lists what you can write to create and use a pointer.

| You write | What you get |
|---|---|
| `&x` | the address of a local, of a field with `&s.f`, or of an element with `&a[i]` |
| `*p` | the value that `p` points to. You can read it or assign to it |
| `p.f` | the field `f` of the value that `p` points to. You do not write a `*` |
| `alloc T { }` | a new `T` on the heap with the fields of the literal, as a `*T` |
| `alloc [n]T` | `n` values of `T` on the heap, each with the default value of `T`, as a `[]T` |
| `delete(p)` | destroys what `p` points to and frees the memory that came from `alloc` |
| `p as *U` | the same address as a pointer to another type. This is called a view, and the next section explains it |
| `p == q` | whether two pointers of the same type lead to the same place. For pointers to a class it tells you whether they lead to the same object, as [chapter 9]({{% relref "09-classes" %}}) explains |

**The count of `alloc [n]T`.** `alloc` never returns `none`. If there is no memory left, the program stops with a message. The count `n` is an `int` that your program can calculate.

- The count can be 0. You then get a slice of length 0.
- A negative constant, as in `alloc [-1]int`, is a compiler error.
- If the program calculates a negative count at run time, a dev build stops at that point, because it checks the count.
- A release build does not have that check. For a negative count, it stops with the message that memory has run out. The same happens if the size in bytes does not fit in 64 bits.

**The contents.** Every element of `alloc [n]T` starts with the default value of `T`. That is zero, `false`, `""`, `none` or an empty slice. For a struct or a class, each field gets its own default. So you never read memory with random contents.

Some types have no default. A `*T` has none, and neither does a struct or a class with a field for which you wrote no default. `alloc [n]T` then gives a compiler error. For a struct, use `alloc [n]?T` instead. For a class or a pointer, use `alloc [n]?*T`. All `n` elements then start as `none`.

**The alignment.** Many types must be stored at an address that is a multiple of a certain number, such as 8. This is called the alignment of the type. The memory of `alloc [n]T` always has the right alignment for `T`. The runtime function `anti_rt_alloc_aligned` takes care of that.

- `malloc` returns addresses that are a multiple of 16, which is enough for most types.
- With `align(N)` you can give a type a larger alignment. For such a type the runtime asks the system for memory with that alignment. The `free` of C can free that memory too.
- On Windows such memory is aligned to 16 only. The C library there has no memory with a larger alignment that `free` can free.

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

**What you cannot do.** You cannot calculate with a pointer, so `p + 1` and `q - p` are compiler errors. You cannot convert a pointer to an integer or back, and you cannot compare two pointers with `<`. A pointer has no index either. Suppose that you have a pointer `p` to the first of `n` values. Make a slice of them with `[]T { ptr: p, len: n }`, and use an index on that slice.

**What `delete` accepts.** `delete` frees memory that came from `alloc`. You can give it a `*T`, a `[]T`, a `str` or a pointer to an interface.

- `delete` of `none` does nothing. The same is true for `[]T { ptr: none, len: 0 }`, which is the default value of a slice.
- `alloc [0]T` does reserve a small block, so it needs a `delete` like every other `alloc`.
- Before `delete` frees an object, it runs the teardown of the object. [Chapter 11]({{% relref "11-ownership" %}}) explains the teardown.
- For a slice of objects from `alloc [n]T`, it runs the teardown of every element, from the last to the first.

**Pointers that are no longer valid.** A pointer to a local must not be used after the local has disappeared. The check `escaping-local` finds this. It gives a compiler error if you return the address of a local, or if you store it somewhere that exists longer than the local. [References to locals and uses after the end]({{% relref "11-ownership#pointers-to-something-that-no-longer-exists" %}}) describes this check. The compiler does not check whether you use a pointer after its `delete`. That program compiles, but it is wrong. `--memory-checks` finds the mistake at run time.

```anti refused
//! error: `&x` refers to the local `x`, which ends at line
fn address(n: int) -> *int
{
	let x = n;
	return &x;
}
```

The next program uses pointers to a local, to a field, to an element and to the heap.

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

- `bump(p)` adds 1 to `n`, and `bump(&corner.y)` adds 1 to a field of a local struct.
- `third` is the address of an element, so `*third = 30` changes `nums`.
- `h` is on the heap. `y_of(h)` returns the address of its field `y`, and `main` stores 7 there.
- `raw` has four elements that start as 0. The program only sets the last one, so the first is still 0 in the output.
- `last == &raw[3]` is true, because both are the address of the same element.
- The second line shows that all pointers are 8 bytes, also a `?*int`.

The following examples all give a compiler error. The comment at the top of each one contains the message. The first three try to calculate with a pointer, to convert it to a number, and to compare two pointers with `<`.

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

You cannot use `==` to compare pointers to two unrelated types, such as an `int` and an `f64`.

```anti refused
//! error: the operands of `==` have the types `*int` and `*f64`
fn same(p: *int, q: *f64) -> bool
{
	return p == q;
}
```

You can only take the address of something that has a place in memory. A number in the source code and a constant do not have one.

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

`*` only works on a pointer. And you cannot use a `*int` where the program needs a `*f64`.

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

A `*int` has no default value, so `alloc` cannot fill the elements.

```anti refused
//! error: `*int` has no default, write `alloc [n]?*int`
fn pointers(n: int) -> []*int
{
	return alloc [n]*int;
}
```

`delete` only accepts a pointer, a slice or a `str`, and the memory must come from `alloc`.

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

### How the compiler implements it

antic turns your program into LLVM IR, the input language of the LLVM compiler library. LLVM then produces the machine code. In LLVM IR, both a `*T` and a `?*T` have the type `ptr`.

`alloc T { }` becomes a call of `malloc` with the size of `T`, a check of the result, and instructions that store the fields of the literal. If `align(N)` gives the type an alignment above 16, the code calls `anti_rt_alloc_aligned` instead, as `alloc [n]T` does below.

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

This is the function `make` of the example. `%p0` is its parameter `x`.

- `malloc(i64 16)` asks for 16 bytes, the size of a `Point`. antic calls the `malloc` of the C library directly.
- `icmp eq` compares the result with null, and `br` jumps to `b1` or `b2`. `malloc` returns null if there is no memory left. In that case `b1` calls `anti_rt_out_of_memory`, which prints the size and stops the program.
- `b2` runs if there is memory. It stores `x` at the start of the block and `y` 8 bytes further. Then it returns the address.
- In the first line, `nonnull` says that the result is never null. The type `*Point` guarantees this, so callers do not have to check it.

`alloc [n]T` calls a function of the runtime. It passes the count, the size of an element, the alignment, and whether the memory must be filled with zeros. The code does not check the result.

```llvm excerpt=ptrs target=linux-x86_64 mode=release
define internal noundef i64 @first(i64 noundef returned %p0)
b0:
  %v1.i = tail call ptr @anti_rt_alloc_aligned(i64 %p0, i64 8, i64 16, i64 1)
  tail call void @free(ptr %v1.i)
  ret i64 %p0
```

- `i64 8` is the size of an `int`. `i64 16` is the alignment that `malloc` gives. For a type with an alignment above 16 through `align(N)`, the code passes `N`. On macOS and Linux the runtime then reserves the memory with `posix_memalign`. Windows has no aligned memory that `free` can free. So there the runtime uses the memory of `malloc`, which is aligned to 16 only.
- The last argument, 1, asks for memory filled with zeros. This is used for every default value that consists of zero bytes. The runtime then calls `calloc`, or fills the aligned memory with zeros using `memset`. For any other default, a loop after the call writes the value into each element.
- The runtime multiplies the count by the size. It stops the program with `anti_rt_out_of_memory` in three cases: the count is negative, the result does not fit in 64 bits, or there is no memory left.
- `delete(s)` is a call of `free`, because an `int` needs no teardown. You do not see the lines `s[0] = n` and `let v = s[0]` any more. LLVM knows that `v` is equal to `n`, so it removed the write and the read.

Three other functions of the example become one instruction each, plus a `retq` that returns to the caller where one is needed. This is the machine code. `%rdi` is the register with the first parameter, and `%rax` is the register for the result.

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

- `drop` jumps to `free`, because a `Point` has no teardown. The tool that prints the machine code does not show the name of the function it jumps to.
- `y_of` is `&p.y`. It adds 8 to the address in `%rdi`, because `y` is 8 bytes after the start of the point.
- `at` is `*p`. It reads the value at the address with one load, also in a dev build. On arm64 this instruction is `ldr x0, [x0]`.

A dev build adds nothing to `*p`, to `alloc T { }` or to `delete`. For `alloc [n]T` it adds the check of the count.

In the source of the compiler: the cases `EXPR_ALLOC` and `EXPR_DELETE` of `lower_expr` in `src/antic/lower_expr.c`, and `lower_new_memory` of `src/antic/lower.c`. The runtime functions `anti_rt_out_of_memory` and `anti_rt_alloc_aligned` are in `src/rt/mem.c`.

### What it costs

| What | Dev | Release |
|---|---|---|
| Size of a `*T` and of a `?*T` | 8 bytes | 8 bytes |
| `&x`, `&s.f`, `&a[i]` | calculating one address | the same |
| `*p` and `p.f` | one load or store | the same |
| `alloc T { }` | one `malloc`, one compare, one branch, one store for each field. For an alignment above 16, one call of `anti_rt_alloc_aligned` instead of `malloc` | the same |
| `alloc [n]T` | one check of the count, one call of the runtime, one multiplication, one `malloc` or `calloc`. For an alignment above 16, `posix_memalign` on macOS and Linux. A loop that stores the default, if the default is not zero | the same without the check |
| `delete(p)` if there is no teardown | one `free` | the same |
| Checks that the compiler adds | one for each `alloc [n]T` | none |
| Atomic operations and locks | 0 | 0 |

Which `malloc` your program uses depends on the target. On Linux, a program normally contains the C library musl. Its `malloc` and `free` come from another library, mimalloc. A program for macOS or Windows uses the allocator of the C library of that system. The same is true for a Linux program that uses glibc.

The numbers in the table help you choose where to store a value.

- Use a local if you need the value in one block only. It is stored in the frame and costs no call. The check `escaping-local` makes sure that no pointer to it is used after the block.
- Use `alloc T { }` for a value that must exist after the function has returned. It costs one `malloc` and one `free`.
- Use `alloc [n]T` for a row of values if you only know the count at run time. It costs one extra call of the runtime.
- Use a `[]T` to pass a row of values, and a `*T` to pass one value. A `*T` is 8 bytes, and a `[]T` is 16 bytes. In return, a dev build checks every index of the slice.

### What to watch out for

If you know Java:

- A pointer does not keep its object alive, so it can lead to something that no longer exists. A pointer to a local is wrong after the function has returned. A pointer to the heap is wrong after the `delete`.
- `alloc [n]T` does what `new T[n]` does in Java, and fills each element with the default value of `T`. Java uses `null` for objects. Anti gives a compiler error if the type has no default value.
- `p == q` compares two addresses, as `==` does for two references in Java.

If you know C:

- `p + 1` and `p[1]` do not compile. Make a slice of the memory with `[]T { ptr: p, len: n }`, and use an index on the slice.
- You cannot convert a pointer to an integer. So you cannot use the lowest bits of an address to store something extra.
- `alloc` never returns `none`, so you do not have to check its result.
- You use `p.f` to read a field through a pointer. There is no `->`.

If you know C++:

- You use the same `delete` for an object and for a slice. There is no `delete[]`, because the slice contains its length.
- A `*T` is not a reference. You can assign another address to it, and copying it copies the address.

## Slices and views

### In short

An array and a slice are both a row of values, but they are different things.

- An array, such as `[4]int`, contains the four values itself. The length is a part of the type.
- A slice, such as `[]int`, contains only two numbers: the address of the first value and the number of values. The values themselves are somewhere else, for example in an array.

A function with a slice as its parameter works for a row of any length. You can also make a slice of a part of a row. `a[1..3]` contains the elements 1 and 2 of `a`. Element 3 is not included. The slice does not copy the elements, so it uses the same memory as `a`.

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

`week[5..7]` is a slice of the last two days. It contains no copy of the temperatures. `correct` lowers the two values by 2.0 through this slice, so `week` itself changes. That is why Sunday is 19 and no longer 21.

The two loops are different. In `average`, `for v in values` gives you a copy of each element. In `correct`, `for v in &values` gives you the address of each element, so you can change the element with `*v += by`.

Be careful with `let b = a;`. For an array it copies all elements. In Java and Python you would get a second name for the same array. For a slice it copies only the address and the length, so both slices use the same elements.

- Use an array for a small number of values, if that number never changes.
- Use a slice for a parameter.
- Use a `List` for a row that grows. [Chapter 16]({{% relref "16-collections" %}}) describes it.

This section also explains views. A view, written `p as *U`, reads the bytes of a value as if they had another type. You need it when you read a file format or talk to a device. Most programs never use a view.

Cost: a slice is 16 bytes, no matter how many elements there are. Making a slice of a part copies no elements. If you pass an array itself to a function, the whole array is copied.

### Compared with Java, C and C++

In Java, an array is an object that knows its length, and every index is checked. In C, an array becomes a pointer when you pass it to a function. The length is then lost, so you normally pass it as an extra parameter. C++ has `std::span<T>` for a pointer with a length, and `std::array<T, N>` for a fixed number of values. C and C++ also have the strict aliasing rule. For most types it forbids you to read a value through a pointer to another type.

### All the rules

`[N]T` is an array. It contains `N` values of type `T`, and `N` is a constant of at least 1. An array is a value, so it is copied as a whole. `=` copies all elements, a parameter of type `[N]T` receives a copy, and a struct with an array contains all its elements. `a.len` is the constant `N`.

`[]T` is a slice. It contains the address of the first element and the length. A slice does not own the elements. They are stored somewhere else: in an array, in memory from `alloc` or in a collection.

| You write | What you get |
|---|---|
| `[1, 2, 3]` | an array of type `[3]T` with these values |
| `[v; N]` | an array with `N` copies of `v`. If `v` is an object literal `T { }`, each element is created separately at its place in the array |
| `a[lo..hi]` | a slice of the array or slice `a`. It starts at element `lo` and ends before element `hi` |
| `[]T { ptr: p, len: n }` | a slice made of a pointer and a length |
| `s.ptr` and `s.len` | the two parts of a slice. `s.ptr` is a `?*T` |
| `s[i]` | the element `i`. You can read it or assign to it |
| `for x in s` | a copy of each element |
| `for x in &s` | a pointer to each element |
| `for i, x in s` | the index and a copy of each element |

If you make a slice of a part of another slice, both use the same elements. This is called **aliasing**: the same memory has more than one name. If you change an element through one slice, you see the change through the other. None of the lines in the table copies the elements of a slice.

To make a slice of a whole array, you have to write `a[0..a.len]`. An array is not converted automatically. A slice can never be converted to an array.

There are three more limits. You must always write both `lo` and `hi`. You cannot compare two slices with `==`. You cannot assign to the length of a slice.

**Text.** A `str` also consists of an address and a length, but no program can change its bytes. `s[lo..hi]` of a `str` is a `str` again. Two functions of `anti.text` convert between text and bytes without making a copy. `text.to_bytes(s)` returns a text as a `[]byte`. `text.from_bytes(b)` returns bytes as a text. `from_bytes` can fail, because a text must be valid UTF-8, the encoding of all text in Anti, and not all bytes are. So you must call it with `try` or `catch`.

**Who frees the elements.** The type of a slice or a text does not tell you who must free its memory. It depends on where the slice or the text came from:

| It came from | Where the memory is | How it is freed |
|---|---|---|
| a literal, `"..."` or `b"..."` | constant memory of the program. No program is allowed to write there | never |
| `s[lo..hi]`, `text.trim`, `text.to_bytes` | in the value from which the part was taken | together with that value |
| `alloc [n]T`, `text.format`, `text.copy`, `text.join`, `text.lower`, `text.upper`, `text.to_c`, `io.read_line`, `io.read_all`, `fs.read_file`, `os.program_dir`, `os.user_config_dir`, `os.user_data_dir`, `os.user_cache_dir` | on the heap | with `delete` |
| `fs.list` | on the heap, both the slice and each name | `delete` each name, then `delete` the slice |
| `text.split`, `split` of a pattern | the slice is on the heap. The parts are in the text that was split | `delete` the slice. The text is freed separately |
| `copy` of a `mem.Arena`, `mem.slice` | in a block of the `Arena` | together with the `Arena` |

If you `delete` a literal and the compiler sees it, you get a compiler error. If you `delete` only a part of a slice or a text, that is a mistake too, but the compiler does not see it. `--memory-checks` reports it if the part starts after the first element. A part that starts at index 0 has the same address as the whole block. So its `delete` frees the whole block, and nothing reports it.

```anti refused
//! error: `delete` takes memory from `alloc`
fn end()
{
	let s = "abc";
	delete(s);
}
```

**Views.** A **view** is written `p as *U`. It is the address `p`, but used as a pointer to another type. The bytes in memory do not change, and nothing is converted. You only read the same bytes in another way. The example reads the four bytes of an `f32` as a `u32`.

```anti
let one: f32 = 1.0;
let bits = *(&one as *u32);
```

Both types must be plain data. Plain data is every type that does not contain an object or a pointer to an interface. For the other types a view is a compiler error. They contain a pointer to a table that the compiler manages, and your program must not change it.

**Which pointers may lead to the same memory.** With a view, two pointers of different types can lead to the same memory. LLVM must know when that is possible. To make the program faster, its optimizer moves reads and writes to another place or removes them. For example, it does not read a value again if nothing has changed it since the last read. For this it must know which writes can change that value.

The rules below decide this. You can only break them with a view, with a union or with memory from C code. If you use none of these, you can skip the list.

This is a mistake with the function `keep_apart` of the next program. It has two parameters, `a: *int` and `b: *f64`. It writes to `*a`, then to `*b`, and then returns `*a`. The call `keep_apart(&n, &n as *f64)` compiles, but both pointers lead to `n`. So the second write changes `*a`, and the compiler assumes that it does not. In a release build the function then returns the old value 1.

If your program breaks one of these rules, the program is wrong, and a release build can produce any result. No build reports the mistake.

- Two accesses with the same type may use the same memory. An access is a read or a write. This is also true for a signed and an unsigned integer of the same size.
- An access as `u8` or `i8` may use any memory. So with a view as `*byte` you can read and write the bytes of any plain data.
- All pointers count as one type for these rules. This includes a `str` and the `ptr` of a slice.
- An enum counts as the integer in which it is stored, and a `char` counts as a `u32`.
- A struct, a class, a tuple and a `?T` may use the same memory as each of their parts. An array may use the same memory as its elements.
- If you read a field through its union, as in `u.f`, it may use the same memory as every other field of that union. If you have a pointer to one field, `&u.f`, you can only use it to read what was last written as that same field.
- For two different structs, the optimizer assumes that they do not use the same memory, unless one contains the other. This is so even if both have a field of type `int`. It assumes the same for an `int` and an `f64`.
- If you use a view directly in the function where you create it, it can reach any memory. You can also store it in a local first, or continue to a field or an element from it. The example `*(&one as *u32)` above uses the view directly.
- If you pass a view to a function, return it or store it in a field, it is an ordinary pointer of its new type. All the rules above then apply to it. This is why the call of `keep_apart` above is wrong.
- Memory from `alloc` has no type yet for the optimizer. It gets one when you store a value in it.

A class pointer can also be converted with `as` to a pointer to its base class, or to an interface of the class. That is not a view. You get the same object, and no check is needed. For the other direction, from the base class to the derived class, use `as?`. This conversion is checked at run time, as [chapter 9]({{% relref "09-classes" %}}) explains.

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

- `copy` is a second array. So when `copy[0]` becomes 100, `nums[0]` is still 1.
- `all` is a slice of `nums`, and `mid` is a part of `all`. Both use the elements of `nums`. So writing 20 to `mid[0]` changes `nums[1]`, and `double_all(mid)` doubles `nums[1]`, `nums[2]` and `nums[3]`.
- `bits` shows how the number 1.0 is stored in an `f32`.
- `word` reads the four bytes 1, 2, 3 and 4 of the pixel as one `u32`. The result is `4030201` in hexadecimal. The first byte is the lowest part of the number, because all targets of Anti store numbers in that order. This order is called little-endian.

The following examples all give a compiler error. In the first one, the array literal has three values and the type asks for four.

```anti refused
//! error: expected `[4]int`, found `[3]int`
fn short() -> int
{
	let a: [4]int = [1, 2, 3];
	return a[0];
}
```

An array is not a slice, and a slice is not an array.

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

You cannot change the length of a slice, and you cannot compare two slices with `==`.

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

In `for x in xs`, `x` is a copy of the element. Changing the copy would have no effect, so the compiler tells you to use `&xs`.

```anti refused
//! error: `x` is a copy, write `for x in &xs`
fn raise(xs: []int)
{
	for x in xs {
		x += 1;
	}
}
```

An empty slice may have no address. That is why `xs.ptr` can be `none`, and why it is not a `*int`.

```anti refused
//! error: `xs.ptr` may be `none`, check it or use `?*T`
fn first(xs: []int) -> *int
{
	return xs.ptr;
}
```

You cannot view a slice as a slice of another type.

```anti refused
//! error: cannot convert `[]int` to `[]byte`
fn raw(xs: []int) -> []byte
{
	return xs as []byte;
}
```

The length of an array must be a constant of at least 1.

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

### How the compiler implements it

A slice is always two numbers of 8 bytes each. When you pass a slice to a function on linux-x86_64 or macos-x86_64, it is passed in two registers.

```llvm excerpt=slices target=linux-x86_64 mode=dev
define hidden void @slices.double_all(i64 %p0.0, i64 %p0.1) #0 {
```

`%p0.0` is the address and `%p0.1` is the length. The three arm64 targets pass the two numbers together as one `[2 x i64]`, which also takes two registers. On windows-x86_64, the caller makes a copy of the two numbers in its frame and passes a pointer to that copy.

An array consists of its elements and nothing else. It has no header with extra information. It is stored in the frame, or inside the value that contains it.

To make a slice of a part, the program calculates one address and does one subtraction. A dev build checks the bounds first, as [Bounds checks]({{% relref "12-memory#bounds-checks" %}}) shows. In the release build of `inner`, only a small calculation is left:

```llvm excerpt=slices target=linux-x86_64 mode=release
  %v3 = add i64 %p1, -2
  ret i64 %v3
```

`xs[1..n - 1]` has the length `(n - 1) - 1`, which is `n - 2`. The optimizer calculated that when it built the program. The function reads no memory and copies nothing, because it only returns the length.

A view that you use directly is an ordinary read with another type.

```llvm excerpt=slices target=linux-x86_64 mode=release
define internal noundef i32 @bits(
b0:
  %v1 = load i32, ptr %p0, align 4
  ret i32 %v1
```

The parameter is a `*f32`, but the `load` reads an `i32` from that address. There is no instruction that converts anything.

antic also tells LLVM about the rules for pointers that may lead to the same memory. It adds the type of the value to each load and store. In the LLVM IR you see this as `!tbaa` at the end of the line. The name stands for type-based alias analysis.

```llvm excerpt=slices target=linux-x86_64 mode=release
define internal noundef i64 @keep_apart(
b0:
  store i64 1, ptr %p0, align 8, !tbaa
  store double 2.000000e+00, ptr %p1, align 8, !tbaa
  ret i64 1
```

- The two `store` lines are `*a = 1` and `*b = 2.0`. Each one has a `!tbaa` with its type.
- The optimizer assumes that an `int` and an `f64` do not use the same memory. So for the optimizer, writing to `*b` cannot have changed `*a`. The function returns the constant 1 and does not read `*a` again.

In the next function, the second pointer is a `*byte`.

```llvm excerpt=slices target=linux-x86_64 mode=release
define internal noundef i64 @may_meet(
b0:
  store i64 1, ptr %p0, align 8, !tbaa
  store i8 2, ptr %p1, align 1
  %v3 = load i64, ptr %p0, align 8, !tbaa
  ret i64 %v3
```

- The second `store` writes a byte. A byte may use any memory, so this line has no `!tbaa`.
- This write may have changed `*a`. That is why the function has to read `*a` again with a `load`.

You see the same difference in the machine code.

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

`keep_apart` ends with `movl $0x1, %eax`, which puts the constant 1 into the result. `may_meet` ends with `movq (%rdi), %rax`, which reads the value from memory again.

A dev build does not run the optimizer, but its LLVM IR contains the same information. The last step of LLVM, which writes the machine code, uses it too. On macos-arm64 the dev build of `keep_apart` therefore also returns the constant 1. On linux-x86_64 the dev build reads `*a` again.

In the source of the compiler: `ir_type_access` of `src/antic/ir.c` gives each access its type. `src/antic/llvm_emit_facts.c` writes the `!tbaa`.

### What it costs

| What | Dev | Release |
|---|---|---|
| Size of a `[]T` | 16 bytes | 16 bytes |
| Size of a `[N]T` | `N` times the size of `T`, so 40 bytes for a `[5]int` | the same |
| `a[lo..hi]` | calculating one address, one subtraction, and two compares and two branches for the bounds check. No copy and no allocation | calculating one address, one subtraction |
| `[]T { ptr: p, len: n }` | two stores | the same |
| `=` of an array, and an array as an argument | a copy of all its bytes | the same |
| `p as *U` | nothing | nothing |
| Reading a value again after a write with a type that cannot use the same memory | one load, or none on some targets | none, because the optimizer uses the value it already knows |
| Heap allocations | 0 | 0 |

On five of the six targets, a slice is passed in two registers. On windows-x86_64 it is passed as a pointer to a copy of its two numbers.

An array of more than 16 bytes is passed in memory, as a copy. On windows-x86_64 this is true for every array, except one of 1, 2, 4 or 8 bytes. On arm64, an array of three or four `f64` is passed in vector registers, the registers for floating point numbers.

If a function reads a large array, give it a slice or a pointer as its parameter. Then nothing is copied.

### What to watch out for

If you know Java:

- An array is a value. `let b = a;` copies every element, and a change to `b` does not change `a`.
- A slice does not keep its elements alive. If you return a slice of a local array, you get a compiler error. If you use a slice after its memory was deleted, you get no error, although it is a mistake.
- A part of a slice uses the same elements as the slice. `Arrays.copyOfRange` in Java makes a copy, and `s[lo..hi]` does not.

If you know C:

- You cannot use a `[]byte` from a literal as a buffer. Its bytes are in constant memory. So `let b = b"abc"; b[0] = 88;` is a compiler error. Use `alloc` for bytes that you want to change.
  - The compiler does not follow a literal into another function. If that function writes to it, a dev build stops with a bad access. A release build may ignore the write without a message.
- An array does not become a pointer when you pass it. A function with a `[4]int` parameter receives a copy of all 32 bytes.
- With a view as `*byte` you can read any plain data, as you can with `char *` in C. A view as `*u32` of an `f32` is safe if you use it directly. It is wrong if you pass it on first.
- The program trusts the length of a slice. If you write `[]T { ptr: p, len: n }` with a wrong `n`, the bounds checks use that wrong length and do not find the mistake.

If you know C++:

- The rules about which pointers may lead to the same memory are not the same as in C++. In Anti, a signed and an unsigned integer of the same size may use the same memory. All pointer types may too. A view that you use directly can reach any memory.
- A slice is like a `std::span`. It has no capacity and it cannot grow. If you need to add elements, use a `List<T>` of [chapter 16]({{% relref "16-collections" %}}).
- If you break one of these rules, you get no message, in any build. The result can be wrong in a release build, and sometimes in a dev build too.

## Bounds checks

### In short

An index must be at least 0 and smaller than the length. Any other index is a mistake in the program. In a dev build the program stops at that point and prints the index, the length and the line. A release build does not check this, because the check takes time. It reads or writes whatever is in memory at that place. So find these mistakes with `anti run` and `anti test`, before you give the program to others.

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

The menu has three dishes, and a customer asks for number 4. A number that a person types, or that you read from a file, can be anything. That is why `dish` checks the number with an `if`. This `if` is part of your program, so it also works in a release build. Without it, a dev build would stop at number 4 with the message `index out of bounds: index 3, length 3`.

So there are two situations.

- The number comes from outside your program. Check it with an `if`.
- Your own code calculates the index. Rely on the bounds check of the dev build to find a mistake.

If you go through all elements with a `for`, you need neither of the two.

Cost: a dev build does one comparison and one jump for each index. A release build does nothing extra. `for x in s` has no check in either build.

### Compared with Java, C and C++

Java checks every index of an array and throws an `ArrayIndexOutOfBoundsException`. C checks nothing, and an index past the end is undefined behaviour. In C++, `at()` checks the index and `operator[]` does not, so you choose each time you use one.

### All the rules

A dev build checks every index of an array, a slice and a `str` against the length. The program stops if the index is negative, equal to the length or larger. The message contains the index, the length and the place in the source code.

```text
trap: index out of bounds: index 4, length 4 at main.anti:5:11
```

`l[i]` of a `List` is a function of the library. So for a list the message contains a line of the library, and not your own line. [Chapter 16]({{% relref "16-collections#list" %}}) shows how to find your own line.

A dev build also checks a part `a[lo..hi]`. `hi` must be between 0 and the length, and `lo` must be between 0 and `hi`. If one of them is wrong, the program stops with a message like these:

- `slice end out of bounds: index 7, length 3`
- `slice start out of bounds: index 2, length 1`, where the length is the value of `hi`

A release build does not have these checks, and none of the other checks of a dev build either. With a wrong index, it reads or writes whatever is at that address.

Whether your program has the checks depends only on how you build it. There is no other option for it.

| With the checks | Without the checks |
|---|---|
| `antic --dev`, `anti build`, `anti run`, `anti test` | `antic` without `--dev`, a command of `anti` with `--release`, a library for C |

Some mistakes are visible without running the program, and the compiler gives an error for them in every build. These are:

- a constant index or bound that is negative
- a constant index or bound that is past the end of an array with a fixed length, or of a constant `str`
- a constant part that starts after its end, such as `s[2..1]`

Every other index is checked while the program runs.

`for x in s` uses the length of the slice to go from the first element to the last. The index can never be wrong, so there is no check for each element.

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

`pick`, `fixed` and `letter` show an index of a slice, of an array and of a `str`. 97 is the code of the letter `a`. The next part shows the machine code of `pick`.

An index must be an `int`. Another type gives a compiler error.

```anti refused
//! error: expected `int`, found `str`
fn named(xs: []int) -> int
{
	return xs["first"];
}
```

### How the compiler implements it

The check is a test before the read or the write. A dev build compares the index with the length of the slice, the `str` or the array. If the index is smaller than the length, the program continues. If not, it calls a function of the runtime that prints the message and stops the program. So the wrong read or write never happens. A release build contains only the read or the write.

When antic translates your program into its intermediate form, the IR, it always adds the check. The check is one comparison and a jump.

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

This is `return xs[i];` of the function `pick`. A name such as `b1` marks the start of a block of instructions.

- `%6` is the length of the slice, `%7` is its address and `%2` is the index `i`.
- `ult` means "unsigned less than". It treats both numbers as numbers without a sign. A negative index then becomes a large number, so it is never smaller than the length. That is why one comparison is enough for both ends.
- `branch` jumps to `b2` if the index is correct, and otherwise to `b1`.
- `b1` calls `anti_rt_check_failed`. It passes the text with the name and the place of the check, and the length of that text, 36 bytes. The 0 says that this is a check of an index. The last two values are the index and the length.
- `b2` reads the element. It multiplies the index by the size of an `int`, adds the result to the address and loads the value from there.

For an array, the index is compared with the constant `N`. A `str` contains its length, like a slice.

For a release build, antic removes the checks from the IR again. It replaces each jump to a block such as `b1` by a jump to the other block. After that, nothing uses the comparison, the call and the text of the message, so they are removed too.

The next two excerpts show the machine code of `pick`. The first one is from a dev build, the second one from a release build.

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

In the dev build, `cmpq` compares the index in the register `%rdx` with the length in `%rsi`. `jae` means "jump if above or equal", and it jumps to the code that reports the mistake. In the release build only the read of the element is left. The length in `%rsi` is not used at all. On arm64 the release build uses the instruction `ldr x0, [x0, x2, lsl #3]`.

In the source of the compiler: `lower_bounds_check` of `src/antic/lower_check.c` writes the check of an index, and `lower_slice_bounds_check` in the same file the check of a part. `optimize_drop_failures` of `src/antic/optimize.c` removes the checks, and `back_end` of `src/antic/driver.c` decides whether that happens. The runtime function `anti_rt_check_failed` of `src/rt/check.c` prints the message.

### What it costs

The table shows the extra work for the check.

| You write | Dev | Release |
|---|---|---|
| `s[i]` of a slice or a `str` | one load of the length, one compare, one branch | nothing |
| `a[i]` of an array | one compare with a constant, one branch | nothing |
| `s[i]` in `for i in 0..s.len` | the same as `s[i]` | nothing |
| `s[lo..hi]` of a slice, a `str` or an array | two compares, two branches | nothing |
| `for x in s` | nothing for each element | nothing |

In a build with the checks, each check also adds the text of its message to the program. For the check in `pick` that is 36 bytes. The runtime is only called when a check fails. A check reserves no memory and uses no lock.

The price of a release build is that you get no message. If an index is wrong, the program reads or writes other memory and continues.

This helps you choose how to use the elements of a row.

- To go through all elements, use `for x in s` or `for x in &s`. There is no check in any build.
- If your program calculates the index, use `s[i]`. It costs a compare and a branch in a dev build, and nothing in a release build.
- If the index comes from input, add an `if` of your own, because a release build does not check it.
- For memory that comes from C, make a slice with `[]T { ptr: p, len: n }` and use an index on it. You give the length yourself. The index then gets the same check.

### What to watch out for

If you know Java:

- A release build does not check the index. If your program depends on the check, test it with a dev build, or check the index yourself.
- When a check fails, the program prints one line and calls the C function `abort`. You cannot handle this with a `catch`.

If you know C:

- The check uses the `len` of the slice. If you made a slice with a `len` that is larger than the memory behind `ptr`, a wrong index can pass the check.
- A pointer is never checked. If you want the length to be checked, use a slice.

If you know C++:

- `s[i]` works like `at()` in a dev build and like `operator[]` in a release build. You write the same code for both.
- A `for` loop has no bounds check, because it does not need one. If a collection changes while you loop over it, another check finds that: the change check of [chapter 4]({{% relref "04-flow" %}}).

## `mem.Arena`

### In short

Some programs create hundreds of small texts and need all of them until one moment. Think of a program that reads a file and stores the names in it. You could make each copy with `text.copy`, but then you have to delete each one as well. With a `mem.Arena` you do not have to. You copy the texts into the `Arena`, and it frees all of them at once when it is destroyed.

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

`initials` builds a text with a `text.Builder`, which collects the parts of a text. The builder `b` is a local, so it is destroyed at the end of each call, together with its text. That is why `initials` first copies the text into the `Arena` and returns the copy.

Who frees the copies? `texts` does, when it is destroyed at the end of `main`. The caller passes the `Arena` to `initials`. So the caller decides how long the texts exist.

- Use an `Arena` for many small copies that you can free at the same moment.
- Use `text.copy` for a text that you want to free on its own.
- Use an `own` field for a text that belongs to one object.

Cost: the `Arena` reserves memory in blocks of 4096 bytes. As long as a copy fits in the current block, there is no call of `malloc`. The `Arena` frees all blocks when it is destroyed.

### Compared with Java, C and C++

A parser in C has two ways to store names. It can copy each name with `strdup` and free them one by one. Or it can reserve one large block and put all names into it. `mem.Arena` works in the second way.

### All the rules

`mem.Arena` is a class of the module `anti.mem`. It stores copies of texts and slices that are all freed together. `mem.Arena { }` creates an empty one.

| You write | What you get |
|---|---|
| `texts.copy(s)` | a copy of the text `s`. It is followed by a zero byte, which is how C marks the end of a text |
| `mem.slice(&texts, xs)` | a copy of the elements of the slice `xs` |

All copies exist until the `Arena` is destroyed. That is at the end of its block, or at its `delete` if you created it with `alloc`. You cannot free one copy separately. `mem.slice` copies the elements as values. If an element contains a pointer or a text, the copy still points to the original.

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

- `line.text()` returns the text that is stored inside the builder. The next `line.clear()` makes it invalid. So the program first copies each name into the `Arena`.
- `last` is a copy of two elements of `scores`. The program then changes `scores[2]` to 0, but `last` still contains 30.
- There is no `delete` in the program. `texts` is destroyed at the end of `main`, and that frees the block with all copies.

### How the compiler implements it

`Arena` is an ordinary class of the library, in `src/std/anti/mem.anti`. The compiler has no special code for it. The `Arena` keeps a list of blocks. A copy gets the next free bytes of the newest block, at an address with the right alignment for its type. `mem.slice` is a generic function, so the program contains one version of it for each type of element that you use.

### What it costs

| What | Cost |
|---|---|
| a copy that fits in the current block | two remainders, a few additions, a compare, and copying the bytes |
| a copy that does not fit | reserving one block of 4096 bytes with the C library, or a larger block for a larger copy |
| destroying the `Arena` | one `delete` for each block |

If a copy does not fit in the rest of a block, that rest stays unused. Many small copies in an `Arena` cost less than the same number of calls of `text.copy`. If you want to free one text early, use `text.copy` for it.

### What to watch out for

- A copy exists only as long as its `Arena`. If a text must exist longer, use `text.copy`. If you return a copy from a local `Arena`, the compiler gives an error. You can return a copy that is in the `Arena` of the caller, also if your function built the text itself.
- Suppose that an `Arena` exists as long as the program, and that a loop keeps making copies in it. Then the memory use of the program keeps growing, because no copy is freed.
- If an element of a slice points to a local, you cannot pass that slice to `mem.slice`. The compiler gives an error. There is one exception: a slice of copies that are in the same `Arena`.
- Do not `delete` a copy. This is a mistake that `--memory-checks` reports.

## --memory-checks

### In short

A program can forget a `delete`, delete something twice, or read memory that was already freed. The compiler does not see these mistakes, so the program compiles. The option `--memory-checks` helps you find them. It adds checks to the program that watch for these mistakes while it runs. When a check finds one, it stops the program and shows you the lines. `anti run` and `anti test` use this option automatically.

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

This program is correct, so `anti run` prints only its output. Now suppose that you remove the line with `defer`. Then nobody deletes the player. `anti run` prints a report after the output, and the program ends with status 1. This is a part of the report, from a project with the name `com.example.notes`:

```text
==56613==ERROR: LeakSanitizer: detected memory leaks

Direct leak of 32 byte(s) in 1 object(s) allocated from:
    #0 0x000104d4158c in wrap_malloc (libclang_rt.asan_osx_dynamic.dylib:arm64+0x5558c)
    #1 0x00010493091c in com.example.notes.join notes.anti:11
    #2 0x000104930a0c in com.example.notes.main notes.anti:16
```

Read a report from the top. The first line tells you what happened: a leak. `Direct leak of 32 byte(s) in 1 object(s)` says how much memory was lost. The lines with `#` show where the memory was reserved. Each function was called by the one on the line below it.

Look for the first line with a file of your own. You can skip `#0`, because that is the function that reserves memory. You can also skip lines of the library, such as `text.anti:151`. Here the first line of your own is `notes.anti:11`, the `alloc` in `join`. So the player that was created there is never deleted. Now ask yourself which part of the program should have deleted it.

The checks only see what happens while the program runs. If a line is never executed, a mistake in it is not found. So the more of your program the tests execute, the more the checks can find. They look at the heap only. An index past the end of a local array is found by the bounds check of a dev build.

Cost: one call before every read and every write through a pointer. This makes a program many times slower. So use the checks for tests, and not in a release. A release build of `anti` does not have them.

### Compared with Java, C and C++

For C and C++ there is AddressSanitizer, a part of clang and gcc. It adds checks to the program and reports mistakes while the program runs. Examples are a use after free, a double free and an access outside a block. Valgrind finds the same mistakes, and you do not have to build the program again for it. Java needs neither of them. In Java a reference always leads to an object that still exists, and the index of an array is always checked.

### All the rules

`--memory-checks` builds a program that reports memory mistakes while it runs. Anti uses AddressSanitizer for this.

| Command | Does it use the checks? |
|---|---|
| `anti run`, `anti test` | yes, in a dev build. `--no-memory-checks` turns them off |
| `anti build`, `antic` | only if you add `--memory-checks` |
| a command of `anti` with `--release` | no. If you add `--memory-checks`, it is refused with "a release build has no memory checks" |

The program reports six kinds of mistakes.

- You read or write memory on the heap after its `delete`.
- You `delete` the same block twice.
- You `delete` an address inside a block, such as a field of an object or a later part of a slice.
- You `delete` something that is not on the heap, such as a literal, a local or a variable of a module. The compiler already gives an error if it sees this, so the checks are for the other cases.
- You read or write outside a block on the heap.
- You forget a `delete`. When the program ends, the leak checker of AddressSanitizer looks for blocks that are lost. It shows where each one was reserved. On Windows there is no leak checker.

After a report the program ends with status 1, even if the program itself returns another status. `anti run` and `anti test` add the names of your functions, files and lines to the report.

```anti
fn stale() -> int
{
	let p = alloc [4]int;
	p[0] = 7;
	delete(p);
	return p[0];
}
```

`stale` compiles, but its last line reads memory after the `delete`. On macos-arm64, the report of `anti run` starts like this. The addresses are different each time.

```text
==12421==ERROR: AddressSanitizer: heap-use-after-free on address 0x603000001c90 at pc 0x000104b88940 bp 0x00016b2767c0 sp 0x00016b2767a8
READ of size 8 at 0x603000001c90 thread T0
    #0 0x000104b8893c in main.stale main.anti:8
    #1 0x000104b8897c in main.main main.anti:13
```

`heap-use-after-free` is the kind of mistake: memory on the heap was used after it was freed. The program tried to read 8 bytes, and it did so at line 8 of `main.anti`. The rest of the report shows where the memory was deleted, at line 7, and where it was reserved, at line 5.

**What the option does not find.** The checks only look at memory on the heap. They do not look at locals and at global variables. So there are two mistakes that this option does not find.

- An index past the end of a local array. The bounds check of a dev build finds it.
- A read through a pointer to a local whose block has ended. The check `escaping-local` of the compiler gives an error for it, if the mistake is visible inside one function.

When a program starts, the runtime reserves some memory of its own and keeps it until the end. The runtime marks those blocks. So the report contains only the leaks of your program.

**Limits of the option.** There are three.

- AddressSanitizer does not exist for windows-arm64. antic gives the error "`--memory-checks` is not available for windows-arm64".
- LTO means link-time optimization: the linker optimizes the whole program at once. With this option, `antic` without `--dev` does not use LTO. On macOS, you get an error if you use `--lto` together with the option.
- The AddressSanitizer runtime for x86_64 works under Rosetta, the part of macOS that runs x86_64 programs on an arm64 Mac. It does not work under `qemu-x86_64`, or under the x64 emulation of Windows on ARM.

The next program is correct. It contains three small functions, and the next part shows what the option adds to them.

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

### How the compiler implements it

antic adds a call before every load and every store: `__asan_loadN(address, bytes)` or `__asan_storeN(address, bytes)`. These are functions of the AddressSanitizer runtime. That runtime keeps track of which bytes of the heap are reserved. The function looks up the address. If the bytes are not reserved, it reports the mistake.

If the program copies a whole value, there is one call for the memory it reads and one for the memory it writes. Each call checks all the bytes of the value. This is also done for an argument or a result, for example for a `str` or a struct that a call copies out of an object.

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

These are the functions `read` and `write` in LLVM IR, the input language of the LLVM compiler library.

- `%v5` is the address of `xs[i]`. The two lines above the call calculate it: `shl` multiplies the index by 8, and `getelementptr` adds the result to the start of the slice.
- The call passes that address and the number 8, because an `int` has 8 bytes. If the 8 bytes are valid, the call returns. If not, it reports the mistake.
- The load or the store comes after the call.

There is no call for memory in the frame of the function or for a global variable. There is also none for a struct or a similar value that the function received as a parameter or as the result of a call. That value is a copy that belongs to the function itself, so no `delete` can free it.

```llvm excerpt=checked target=linux-x86_64 mode=release option=memory-checks
define dso_local noundef i64 @local(
b0:
  %s1 = alloca [32 x i8], align 8
...
  %v17 = getelementptr i8, ptr %s1, i64 %v14
  %v19 = load i64, ptr %v17, align 8
```

This is the function `local`. `%s1` is the array in its frame. The load from it has no call before it.

The machine code of `read` shows how much work the call adds.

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

Without the option, `read` has two instructions: the load and `retq`. With the option, the function first saves two registers. It needs them to keep `p` and `i`, because the call can change other registers. Then it calculates the address, makes the call and reads the value. At the end it restores the registers.

There is also a call of `anti_rt_check_free` before each `free`. It reports an address that did not come from `alloc`, such as the address of a literal or of a later part of a slice.

The rest of the option is in the linking of the program, and in the module that contains `main`. The linker is the tool that combines all compiled parts into one program. The list below names the parts that it adds. You do not need them to use the option.

- The program is linked with the runtime of AddressSanitizer, which is a part of the runtime archive of Anti. `malloc` and `free` then come from AddressSanitizer.
- Some functions of the Anti runtime read an object. For these there is a second version with the checks, in the file `anti_rt_object_checks.o`. The linker uses it instead of the normal version.
  - So a deleted object is also found when you pass it to `delete`, `type_name`, `to_text` or `json.write`, or use it in a format value.
  - `libanti_rt_checks.a` contains the checked versions of the functions that read a `str` or JSON. The linker uses it if the program needs one of them. Because of that, `hash`, `text.parse_float`, `text.from_bytes` and `json.read` find a deleted value too.
  - In these reports the first line is a function of the runtime. The line of your program is below it.
  - PCRE2, the library for patterns, has no checks. So the runtime checks the text, the template and the pattern of a search before it calls PCRE2.
- A Linux program with the option uses glibc 2.35, and the library is loaded when the program starts. The reason is that the runtime of AddressSanitizer was built for glibc. Without the option, the program contains musl.
- The module with `main` defines the function `__asan_default_options`. AddressSanitizer calls it to read its settings. It turns on the check for leaks. It also makes the program end with status 1 after a report about an access or a `free`.
- The check for leaks must run at the end of the program, after the functions that the program itself registered for its end.
  - The module with `main` arranges this with the runtime function `anti_rt_leaks_start`. It runs before `main` and registers the check with the C function `atexit`. Functions registered with `atexit` run in reverse order, so the check comes after those that the program registers later.
  - If there is a leak, the runtime first writes out the standard output and the standard error. Then it ends the program with status 1, whatever status the program returned.
  - Two things are then lost. Text that other open files of C still keep in their buffers is not written. Exit functions that were registered before the check do not run.
- The same module defines two functions that connect the Anti runtime to the check for leaks.
  - The runtime calls `anti_rt_memory_kept` for each block that it keeps until the end. It passes the block to `__lsan_ignore_object`, so the block is not reported as a leak.
  - The check at the end calls `anti_rt_leaks_found`. It calls `__lsan_do_recoverable_leak_check`, which looks for the leaks.
- The program contains the line numbers of your source code, as with the option `-g`. So a report can show files and lines.

A Windows program has the checks for each access and for each `delete`. It has no part of the check for leaks, because the AddressSanitizer runtime of Windows does not have one.

In the source of the compiler: `memcheck_declare` and the code that adds the calls to each function are in `src/antic/memcheck.c`. The design is described in `src/antic/memcheck.h`. The check for leaks is in `src/rt/leaks.c`. `lto_mode` of `src/antic/driver.c` turns LTO off, and `src/antic/driver_link.c` links the program.

### What it costs

| What | Without the option | With `--memory-checks` |
|---|---|---|
| A load or a store through a pointer | one instruction | one call of `__asan_loadN` or `__asan_storeN` before it |
| A `str`, a slice, a struct or a similar value behind a pointer, as an argument or a result | a copy | one call of `__asan_loadN` for the whole value before it |
| The same from a local, a parameter or the result of a call | a copy | no extra call |
| A load or a store of a local or a global variable | one instruction | the same |
| `alloc` and `delete` | those of the C library | those of the AddressSanitizer runtime, and one call of `anti_rt_check_free` for each `delete` |
| The linking of a release build | full LTO of the program and the runtime | no LTO, unless you ask for it with `--lto`. For macOS, `--lto` with the option is an error |
| The checks of a dev build | present in a dev build only | the same |

The check is always a call, and never a few instructions in the function itself. So a loop over a slice makes one call for each element.

All of this makes a program many times slower. Use the option while you develop and test a program, and not for a program that you give to others. The checks are on by default only for `anti run` and `anti test` in a dev build. For every other build you have to ask for them.

### What to watch out for

If you know Java:

- The option reports a mistake only when the program reaches it. Code that does not run is not checked.
- A leak is reported when the program ends. The report shows the line of the `alloc`. It does not show the place where the last pointer to the block was lost.

If you know C:

- The checks only look at the heap. They do not find an access outside a local array or a global variable. They also do not find a read through a pointer to a local that no longer exists.
- A program with the checks is far slower than one without. If a test takes long, give it a smaller input when you use the option.
- The option replaces `malloc`. A program for Linux then uses the allocator of AddressSanitizer instead of mimalloc, and glibc instead of musl.

If you know C++:

- A `push` inside `for p in list.refs()` may move the elements to another block, and `p` then points to freed memory. In a dev build, the change check stops the loop. In a release build of `antic` with the option, you get a report of a use after free.
- A Windows program does not report leaks. For windows-arm64 you cannot use the option at all.
- A release build with the option is not the same as the release build that you give to others. It has no LTO, and it contains the line numbers of `-g`.
