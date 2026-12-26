---
title: "Structs and enums"
description: "Structs and their layout, packed and align, unions and bitfields, and enums."
summary: "Structs with C layout, `packed` and `align`, unions and bitfields and enums, each with how antic builds it and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 80
tags: [compilers, programming-languages]
keywords: [structs, memory layout, packed, alignment, unions, bitfields, enums]
---

Most programs need types of their own: an order, a point on a map, the state of a machine. This chapter describes how to group values under one name with a struct, and how to name a fixed set of choices with an enum. It also shows how to control the bytes of a struct for a file format or a C library.

Each section opens with "In short": what the feature is for, a small program and its cost. If you are learning the language, read the parts of [Structs](#structs) and [Enums](#enums) first. The two sections between them are for programs that care about every byte. The other parts hold every rule, what the compiler makes of the feature and its exact cost.

| You want to | Section |
|---|---|
| group values that belong together | [Structs](#structs) |
| match a file format byte for byte, or place data on a fixed alignment | [packed and align](#packed-and-align) |
| read the same bytes in two ways, or store fields of a few bits | [Unions and bitfields](#unions-and-bitfields) |
| name a fixed set of choices | [Enums](#enums) |

Three rules hold in the whole chapter.

- A struct is the bytes that C declares, in the order you write the fields, on every target. `packed`, `align(N)`, unions and bitfields change the layout as they do in C.
- An enum is one integer.
- None of these types has a header, a table pointer or a hidden field. An assignment copies their bytes.

[Chapter 9]({{% relref "09-classes" %}}) describes classes, for things that must not be copied or that need code at their start and their end.

## Structs

### In short

A struct groups values under one name and gives each a name of its own. It is a plain value, as a number is: an assignment copies it, and so does passing it to a function. A struct may have functions, which you call with a dot.

```anti
//! name: receipt
import anti.io;

struct Item
{
	name: str,
	cents: int,
	count: int = 1,

	fn total(self) -> int
	{
		return self.cents * self.count;
	}
}

fn main() -> int
{
	let items = [
		Item { name: "bread", cents: 280 },
		Item { name: "apple", cents: 45, count: 6 },
	];
	let sum = 0;
	for item in items {
		io.println(f"{item.count} {item.name}: {item.total()}");
		sum += item.total();
	}
	let more = items[1];
	more.count = 10;
	io.println(f"together {sum}, still {items[1].count} apples");
	return 0;
}
```

```text output
1 bread: 280
6 apple: 270
together 550, still 6 apples
```

`count` has a default, so the first literal leaves it out. `more` is a copy, so a change of `more` leaves the array alone. A function that should change your struct takes a pointer, `*Item`. The functions in the body get such a pointer as `self`, so a line such as `self.count += 1;` changes the item itself.

Take a struct for data. Take a class for a thing with a life of its own, such as an open file or an object with a base class. Take a tuple for two results that need no names. A struct holds no object of a class, and a `List` or a `Map` is one. A type with a list in it is therefore a class.

Cost: the bytes of the fields, plus the padding that C puts between them. An `Item` is 32 bytes. A copy moves those bytes, and nothing uses the heap.

### What you know

A `struct` of C is its fields in order, with padding where a field needs its alignment, and `=` copies its bytes. C++ adds functions, constructors and access levels to the same layout. A class of Java is always an object on the heap behind a reference, with a header before its fields. The virtual machine chooses the order of the fields. Neither C nor C++ compares two structs with `==` unless the program writes the operator.

### The feature

A struct declares fields, then functions and constants. Each field is a name and a type, the fields are separated by commas, and a trailing comma is allowed.

- Every field is readable and writable wherever the struct is visible, and takes no `pub`. A function or a constant of the body is private to its module unless it is `pub`.
- A field takes a constant default, `w: int = 1`. A literal names every field without a default, in any order, and a field it leaves out takes its default.
- The body declares functions and constants after the fields. A function with `self` takes a pointer to the value, and a function without `self` is called as `Rect.unit()`. A struct takes no `construct`, `destruct` or `inherits`, which belong to a class of [chapter 9]({{% relref "09-classes" %}}).
- A struct may name interfaces after `implements` and give their functions, as [chapter 9]({{% relref "09-classes#interfaces-and-dispatch" %}}) shows.
- Structs are nominal. Two declarations with the same fields are two types, and neither converts to the other.
- A struct holds another struct inline. A struct that holds itself is refused, and a pointer to itself is an ordinary field, as `next: ?*Node` is.
- A struct of another module is named with its module, `geo.Rect { x: 0.0, y: 0.0, w: 1.0, h: 1.0 }`.

A struct is a value. `let copy = r;` copies every byte, an argument of struct type is a copy, and a result is a copy. A function that changes the struct of its caller takes a `*Rect`. A struct holds no class value, so none holds a collection. [Chapter 11]({{% relref "11-ownership" %}}) gives the rule.

`r.area()` calls a function of the body of `Rect` with `&r`. A free function of the module is called as `area(&r)`, never as `r.area()`.

`c.step(5)` on a field of function type calls the field. The free function `step` below is reached by its plain call.

```anti
//! name: callfield
import anti.io;

struct Counter { step: fn(int) -> int, n: int }

fn step(c: *Counter, by: int) -> int
{
	return c.n + by * 100;
}

fn twice(x: int) -> int
{
	return x * 2;
}

fn main() -> int
{
	let c = Counter { step: twice, n: 1 };
	io.println(f"field {c.step(5)}, function {step(&c, 5)}");
	return 0;
}
```

```text output
field 10, function 501
```

`==` and `!=` compare two structs field by field, each field by its kind. A number compares by its value, a `str` by its bytes, a pointer by its address and an inline struct by these rules again. `x.hash()` gives a `u64` over the same fields in the same order, so two structs that are equal hash alike. A union has no `==`, so a struct that holds one has no default `==`. "Order and equality" of [chapter 16]({{% relref "16-collections" %}}) gives the rule for every kind of part.

A struct has no default `<`. An `operator fn` in its body replaces a default or adds an operator, as the section on operators of [chapter 9]({{% relref "09-classes" %}}) shows. With `operator fn lt` declared, `>`, `<=` and `>=` follow from it. A struct that gives `eq` and no `hash` has no hash, since a hash of every field could tell two equal values apart. `p.hash()` through a pointer calls the `hash` of a struct that gives one. It hashes the address of any other struct, and `(*p).hash()` its fields.

`size_of(T)` is the size of a type in bytes on the target, padding included.

`export struct` writes the struct into the C header of a library. A `pub` function of its body goes into the header as well, under the name of the struct and its own. `pub fn area(self)` of an exported `Rect` becomes `Rect_area(Rect *self)`. An `export fn` names only exported types in its signature.

```anti
//! name: rects
import anti.io;

export struct Rect { x: f32, y: f32, w: f32, h: f32 }

export struct Mixed { tag: u8, count: u32, flag: bool, total: i64, last: u16 }

export struct Point { x: int, y: int }

struct Line { from: Point, to: Point, name: str }

struct Node { value: int, next: ?*Node }

fn area(r: *Rect) -> f32
{
	return r.w * r.h;
}

fn widen(r: Rect, by: f32) -> Rect
{
	return Rect { x: r.x, y: r.y, w: r.w + by, h: r.h };
}

export fn total(m: *Mixed) -> i64
{
	return m.total;
}

export fn same(a: *Point, b: *Point) -> bool
{
	return *a == *b;
}

export fn key(a: *Point) -> u64
{
	return (*a).hash();
}

export fn put(to: *Mixed, from: *Mixed)
{
	*to = *from;
}

fn main() -> int
{
	let r = Rect { x: 0.0, y: 0.0, w: 8.0, h: 4.0 };
	let wide = widen(r, 2.0);
	let copy = r;
	copy.w = 1.0;
	let a = Point { y: 4, x: 3 };
	let b = Point { x: 3, y: 4 };
	let l = Line { from: a, to: Point { x: 5, y: 6 }, name: "edge" };
	let m = Mixed { tag: 1, count: 2, flag: true, total: 3, last: 4 };
	let n = Mixed { tag: 0, count: 0, flag: false, total: 0, last: 0 };
	put(&n, &m);
	io.println(f"area {area(&r)} {area(&wide)} {area(&copy)}, same {same(&a, &b)} {a != l.to}, hash {key(&a) == key(&b)}, total {total(&n)}, to {l.to.x}");
	io.println(f"sizes: Rect {size_of(Rect)}, Mixed {size_of(Mixed)}, Point {size_of(Point)}, Line {size_of(Line)}, Node {size_of(Node)}");
	return 0;
}
```

```text output
area 32 40 4, same true true, hash true, total 3, to 5
sizes: Rect 16, Mixed 32, Point 16, Line 48, Node 16
```

`Mixed` holds 16 bytes of fields in 32 bytes. Three bytes of padding follow `tag`, seven follow `flag` and six follow `last`. `count` therefore starts at 4 and `total` at 16, and the size is a multiple of 8.

The checker refuses each of the following.

```anti refused
//! error: a field of a union has no default, since its literal names one field
union Size { w: int = 1, h: int }
```

```anti refused
//! error: an abstract function belongs to a class
struct Size
{
	w: int,
	abstract fn area(self) -> int;
}
```

```anti refused
//! error: the literal of `Size` misses the field `h`
struct Size { w: int, h: int }

fn square(n: int) -> Size
{
	return Size { w: n };
}
```

```anti refused
//! error: expected `Size`, found `Extent`
struct Size { w: int, h: int }

struct Extent { w: int, h: int }

fn convert(e: Extent) -> Size
{
	return e;
}
```

```anti refused
//! error: struct `Chain` contains itself
struct Chain { value: int, next: Chain }
```

```anti refused
//! error: `<` is not defined on `Size`. A struct or a class has no default order and declares `operator fn lt`
struct Size { w: int, h: int }

fn smaller(a: Size, b: Size) -> bool
{
	return a < b;
}
```

```anti refused
//! error: `==` is not defined on `Particle`, whose field `at` has no `eq`
union Word { whole: u64, real: f64 }

struct Particle { at: Word, mass: f32 }

fn same(a: Particle, b: Particle) -> bool
{
	return a == b;
}
```

```anti refused
//! error: the parameter `s` of export fn `width` has type `*Size`, and `Size` is not exported
struct Size { w: int, h: int }

export fn width(s: *Size) -> int
{
	return s.w;
}
```

### How antic builds it

The IR of antic names a struct and its fields and holds no size. An access is the address of the struct plus `offset_of` a field, a symbol that the back end fills in for the target.

```ir excerpt=rects target=linux-x86_64 mode=release
type rects.Mixed = struct { tag: i8, count: i32, flag: i8, total: i64, last: i16 }
...
export fn rects.total(%0: ptr nonnull deref(size_of rects.Mixed)) -> i64 {
b0:
    %1 = ptradd inbounds %0, offset_of rects.Mixed.total
    %2 = load i64 %1 !type rects.Mixed.total
```

The first line is the struct as lowering leaves it: the fields with their IR types, and `bool` as an `i8`. `size_of rects.Mixed` in the signature and `offset_of rects.Mixed.total` in the body are symbols. `ptradd` adds the offset to the pointer, and `load` reads the field.

The back end lays the struct out by the C rules of the target. Each field goes to the next multiple of its alignment. The struct takes the largest alignment of its fields, and its size is rounded up to it. The LLVM module then holds numbers and no struct type.

```llvm excerpt=rects target=linux-x86_64 mode=dev
define internal noundef i64 @total(ptr noundef nonnull dereferenceable(32) %p0) #0 {
...
  %v1 = getelementptr inbounds i8, ptr %v0, i64 16
...
  %v3 = load i64, ptr %v2, align 8
```

- `dereferenceable(32)` is `size_of(Mixed)`: the `*Mixed` points at 32 readable bytes.
- `getelementptr inbounds i8, ptr %v0, i64 16` is the address of `total`, 16 bytes into the struct. The element type is `i8`, so the index counts bytes.
- `load i64 ... align 8` reads the field with the alignment of its type.

A local struct is a slot of bytes in the frame, and a literal fills it field by field.

```llvm excerpt=rects target=linux-x86_64 mode=dev
define hidden noundef i64 @rects.main() noinline #0 {
...
  %s0 = alloca [16 x i8], align 4
...
  %s5 = alloca [48 x i8], align 8
  %s6 = alloca [32 x i8], align 8
...
  store float 0x4020000000000000, ptr %v6, align 4
```

`%s0` is `r`, a `Rect`: 16 bytes aligned to 4, since an `f32` aligns to 4. `%s5` is the `Line` and `%s6` a `Mixed`, both aligned to 8. This `[N x i8]` with its alignment is the only type the LLVM module gives a struct. The `store` writes `8.0` into the field `w` of the literal.

A copy of a struct is one `memcpy` of its size. The code generator turns a small one into moves and leaves a call for a large one.

```llvm excerpt=rects target=linux-x86_64 mode=dev
define internal void @put(ptr noundef nonnull dereferenceable(32) %p0, ptr noundef nonnull dereferenceable(32) %p1) #0 {
...
  call void @llvm.memcpy.p0.p0.i64(ptr %v0, ptr %v1, i64 32, i1 false)
```

```asm excerpt=rects target=linux-x86_64 mode=release
<total>:
movq 0x10(%rdi), %rax
retq
...
<same>:
movq (%rdi), %rax
cmpq (%rsi), %rax
jne 0x15 <same+0x15>
movq 0x8(%rdi), %rcx
movb $0x1, %al
cmpq 0x8(%rsi), %rcx
jne 0x15 <same+0x15>
retq
xorl %eax, %eax
retq
...
<put>:
vmovups (%rsi), %ymm0
vmovups %ymm0, (%rdi)
```

`total` is one load at offset `0x10`. `same` is the default `==` of `Point`. It compares `x`, leaves with `false` at the first difference, and compares `y`. The compiler writes that code where the `==` stands and calls no function for a number. A `str` field is one call of `anti_rt_same_bytes` in the runtime, which compares the bytes, and an array field is a loop. `put` copies the 32 bytes of a `Mixed` through one `ymm` register, which the default level x86-64-v3 has. On arm64 the copy is one `ldp` and one `stp` of two 16-byte registers, and `total` is `ldr x0, [x0, #0x10]`.

The default hash is written in place as well. `key` runs the finalizer of MurmurHash3 over each field and again over the running value, four multiplications per field. It reads no seed. A number takes no call. A `str` field takes one, of `anti_rt_hash_bytes`, which runs over the bytes of the text. An array field is a loop over its elements.

A value of struct type passes as the C convention of the target passes that struct, which [chapter 5]({{% relref "05-functions" %}}) covers. On linux-x86_64 a `Rect` travels in two `xmm` registers and comes back in two.

```llvm excerpt=rects target=linux-x86_64 mode=dev
define hidden { <2 x float>, <2 x float> } @rects.widen(<2 x float> %p0.0, <2 x float> %p0.1, float noundef %p1) #0 {
```

Lowering writes a descriptor for every struct of a module. It holds the name, the size and a record per field with the name, the offset and a type id. The descriptor is 80 bytes and a field record 48. A struct never points at its descriptor. The text of a collection reads it: a `List` of a struct with the fields `x` and `y` writes `[{"x": 1, "y": 2}]`. [Chapter 9]({{% relref "09-classes#descriptors" %}}) describes the record. The release module of `rects` holds none of the five, because nothing refers to them.

Where it lives: `compute` of `src/antic/layout.c` lays out every aggregate, and `layout_resolve` replaces `size_of` and `offset_of`. `lower_field_at`, `lower_field_offset` and `lower_literal_address` of `src/antic/lower.c`. `lower_equals` of `src/antic/lower_eq.c` and `lower_hash` of `src/antic/lower_hash.c` write the defaults. `lower_struct_descriptor` of `src/antic/lower_desc.c`.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes of a struct | the fields and the padding of C: `Rect` 16, `Mixed` 32, `Line` 48 | the same |
| Bytes beside the fields | 0 | 0 |
| A field read or write | one load or store at a constant offset | the same, one instruction |
| A literal | one store per field | the same, or fewer after folding |
| A copy | moves through registers for a small struct, still so at 128 bytes. A call of `memcpy` for a large one, as at 320 bytes | the same |
| `a == b` | one compare and one branch per number, and a loop over an array. For a `str`, one call of the runtime | the same |
| `a.hash()` | four multiplications per number, and a loop over an array. For a `str`, two multiplications and one call of the runtime | the same, eight `imulq` in `key` for the two fields of `Point` |
| Heap allocations | 0 | 0 |
| Calls into the runtime | 0, and one per `str` field in `==` and in `hash` | the same |
| Checks inserted | none for a struct, the checks of the operators on its fields remain | none |
| Read-only data per struct | in the object file: a descriptor of 80 bytes, a record of 168 for `anti.json`, and 48 bytes per field in each. In the program: only what something refers to | in the program: only what something refers to |

The padding is part of the cost. Reordering the fields of `Mixed` as `total`, `count`, `last`, `tag`, `flag` gives 16 bytes. The compiler never reorders, because the layout is the C layout.

The choice among the forms that group values:

- A struct costs its fields and nothing else. It is the form for data that a function computes on, that an array holds by the thousand, and that crosses to C.
- A class value costs 8 more bytes for its table pointer, and every value made runs one store of that pointer. In return it has private fields, a base class, `construct` and `destruct`, and functions that dispatch. [Chapter 9]({{% relref "09-classes" %}}) counts each. A type without behaviour is a struct.
- A tuple of [chapter 3]({{% relref "03-values" %}}) has the layout of a struct with the same fields and no name. It suits a result of two or three values that no other function names.

### Pitfalls

For a Java programmer:

- A struct is a value. `let copy = r;` makes a second struct, and a change of `copy` leaves `r` alone.
- A struct has no identity. `==` compares the fields, and two structs with equal fields are equal.
- A function of a struct body takes `self` as a pointer, and no class below replaces it. `r.area()` never dispatches.

For a C programmer:

- A literal names every field without a default. No field is left zero by leaving it out.
- `==` on two structs compiles and compares field by field. The padding is never read.
- Two structs with the same fields are two types, and `as` between their values is refused. A pointer converts, `&a as *Extent`, and [chapter 12]({{% relref "12-memory" %}}) says which reads through such a view are allowed.

For a C++ programmer:

- A struct has no constructor and no destructor. A type that needs one is a class.
- A field default is a constant, as a default member initializer of C++ may be.
- The default `==` exists without a declaration, and `<` never does.

## packed and align

### In short

A processor reads a number best at an address that is a multiple of its size. The compiler therefore leaves unused bytes between some fields, which are called padding. `packed` removes them, for a file or a network message whose bytes are fixed by a format. `align(N)` does the opposite and places the whole value at a multiple of `N`.

The program prints the bytes of a message header as they would go over a wire.

```anti
//! name: message
import anti.io;

struct Padded { kind: u8, length: u32, check: u16 }

packed struct Header { kind: u8, length: u32, check: u16 }

fn main() -> int
{
	let h = Header { kind: 7, length: 1000, check: 0xBEEF };
	let bytes = []byte { ptr: &h as *byte, len: size_of(Header) };
	io.print("bytes");
	for b in bytes {
		io.print(f" {b:02x}");
	}
	io.println("");
	io.println(f"packed {size_of(Header)} bytes, padded {size_of(Padded)}");
	return 0;
}
```

```text output
bytes 07 e8 03 00 00 ef be
packed 7 bytes, padded 12
```

The line with `[]byte { ... }` makes a slice of the bytes of `h`: the address of the first one and their number. `&h as *byte` reads the address of `h` as that of bytes. [Chapter 12]({{% relref "12-memory" %}}) describes it.

`length` starts right after `kind`, at byte 1. The lowest byte of a number comes first on all six targets, so 1000 shows as `e8 03 00 00`.

Use `packed` for a layout that something outside the program fixes. Leave it out otherwise. To save bytes in your own struct, write the large fields first. `Padded` with `length` in front takes 8 bytes.

Cost: a packed struct is the sum of its fields. A read of a packed field is one read of memory, as any other. `align(64)` rounds the size up to a multiple of 64.

### What you know

C and C++ change a layout with `#pragma pack` or `__attribute__((packed))`, and raise an alignment with `_Alignas` or `alignas`. Both are used for wire formats, for file headers and to keep two hot values out of one cache line. Java gives the programmer no control over the layout of an object.

### The feature

`packed` before `struct` or `union` removes the padding. Every field then starts at the byte after the one before it, and the type has alignment 1.

`align(N)` after the name raises the alignment of the type to `N` bytes, and its size becomes a multiple of `N`. `N` is a constant power of two up to 4096, the size of a page, and a larger `N` is refused. A class and an enum take neither word.

Both may stand on one declaration. `packed struct Frame align(4)` has no padding between its fields and is 8 bytes, a multiple of 4.

A packed struct inside another struct keeps its alignment of 1, so `Pair` below is 28 bytes and has no padding either.

```anti
//! name: wire
import anti.io;

export struct Loose { tag: u8, count: u32, flag: u8, total: u64 }

export packed struct Tight { tag: u8, count: u32, flag: u8, total: u64 }

export struct Cell align(64) { hits: u64 }

packed struct Frame align(4) { tag: u8, count: u32 }

struct Pair { first: Tight, second: Tight }

export fn loose_total(p: *Loose) -> u64
{
	return p.total;
}

export fn tight_total(p: *Tight) -> u64
{
	return p.total;
}

export fn bump(c: *Cell)
{
	c.hits = c.hits +% 1;
}

fn main() -> int
{
	let l = Loose { tag: 1, count: 2, flag: 3, total: 4 };
	let t = Tight { tag: 1, count: 2, flag: 3, total: 4 };
	let c = Cell { hits: 0 };
	bump(&c);
	let at = &t.total;
	*at = 5;
	io.println(f"totals {loose_total(&l)} {tight_total(&t)}, hits {c.hits}");
	io.println(f"sizes: Loose {size_of(Loose)}, Tight {size_of(Tight)}, Cell {size_of(Cell)}, Frame {size_of(Frame)}, Pair {size_of(Pair)}");
	return 0;
}
```

```text output
totals 4 5, hits 1
sizes: Loose 24, Tight 14, Cell 64, Frame 8, Pair 28
```

`&t.total` is a `*u64` to byte 6 of the struct, an address that is no multiple of 8. The write through it works on all six targets, whose processors read and write an integer at any address.

The checker refuses each of the following.

```anti refused
//! error: an alignment is a power of two
struct Cell align(24) { hits: u64 }
```

```anti refused
//! error: unknown name `width`
struct Cell align(width) { hits: u64 }
```

```anti refused
//! error: `packed` stands on a `struct` or a `union`
packed enum Mode { Read, Write }
```

An `align(N)` below the alignment that the fields give is refused by the back end, once it has laid the struct out for the target. `struct Low align(2) { a: u64 }` ends the build with this message.

```text
antic: `low.Low` has align(2), below its alignment 8 on linux-x86_64
```

### How antic builds it

`packed` and `align(N)` are two marks on the type in the IR, and the layout reads them.

```ir excerpt=wire target=linux-x86_64 mode=release
type wire.Loose = struct { tag: i8, count: i32, flag: i8, total: i64 }
type wire.Tight = packed struct { tag: i8, count: i32, flag: i8, total: i64 }
type wire.Cell = struct align(64) { hits: i64 }
type wire.Frame = packed struct align(4) { tag: i8, count: i32 }
```

For a packed type the layout gives every field the alignment 1. For `align(N)` it takes `N` as the alignment when `N` is larger than what the fields give, and rounds the size up to it.

```llvm excerpt=wire target=linux-x86_64 mode=dev
define internal noundef i64 @loose_total(ptr noundef nonnull dereferenceable(24) %p0) #0 {
...
  %v1 = getelementptr inbounds i8, ptr %v0, i64 16
...
define internal noundef i64 @tight_total(ptr noundef nonnull dereferenceable(14) %p0) #0 {
...
  %v1 = getelementptr inbounds i8, ptr %v0, i64 6
...
  %v3 = load i64, ptr %v2, align 8
```

`total` stands at offset 16 of `Loose` and at offset 6 of `Tight`. The two functions differ in that number and in the size of the struct, 24 and 14. The `load` of the packed field carries `align 8`, the alignment of a `u64`, although byte 6 of a struct of alignment 1 has no such alignment.

```llvm excerpt=wire target=linux-x86_64 mode=dev
define hidden noundef i64 @wire.main() noinline #0 {
...
  %s0 = alloca [24 x i8], align 8
  %s1 = alloca [14 x i8], align 1
  %s2 = alloca [64 x i8], align 64
```

The three slots are `l`, `t` and `c`. The `Tight` is 14 bytes at any address, and the `Cell` is 64 bytes at a multiple of 64, and `main` aligns its frame to 64 on entry for it.

```asm excerpt=wire target=linux-x86_64 mode=release
<loose_total>:
movq 0x10(%rdi), %rax
retq
...
<tight_total>:
movq 0x6(%rdi), %rax
retq
```

Both reads are one `movq`. On arm64 the aligned read is `ldr x0, [x0, #0x10]` and the packed one is `ldur x0, [x0, #0x6]`. The second is the form of the load that takes an offset that is no multiple of 8.

Where it lives: `item_level` and `struct_item` of `src/antic/parser_item.c` read the two words. `compute` of `src/antic/layout.c` applies `t->packed` and `t->align`. `src/antic/header.c` writes `#pragma pack(push, 1)` around a packed type in the C header. The `align(N)` of a struct or a union that is not packed is `ANTI_ALIGNAS(N)` on its first field, a macro that the header defines as `_Alignas(n)` for C and `alignas(n)` for C++. A `#pragma pack` caps such an `_Alignas`, so the `align(N)` of a packed type stands on the type itself as `ANTI_ALIGNED(N)`, which is `__attribute__((aligned(n)))`, or `__declspec(align(n))` for MSVC. `aligned_on_type` of the same file decides between the two.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes of `Loose` | 24 | 24 |
| Bytes of `Tight`, the same fields packed | 14 | 14 |
| Bytes of `Cell`, 8 bytes of fields at `align(64)` | 64 | 64 |
| A read of a packed field | one load, the same count as an aligned one | one instruction on x86-64 and arm64 |
| A frame that holds an `align(64)` local | realigned on entry, `andq $-0x40, %rsp` | the same while the local stays in memory |
| Heap allocations, calls into the runtime | 0 | 0 |
| Checks inserted | none | none |

`packed` saves 10 of 24 bytes here and costs no instruction. A read that crosses a cache line or a page is slower on the processor, which no count of instructions shows. `align(64)` gives a value a cache line of its own and costs 56 bytes per value.

### Pitfalls

For a Java programmer:

- The layout is part of the type. Adding `packed` changes the bytes a file or a socket sees.

For a C programmer:

- `packed` is a word of the declaration, written before `struct`. `align(N)` follows the name.
- `&t.total` of a packed struct compiles without a warning and gives an ordinary `*u64`. A C compiler warns about the same address.
- An `align(N)` below the natural alignment is an error, as `_Alignas` is in C, and it comes from the back end, without a line number.

For a C++ programmer:

- `align(N)` is `alignas(N)` on the type. A single field takes no `align`.
- `packed` and `align(N)` stand on a struct or a union, not on a class. A class that needs an alignment holds a struct that has it.

## Unions and bitfields

### In short

The fields of a union share the same bytes, so you can write a value as one type and read it as another. A bitfield is a field of a few bits, and more of them share one number. Both serve C libraries and file formats.

A FAT disk stores a date in 16 bits: five for the day, four for the month and seven for the years since 1980.

```anti
//! name: disk_date
import anti.io;

struct Date { day: u16 : 5, month: u16 : 4, year: u16 : 7 }

union Stamp { number: u16, date: Date }

fn main() -> int
{
	let read = Stamp { number: 0x5D97 };
	let d = read.date;
	io.println(f"{d.year as int + 1980}-{d.month:02}-{d.day:02}");

	d.day = 24;
	let write = Stamp { date: d };
	io.println(f"next day 0x{write.number:04x}, {size_of(Stamp)} bytes");
	return 0;
}
```

```text output
2026-12-23
next day 0x5d98, 2 bytes
```

The union turns the number into a `Date` and back, and the bitfields do the shifts and the masks for you.

A union does not know which field you wrote last. Where the program has to know, put an enum beside the union in a struct. Use ordinary fields wherever a few bytes more do no harm.

Cost: a union is as large as its largest field, and reading one is one read of memory. Reading a bitfield takes about three instructions and writing one about five. A dev build also tests that a written value fits.

### What you know

A `union` of C and C++ overlays its members at offset 0, and nothing records which member was written last. A bitfield packs small integers into one storage unit. The C standard leaves the order and the unit to the compiler, and the ABI of each platform fixes both. Java has neither. A Java program packs bits by hand with shifts and masks.

### The feature

`union` declares fields that share their bytes. Its size is the size of its largest field, rounded up to its alignment. A literal names exactly one field. Reading any field reads the bytes as that type, whatever was written.

A union has no `==` and no `hash`, since no field says which bytes hold the value. It takes no `operator fn` either, so a program compares the field it means. A struct with a union field has no default `==` and no default `hash`, and gives its own.

A union holds fields alone, so `w.low()` names no function of it and is refused with `` `Word` has no field `low` ``. `low(w)` is the call.

```anti
//! name: wordeq
import anti.io;

union Word { whole: u64, halves: [2]u32 }

struct Cell
{
	w: Word,
	n: int,

	operator fn eq(self, o: Cell) -> bool
	{
		return self.w.whole == o.w.whole && self.n == o.n;
	}
}

fn main() -> int
{
	let a = Word { whole: 5 };
	let b = Word { halves: [5, 0] };
	let c = Cell { w: a, n: 1 };
	let d = Cell { w: b, n: 1 };
	io.println(f"words {a.whole == b.whole}, cells {c == d}");
	return 0;
}
```

```text output
words true, cells true
```

The two words are written through different fields and hold the same 8 bytes on a little-endian target, which all six are.

A bitfield is a field with a width in bits after its type, `kind: u8 : 4`. The type is an integer of a fixed width, and its signedness decides how a read widens. The width is from 1 to the bits of the type.

- A read gives a value of the field's type. `mid: i32 : 5` holds -16 to 15 and reads as an `i32`.
- A write takes a value that fits the width. A constant that does not fit is refused, in a write, in a literal and in the default of a field. A dev build stops a write, a compound assignment and a literal whose value does not fit, as it stops a narrowing `as`. A release build keeps the low bits of the value.
- `+%=`, `-%=` and `*%=` wrap at the width of the field. None of them is checked.
- A bitfield has no address. `&h.kind` is refused.
- `_: u32 : 0` is the zero-width bitfield of C. It ends the unit, so the next field starts at the next multiple of the alignment of its type. The name `_` names nothing, and no literal mentions it.
- A struct and a union hold bitfields, and a class holds none. A union holds no zero-width one.

```anti
//! name: bits
import anti.io;

export struct Header { kind: u8 : 4, mode: u8 : 4, _: u32 : 0, length: u32 }

export struct Bits { low: u32 : 3, mid: i32 : 5, high: u32 : 24, last: u32 : 1 }

export union Word { whole: u64, halves: [2]u32, small: [8]u8 }

struct Wide { a: u8 : 3, b: u16 : 10, c: u8 }

union Odd { a: u8, b: [3]u8 }

export fn mid(b: *Bits) -> i32
{
	return b.mid;
}

export fn set_mid(b: *Bits, v: i32)
{
	b.mid = v;
}

export fn high_half(w: *Word) -> u32
{
	return w.halves[1];
}

export fn wide_size() -> int
{
	return size_of(Wide);
}

fn main() -> int
{
	let h = Header { kind: 9, mode: 2, length: 7 };
	h.kind = 15;
	let b = Bits { low: 7, mid: -3, high: 1000, last: 1 };
	let before = mid(&b);
	set_mid(&b, -11);
	let w = Word { whole: 0x0000000100000002 };
	io.println(f"kind {h.kind}, mode {h.mode}, mid {before} {mid(&b)}, high {b.high}, halves {w.halves[0]} {high_half(&w)}, byte {w.small[0]}");
	io.println(f"sizes: Header {size_of(Header)}, Bits {size_of(Bits)}, Wide {wide_size()}, Word {size_of(Word)}, Odd {size_of(Odd)}");
	return 0;
}
```

```text output
kind 15, mode 2, mid -3 -11, high 1000, halves 2 1, byte 2
sizes: Header 8, Bits 8, Wide 4, Word 8, Odd 3
```

```text output windows
kind 15, mode 2, mid -3 -11, high 1000, halves 2 1, byte 2
sizes: Header 8, Bits 8, Wide 6, Word 8, Odd 3
```

`h.kind = 15` is the largest value of four bits, and `h.kind = 16` is refused with `` `16` does not fit the 4 bits of `kind` ``. `set_mid(&b, -11)` stores the five bits `10101`. A dev build stops `set_mid(&b, 21)`, whose five low bits are the same, with `value out of range for the 5 bits of mid: value 21`. `Bits` holds 33 bits: the first three fields fill one `u32`, and `last` starts a second one.

The checker refuses each of the following.

```anti refused
//! error: a bitfield of `u8` has 1 to 8 bits
struct Flags { kind: u8 : 9 }
```

```anti refused
//! error: a bitfield has a sized integer type, found `bool`
struct Flags { ready: bool : 1 }
```

```anti refused
//! error: a bitfield has no address
struct Flags { kind: u8 : 3 }

fn kind_of(f: *Flags) -> *u8
{
	return &f.kind;
}
```

```anti refused
//! error: the field `_` is a zero-width bitfield, written `_: T : 0`
struct Flags { _: u32 : 3, kind: u8 }
```

```anti refused
//! error: a literal of union `Word` names exactly one field
union Word { whole: u64, halves: [2]u32 }

fn both() -> Word
{
	return Word { whole: 1, halves: [1, 2] };
}
```

```anti refused
//! error: a union holds no zero-width bitfield
union Word { whole: u64, _: u32 : 0, half: u32 }
```

```anti refused
//! error: `==` is not defined on `Word`
union Word { whole: u64, halves: [2]u32 }

fn same(a: Word, b: Word) -> bool
{
	return a == b;
}
```

### How antic builds it

A union is an aggregate of the IR whose fields all have offset 0, and a bitfield is a field with a width and a signedness.

```ir excerpt=bits target=linux-x86_64 mode=release
type bits.Bits = struct { low: i32 : 3 zeroext, mid: i32 : 5 signext, high: i32 : 24 zeroext, last: i32 : 1 zeroext }
...
type bits.Word = union { whole: i64, halves: [2]u32, small: [8]byte }
type bits.Header = struct { kind: i8 : 4 zeroext, mode: i8 : 4 zeroext, _: i32 : 0, length: i32 }
```

The layout gives each bitfield a position in bits. The unit of a bitfield is the integer of 1, 2, 4 or 8 bytes that holds all its bits, starting at the byte of its first bit. An access loads the unit, and shifts and masks.

```llvm excerpt=bits target=linux-x86_64 mode=dev
define internal noundef i32 @mid(ptr noundef nonnull dereferenceable(8) %p0) #0 {
...
  %v1 = load i8, ptr %v0, align 1
  %v2 = ashr i8 %v1, 3
  %v3 = sext i8 %v2 to i32
...
define internal void @set_mid(ptr noundef nonnull dereferenceable(8) %p0, i32 noundef %p1) #0 {
...
  %v1 = add i32 %v0, 16
...
  %v3 = icmp ult i32 %v2, 32
...
  %v13 = load i8, ptr %v12, align 1
  %v14 = trunc i32 %v11 to i8
  %v15 = and i8 %v14, 31
  %v16 = shl i8 %v15, 3
  %v17 = and i8 %v13, 7
  %v18 = or i8 %v17, %v16
  store i8 %v18, ptr %v12, align 1
```

`mid` takes bits 3 to 7 of the struct, which lie in its first byte, so its unit is an `i8`.

- The read loads the byte. `ashr i8 %v1, 3` moves the field to the bottom and fills from its sign bit, and `sext` widens it to the `i32` of the field's type. An unsigned field shifts with `lshr` and masks.
- The write of a dev build checks the value first. `add i32 %v0, 16` moves the range -16 to 15 of the field to 0 to 31, and `icmp ult i32 %v2, 32` holds both ends in one comparison. A value outside them branches to the block that calls `anti_rt_check_failed`.
- The write loads the byte and truncates the new value. `and i8 %v14, 31` keeps five bits and `shl` moves them into place. `and i8 %v13, 7` clears the field in the old byte, `or` joins the two and the `store` writes the byte back.

The write is a load and a store of the unit. Two threads that write two bitfields of one unit therefore race, as they do in C.

```asm excerpt=bits target=linux-x86_64 mode=release
<mid>:
movzbl (%rdi), %eax
sarb $0x3, %al
movsbl %al, %eax
retq
...
<set_mid>:
movzbl (%rdi), %eax
shlb $0x3, %sil
andb $0x7, %al
orb %sil, %al
movb %al, (%rdi)
retq
...
<high_half>:
movl 0x4(%rdi), %eax
retq
```

`set_mid` needs no mask of the new value, since the shift by 3 in a byte drops every bit above the fifth. `high_half` reads `w.halves[1]` of the union as one load at offset 4: a union costs nothing beyond the access to the field.

Linux and macOS follow the System V rule for bitfields. A field goes right after the one before it unless it would cross a boundary of its own type. Windows follows the MSVC rule. A field whose type has another size than the unit in use starts a new unit. `Wide` holds a `u8`, a `u16` and a `u8`, and the two rules disagree on it.

```llvm excerpt=bits target=linux-x86_64 mode=dev
define internal noundef i64 @wide_size() #0 {
b0:
  ret i64 4
```

```llvm excerpt=bits target=windows-x86_64 mode=dev
define dso_local noundef i64 @wide_size() #0
b0:
  ret i64 6
```

`size_of(Wide)` is a symbol in the IR, and the back end of each target writes its own number. Both sizes are what the C compiler of the platform gives the same declaration.

Where it lives: `compute` and `bit_unit` of `src/antic/layout.c`. `lower_place` of `src/antic/lower_place.c` marks a place as a bitfield, and `ir_bitload` and `ir_bitstore` of `src/antic/ir.c` are its two instructions. `bits` of `src/antic/llvm_emit_function.c` writes the shifts and masks.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes of a union | the largest field, rounded up to the alignment: `Word` 8, `Odd` 3 | the same |
| Bytes of bitfields | the bits, in units of the field types: `Header` 8, `Bits` 8, `Wide` 4, and 6 on Windows | the same |
| A read of a union field | one load | one instruction |
| A read of a bitfield | one load, one or two shifts or a mask, one widening | three instructions in `mid` |
| A write of a bitfield | one load, two masks, one shift, one `or`, one store | five instructions in `set_mid` |
| Heap allocations, calls into the runtime | 0 | 0 |
| Atomic operations and locks | 0, the write is not atomic | 0 |
| Checks inserted | one comparison and one branch per write of a value that is no constant | none, a write truncates |

The choice among the forms that share or pack bytes:

- A union reads the same bytes as another type and costs nothing beyond the access. It suits a C layout and the reinterpretation of bytes, as `Word` shows.
- A bitfield saves bytes and costs three instructions per read and five per write in place of one. Its write is a load and a store of the whole unit, so two threads cannot write two bitfields of one unit. A field written often, or by more than one thread, is a plain field of its own width.
- A set of flags whose count is known at run time alone is a `Set<int>` of [chapter 16]({{% relref "16-collections" %}}).

### Pitfalls

For a Java programmer:

- A union does not know which field it holds.
- A write to a bitfield of a value that does not fit stops a dev build. A release build drops the bits that do not fit and reports nothing.

For a C programmer:

- The zero-width bitfield has a name, `_`. C leaves it unnamed.
- `bool` and an enum are no types of a bitfield. The field is a sized integer, and the program compares it with 0.
- A literal of a union names one field. It cannot be left empty.

For a C++ programmer:

- A union holds plain data. An object of a class is refused as a field, so no member ever needs a destructor.
- The layout of bitfields on Windows is the layout of MSVC, and it differs from Linux and macOS for fields of mixed types.

## Enums

### In short

An enum names a fixed set of choices, such as the states of an order. A variable of that type holds one of them. The compiler knows the whole set, so a `switch` that forgets a value does not compile.

```anti
//! name: orders
import anti.io;

enum State
{
	Placed,
	Paid,
	Sent,

	fn next(self) -> ?State
	{
		switch *self {
			State.Placed => return State.Paid,
			State.Paid => return State.Sent,
			State.Sent => return none,
		}
	}
}

fn main() -> int
{
	let state: ?State = State.Placed;
	while state != none do {
		io.println(f"order is {state}");
		state = state.next();
	}
	return 0;
}
```

```text output
order is Placed
order is Paid
order is Sent
```

`self` is a pointer to the value and `*self` is the value, so the `switch` tests `*self`. You write a value with its type, `State.Paid`. In a text it shows as its name. If you add `Returned` to the enum, the compiler points at the `switch` until you say what comes next.

Use an enum in place of numbers or texts that stand for a choice. A set that grows while the program runs is no enum but a list or a map.

Cost: an enum is one integer, 4 bytes unless you name a smaller type as in `enum State: u8`. A comparison is one compare. A `switch` compares the value with each arm in turn, and a release build may use a table.

### What you know

An `enum` of C is an `int` with names, and any integer converts to it without a test. C++ adds `enum class`, whose values are scoped and convert only by a cast. An enum of Java is a class with one object per value, with fields and methods of its own.

### The feature

`enum` declares a named integer type and its values.

- The values count from 0. A value without `=` is one more than the value before it.
- The constant expression after `=` may name the values before it by their bare names, as numbers of the underlying type: `All = Read | Write`. A value named there that stands later, or the value itself, is refused, so no cycle forms.
- The underlying type follows the name after a colon, `enum Mode: u8`. Without one it is `c.int`. Every value fits the underlying type.
- A value is written with its type, `Kind.Circle`, and is a constant expression.
- `==` and `!=` compare two values of one enum. `<` and the other order comparisons are refused.
- `as` converts an enum to a number and an integer to an enum. A float and a value of another enum are refused, and the program converts them through an integer, `x as int as Mode`. A dev build tests a conversion to an enum against the declared values. Any other number ends the program with `value not declared by Mode`. A release build does not test.
- `switch` takes an enum. Its arms name the values with their type, and a `switch` without `else` covers every value.
- `k.hash()` hashes the value as its integer.
- `f"{k}"` writes the name of the value, `Circle`. Of two values that share a number it writes the first name, and it writes the number for a value that no name stands for. The text of a `List`, a `Map` or a `Set` of an enum does the same: `[Circle, Square]`. In a release build this holds for a number between the smallest and the largest declared one. For any other number the text is not defined.
- An enum without values compiles and has the size of `c.int`.
- Two values may share a number, `Ok = 0, Success = 0`. They are then equal, and a `switch` refuses two arms that name them both.
- The value after `=` is a constant of the underlying type. A value computed from `size_of` is refused, and so is a conversion `n as E`, which is no constant expression, in a value and in a `const`.
- An enum is declared at module level. No body of a class or a struct and no function holds one.

An enum body takes functions and constants after its values. A function there takes `self`, a pointer to the enum, and `s.rank()` passes `&s`. A constant is `Speed.LIMIT`. Both are private to the module unless they are `pub`, and neither changes the size of the enum.

The call needs a value that stands in memory, since it passes the address. `Speed.Fast.rank()` is refused, so put the value into a variable first.

```anti
//! name: speeds
import anti.io;

enum Empty { }

enum Code: u8 { Ok = 0, Success = 0, Failed = 1 }

enum Speed
{
	Fast,
	Slow,

	fn rank(self) -> int
	{
		if *self == Speed.Fast {
			return 1;
		}
		return 2;
	}

	const LIMIT: int = 3;
}

fn main() -> int
{
	let s = Speed.Slow;
	io.println(f"empty {size_of(Empty)}, same {Code.Ok == Code.Success}, rank {s.rank()}, limit {Speed.LIMIT}, speed {size_of(Speed)}");
	return 0;
}
```

```text output
empty 4, same true, rank 2, limit 3, speed 4
```

```anti
//! name: kinds
import anti.io;
import anti.text;

export enum Kind { Circle, Square, Empty }

export enum Mode: u8 { Read = 1, Write = 2, Both }

enum Level: i16 { Low = -1, Mid, High = 100 }

export fn next(k: Kind) -> Kind
{
	switch k {
		Kind.Circle => { return Kind.Square; },
		Kind.Square => { return Kind.Empty; },
		Kind.Empty => { return Kind.Circle; },
	}
}

export fn writes(m: Mode) -> bool
{
	return m == Mode.Write || m == Mode.Both;
}

export fn mode_of(n: int) -> Mode
{
	return n as Mode;
}

fn main() -> int
{
	let k = next(Kind.Square);
	let m = mode_of(3);
	let l = Level.Mid;
	io.println(f"kind {k as int}, mode {m as int}, writes {writes(m)} {writes(Mode.Read)}, level {l as int} {Level.High as int}, same {k == Kind.Empty}, hash {k.hash() == Kind.Empty.hash()}");
	io.println(f"sizes: Kind {size_of(Kind)}, Mode {size_of(Mode)}, Level {size_of(Level)}");
	return 0;
}
```
```text output
kind 2, mode 3, writes true false, level 0 100, same true, hash true
sizes: Kind 4, Mode 1, Level 2
```

`Both` follows `Write` and is 3. `Mid` follows `Low` and is 0.

The checker refuses each of the following.

```anti refused
//! error: expected `int`, found `Kind`
enum Kind { Circle, Square }

fn number(k: Kind) -> int
{
	return k;
}
```

```anti refused
//! error: expected `Kind`, found an integer literal
enum Kind { Circle, Square }

fn first() -> Kind
{
	let k: Kind = 0;
	return k;
}
```

```anti refused
//! error: `<` needs numeric, `char` or `str` operands, found `Kind`
enum Kind { Circle, Square }

fn before(a: Kind, b: Kind) -> bool
{
	return a < b;
}
```

```anti refused
//! error: the operands of `==` have the types `Kind` and `Mode`
enum Kind { Circle, Square }

enum Mode { Read, Write }

fn mixed(k: Kind) -> bool
{
	return k == Mode.Read;
}
```

```anti refused
//! error: the `switch` misses `Kind.Square`
enum Kind { Circle, Square }

fn sides(k: Kind) -> int
{
	switch k {
		Kind.Circle => { return 0; },
	}
	return 4;
}
```

```anti refused
//! error: `300` does not fit `u8`
enum Mode: u8 { Read = 300 }
```

```anti refused
//! error: the underlying type of an enum is an integer type, found `f32`
enum Mode: f32 { Read }
```

```anti refused
//! error: enum `Kind` has two values named `Circle`
enum Kind { Circle, Circle }
```

```anti refused
//! error: this value already has an arm
enum Code { Ok = 0, Success = 0, Failed = 1 }

fn number(c: Code) -> int
{
	switch c {
		Code.Ok => { return 0; },
		Code.Success => { return 1; },
		Code.Failed => { return 2; },
	}
}
```

```anti refused
//! error: a value of an enum is a constant, not a value computed from `size_of`
enum Size: i64 { Small = size_of(int) as i64 }
```

```anti refused
//! error: a conversion to an enum is not a constant expression
enum Mode { Read, Write }

const DEFAULT: Mode = 1 as Mode;
```

```anti refused
//! error: `Speed` has no function `rank`
enum Speed
{
	Fast,
	Slow,
}

fn rank(s: *Speed) -> int { return 1; }

fn rank_of(s: Speed) -> int
{
	return s.rank();
}
```

### How antic builds it

An enum is its underlying integer from lowering on. The IR has no enum type, and a value is a constant. What remains of the type is the range of its values, which antic hands to LLVM.

```llvm excerpt=kinds target=linux-x86_64 mode=dev
define internal noundef zeroext range(i8 0, 4) i8 @mode_of(i64 noundef %p0) #0 {
...
  %v1 = icmp eq i64 %v0, 1
...
  %v4 = icmp eq i64 %v3, 2
...
  %v10 = icmp eq i64 %v9, 3
...
  br i1 %v16, label %b2, label %b1
```

- The result of `mode_of` is an `i8` with `range(i8 0, 4)`: the optimizer may assume a `Mode` is below 4.
- The three `icmp` are the dev check of `n as Mode`, one compare per declared value. The branch goes to `b1` when none matched, which calls `anti_rt_check_failed` with the text `value not declared by Mode`.

```asm excerpt=kinds target=linux-x86_64 mode=release
<next>:
testl %edi, %edi
je 0xf <next+0xf>
cmpl $0x1, %edi
jne 0x15 <next+0x15>
movl $0x2, %eax
retq
...
<writes>:
andb $-0x2, %dil
cmpb $0x2, %dil
sete %al
retq
...
<mode_of>:
movq %rdi, %rax
retq
```

`next` is the `switch` over `Kind`. Its arms name every value and each returns, so the `switch` ends the path of the function and no `return` follows it. antic writes a chain of compares and marks the path after the last one as never reached, so `opt` keeps two compares: a value that is neither `Circle` nor `Square` is `Empty`. `writes` tests two values with one mask and one compare. `mode_of` of a release build returns its argument: the conversion is free and unchecked.

The C header of a library writes an exported enum as an `enum` of C, for the names. A struct field or a parameter of that type is the integer itself, `int32_t` for a `Kind` and `uint8_t` for a `Mode`, since C gives no size to an `enum`. A `pub` function of the enum body goes into the header under a name such as `Mode_rank`.

A function of an enum body is an ordinary function of the module whose `self` points at the integer.

```ir excerpt=speeds target=linux-x86_64 mode=release
fn speeds.Speed.rank(%0: ptr nonnull deref(size_of i32)) -> i64 {
b0:
    %1 = load i32 %0 range 0, 2 !type i32
    %2 = eq i8 %1, 0
...
    %17 = call i64 @speeds.Speed.rank(%0)
```

- `deref(size_of i32)` is the size of `c.int`, the underlying type of `Speed`. The load carries the range of the two values.
- `s.rank()` is a direct call with `&s`, which `opt` may inline, and the constant `LIMIT` is a number in place.

The names of the values are no part of the type. An `f"{k}"` carries them as one constant text, such as `0=Circle;1=Square;2=Empty;`. It calls `Format.name` of `anti.lang`, which searches the text for the number and writes the name after it. An enum over an unsigned type goes to `Format.natural_name`, which takes a `u64`. The text of a collection finds the names in a descriptor of the enum, with a record of 48 bytes per name. `anti.json` has the names as well. A release build of a program that needs none of the three holds no names.

Where it lives: `sema_declare_enums` of `src/antic/sema_declare.c` gives each value its number. `enum_check` of `src/antic/lower_check.c` writes the dev check, and `lower_switch` of `src/antic/lower_stmt.c` the chain of compares.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes of an enum | its underlying type: `Kind` 4, `Mode` 1, `Level` 2 | the same |
| A value | a constant | a constant |
| `a == b` | one integer compare | the same |
| Enum to number with `as` | a widening or nothing | the same |
| Number to enum with `as` | one compare per declared value and a branch | nothing |
| A `switch` over an enum | one compare per arm, in the order written | a table or a compare tree, as `opt` chooses |
| `f"{k}"` | one direct call that searches the names in order, and one constant text of `<number>=<name>;` per value | the same |
| An enum in the text of a collection | a descriptor of 80 bytes, and 48 bytes and the name per value | the same |
| Heap allocations | 0 | 0 |
| Calls into the runtime | 0 on the passing path | 0 |
| Checks inserted | the test of `as` to an enum | none |

A release build trusts a number converted to an enum. A value outside the declared ones then breaks the `range` that LLVM was told, which is undefined behaviour.

The choice among the forms that name a set of values:

- An enum is its underlying integer: one byte for `Mode`, a compare for `==`, and a `switch` that the checker holds complete. It is the form for a closed set of states without data.
- A `const` of an integer type names a number without a type of its own. It suits flags that the program combines with `|`, where an enum value of a combination would be a value of its own.

### Pitfalls

For a Java programmer:

- An enum is an integer. It has no fields and no `values()`. Its functions and constants stand in its body and add no bytes to a value.
- `switch` over an enum writes `Kind.Circle` in its arms, with the type.

For a C programmer:

- An enum does not convert to `int` on its own, and an integer does not convert to an enum. Both directions take `as`.
- The default underlying type is `c.int`, as in C. `enum Mode: u8` makes it one byte.
- Two enums are two types, and `==` between them is refused.

For a C++ programmer:

- Every enum is scoped, as `enum class` is.
- A dev build checks `n as Mode`. A release build checks nothing, as a `static_cast` to an enum checks nothing.
