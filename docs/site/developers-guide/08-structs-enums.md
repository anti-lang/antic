---
title: "Structs and enums"
description: "How to group values with a struct, how a struct is stored in memory, how to control its bytes, and how to name a fixed set of choices with an enum."
summary: "How to group values with a struct, and how a struct is stored in memory. How to control the bytes with `packed`, `align`, unions and bitfields. How to name a fixed set of choices with an enum. Each section shows how the compiler does it and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 80
tags: [compilers, programming-languages]
keywords: [structs, memory layout, packed, alignment, unions, bitfields, enums]
---

Most programs need types of their own, such as an order, a point on a map, or the state of a machine. With a struct you group values that belong together. With an enum you give names to a fixed set of choices. This chapter describes both. It also shows how to control the exact bytes of a struct, which you need for a file format or a C library.

Each section starts with a part called "In short". It says what the feature is for, shows a small program and tells what the feature costs. If you are learning the language, read this part of [Structs](#structs) and [Enums](#enums) first. The two sections between them are for programs that need control over every byte. The other parts contain every rule, what the compiler makes of your code, and the exact cost.

| You want to | Section |
|---|---|
| group values that belong together | [Structs](#structs) |
| follow a file format byte for byte, or store data at an address that is a multiple of some number | [Controlling the layout with packed and align](#controlling-the-layout-with-packed-and-align) |
| read the same bytes as two different types, or store fields of a few bits | [Unions and bitfields](#unions-and-bitfields) |
| name a fixed set of choices | [Enums](#enums) |

Three rules apply to the whole chapter.

- On every target, a struct is stored in memory in the same way as in C. The fields come in the order in which you write them. `packed`, `align(N)`, unions and bitfields change this layout as they do in C.
- An enum is stored as one integer.
- These types contain no hidden data. When you assign one, its bytes are copied.

Use a class for something that must not be copied, or that needs code when it is made or destroyed. [Chapter 9]({{% relref "09-classes" %}}) describes classes.

## Structs

### In short

A struct groups values under one name. Each value in it is called a field, and has its own name. A struct is a plain value, like a number: if you assign it or pass it to a function, you get a copy. A struct can also have functions, which you call with a dot.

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

The program calculates the price of each item and the total. The first item does not mention `count`, so it gets the default value 1. `item.total()` calls the function `total` for that item.

`more` is a copy of the second item. The program changes `more.count` to 10, but the item in the array still has 6.

If a function must change your struct, give it a pointer of type `*Item`. The functions inside the struct get such a pointer as `self`. A line such as `self.count += 1;` in one of them therefore changes the item itself, and not a copy.

Which type should you use to group values?

- Use a struct for data.
- Use a class for something that is more than its data, such as an open file, or an object that extends another class. You also need a class if one of the fields is an object of a class, because a struct cannot contain one. `List` and `Map` are classes, so a type with a list in it must be a class.
- Use a tuple for two results that need no names.

Cost: a struct takes the bytes of its fields. There can also be unused bytes between them, called padding, in the same places as in C. An `Item` is 32 bytes. A copy copies those bytes. No heap memory is reserved.

### Compared with Java, C and C++

In C, a `struct` contains its fields in order, with padding where a field needs it, and `=` copies the bytes. C++ uses the same layout, and adds functions, constructors and access levels such as `private`. In C you cannot compare two structs with `==`. In C++ you can only do so after the program has declared the operator.

In Java, an object of a class is always on the heap, and you use it through a reference. It has a header before its fields, and the virtual machine chooses the order of the fields.

### All the rules

A struct contains fields first, and then functions and constants. A field is a name and a type. You separate the fields with commas, and you may write a comma after the last one.

To make a struct, you write a literal: the name of the type and the values of its fields, such as `Point { x: 3, y: 4 }`.

- **Access**: Code that can use the struct can read and write all its fields, so you never write `pub` before a field. A function or a constant in the struct can only be used inside its module, unless you write `pub` before it.
- **Default values**: A field can have a default value, as in `w: int = 1`. It must be a constant. In a literal you must name every field without a default value, in any order. A field that you leave out gets its default value.
- **Functions**: A function with the parameter `self` gets a pointer to the struct. A function without `self` belongs to the type, and you call it as `Rect.unit()`. A struct cannot have `construct`, `destruct` or `inherits`. These are for classes, see [chapter 9]({{% relref "09-classes" %}}).
- **Interfaces**: A struct can name interfaces after `implements`, and must then contain their functions. [Chapter 9]({{% relref "09-classes#interfaces" %}}) shows how.
- **Names**: Two structs with the same fields but different names are two different types. The compiler does not convert one to the other.
- **Structs in structs**: If a field is another struct, its bytes are stored inside the outer struct. A struct cannot contain itself, because its size would then have no limit. It can contain a pointer to its own type, as in `next: ?*Node`.
- **Other modules**: If a struct comes from another module, write the module before its name: `geo.Rect { x: 0.0, y: 0.0, w: 1.0, h: 1.0 }`.

A struct is copied when you write `let copy = r;`, when you pass it to a function, and when a function returns it. A function that must change the struct of its caller takes a pointer, such as `*Rect`. A struct cannot contain an object of a class, so it cannot contain a collection either. [Chapter 11]({{% relref "11-ownership" %}}) explains this rule.

`r.area()` calls the function `area` that is written inside `Rect`, with `&r` as `self`. If `area` is written outside the struct, you call it as `area(&r)`. The form `r.area()` does not work then.

A field can also contain a function. `c.step(5)` then calls the function that is stored in the field. The next program has such a field, and also an ordinary function with the same name.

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

`c.step(5)` calls `twice`, which is stored in the field, and returns 10. `step(&c, 5)` calls the function `step`, which returns 1 + 5 * 100.

`==` and `!=` compare two structs field by field. How a field is compared depends on its type:

- a number by its value
- a `str` by the bytes of its text
- a pointer by its address
- a struct inside the struct by its own fields, with these same rules

A union cannot be compared with `==`, so a struct that contains a union cannot either, unless you write the comparison yourself. The part "Order and equality" of [chapter 16]({{% relref "16-collections" %}}) gives the rule for every type.

`x.hash()` calculates a value of type `u64` from the same fields, in the same order. This value is called a hash, and a hash table uses it to find a value quickly. Two structs that are equal have the same hash.

`<` does not work for a struct by default. You can declare it, or replace a default operator, with an `operator fn` inside the struct. The section on operators of [chapter 9]({{% relref "09-classes" %}}) shows how. If you declare `operator fn lt`, then `>`, `<=` and `>=` work as well.

If you declare `eq` but not `hash`, the struct has no hash. The default hash uses every field, so it could be different for two values that your `eq` calls equal.

Be careful when you call `hash` on a pointer. If the struct declares its own `hash`, `p.hash()` calls it. For any other struct, `p.hash()` calculates the hash of the address. Write `(*p).hash()` for the hash of the fields.

`size_of(T)` is the number of bytes of a type on the target, including padding.

`export struct` writes the struct into the C header of a library. A function in the struct is written there too if it is `pub`. Its name in C consists of the name of the struct and its own name. For example, `pub fn area(self)` of an exported `Rect` becomes `Rect_area(Rect *self)`. An `export fn` can only use exported types for its parameters and its result.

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

The first three areas are 8 * 4, 10 * 4 and 1 * 4. `widen` gets a copy of `r` and returns a new struct, so `r` does not change. `a` and `b` are equal although their literals name the fields in a different order. Two values that are equal have the same hash, so the comparison of the hashes gives `true` too. `put` copies `m` to `n`, so `total` is 3. The last value, 5, is the field `x` of the `Point` inside `l`.

The fields of `Mixed` need 16 bytes, but the struct has 32. The reason is alignment. A processor reads a number best at an address that is a multiple of its size. This size is called the alignment of the number: 4 for a `u32` and 8 for an `i64`. The compiler therefore leaves unused bytes between some fields:

- 3 bytes after `tag`, so that `count` starts at byte 4
- 7 bytes after `flag`, so that `total` starts at byte 16
- 6 bytes after `last`, so that the size is a multiple of 8

The compiler does not accept the following programs. The first line of each shows the message.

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

### How the compiler implements it

The next excerpts show what the compiler makes of the program `rects`. The first is the IR of antic. IR stands for intermediate representation: the form in which the compiler keeps your program between the source code and the machine code. `i64` is an integer of 64 bits, and `ptr` is an address. Values have names such as `%1`. Lines with `...` are places where the excerpt leaves something out.

This IR contains no sizes of structs, because they can depend on the target. To read a field, the program needs the address of the struct plus the distance of the field from the start of the struct. That distance is called the offset. The IR contains the name `offset_of` for it, and the number is filled in later.

```ir excerpt=rects target=linux-x86_64 mode=release
type rects.Mixed = struct { tag: i8, count: i32, flag: i8, total: i64, last: i16 }
...
export fn rects.total(%0: ptr nonnull deref(size_of rects.Mixed)) -> i64 {
b0:
    %1 = ptradd inbounds %0, offset_of rects.Mixed.total
    %2 = load i64 %1 !type rects.Mixed.total
```

The first line describes the struct `Mixed`, with a type for each field. A `bool` is an `i8`, an integer of 8 bits. In the function `total`, `%0` is the pointer to the struct. `ptradd` adds the offset of the field `total` to it, and `load` reads the field. `size_of rects.Mixed` and `offset_of rects.Mixed.total` are the names that stand for numbers.

The back end, the last part of the compiler, then calculates these numbers with the rules of C for the target:

- Each field starts at the next address that is a multiple of its alignment.
- The alignment of the struct is the largest alignment of its fields.
- The size of the struct is rounded up to a multiple of its alignment.

The result is LLVM IR. That is the input of LLVM, the set of tools that antic uses to make machine code. It contains the numbers, and no struct types.

```llvm excerpt=rects target=linux-x86_64 mode=dev
define internal noundef i64 @total(ptr noundef nonnull dereferenceable(32) %p0) #0 {
...
  %v1 = getelementptr inbounds i8, ptr %v0, i64 16
...
  %v3 = load i64, ptr %v2, align 8
```

- `dereferenceable(32)` says that the pointer refers to 32 bytes that can be read. This is `size_of(Mixed)`.
- `getelementptr inbounds i8, ptr %v0, i64 16` calculates the address of `total`, which is 16 bytes after the start of the struct. The `i8` says that the 16 counts bytes.
- `load i64 ... align 8` reads the field. The alignment 8 comes from its type.

A local struct is a block of bytes in the stack frame, the part of the stack that a function uses for its local data. A literal fills these bytes field by field.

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

Each `alloca` reserves such a block. `%s0` is `r`, a `Rect` of 16 bytes. Its alignment is 4, because an `f32` has alignment 4. `%s5` is the `Line` and `%s6` is a `Mixed`, and both have alignment 8. For LLVM a struct is only such a row of bytes, `[N x i8]`, with an alignment. The `store` writes `8.0` into the field `w`. LLVM writes this number as its bits, `0x4020000000000000`.

To copy a struct, the compiler writes one `memcpy` with the size of the struct. For a small struct, LLVM turns this into a few instructions that move the bytes. For a large one it calls a function.

```llvm excerpt=rects target=linux-x86_64 mode=dev
define internal void @put(ptr noundef nonnull dereferenceable(32) %p0, ptr noundef nonnull dereferenceable(32) %p1) #0 {
...
  call void @llvm.memcpy.p0.p0.i64(ptr %v0, ptr %v1, i64 32, i1 false)
```

The next excerpt shows three functions in machine code for an x86-64 processor, from a release build. Names with `%`, such as `%rax`, are registers, the small storage places inside the processor.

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

- `total` reads the field with one instruction, at the offset `0x10`, which is 16.
- `same` is the default `==` of `Point`. It compares `x` first. If the two are different, it returns `false` at once. Otherwise it compares `y`.
- `put` copies the 32 bytes of a `Mixed` through one register, `ymm0`. Processors of the level x86-64-v3, which is the default, have these registers.

On arm64 the copy is one `ldp` and one `stp`, with two registers of 16 bytes. `total` is `ldr x0, [x0, #0x10]`.

The compiler writes the comparison directly at the place of the `==`. For numbers it calls no function. For a `str` field the program calls `anti_rt_same_bytes` of the runtime, which compares the bytes. For an array it runs a loop.

The code of the default hash is also written directly at the place of the call. `key` uses the last step of the hash function MurmurHash3, the finalizer, which mixes the bits of a number. It does this for each field, and then again for the result so far. That is four multiplications for each field. The hash uses no random start value. A number needs no function call. A `str` field needs one call of `anti_rt_hash_bytes`, which goes through the bytes of the text. An array needs a loop over its elements.

When you pass a struct to a function, it is passed in the way that C uses on the target, see [chapter 5]({{% relref "05-functions" %}}). On linux-x86_64, a `Rect` is passed and returned in two `xmm` registers. In LLVM IR this looks as follows: each `<2 x float>` contains two of the four fields.

```llvm excerpt=rects target=linux-x86_64 mode=dev
define hidden { <2 x float>, <2 x float> } @rects.widen(<2 x float> %p0.0, <2 x float> %p0.1, float noundef %p1) #0 {
```

The compiler also writes a descriptor for every struct of a module. A descriptor is a table with information about a type. It contains the name and the size, and a record for each field. That record contains the name, the offset and an id for the type. The descriptor has 80 bytes and the record of a field 48.

A struct does not contain a pointer to its descriptor. The descriptor is used, for example, to write the text of a collection. A `List` of a struct with the fields `x` and `y` is written as `[{"x": 1, "y": 2}]`. [Chapter 9]({{% relref "09-classes#asking-an-object-for-its-class" %}}) shows the descriptor in detail. A release build of `rects` contains none of the five descriptors, because nothing uses them.

In the source of the compiler: `compute` of `src/antic/layout.c` calculates the layout of every struct and union, and `layout_resolve` fills in `size_of` and `offset_of`. `lower_field_at`, `lower_field_offset` and `lower_literal_address` of `src/antic/lower.c` write the access to a field and the code of a literal. `lower_equals` of `src/antic/lower_eq.c` and `lower_hash` of `src/antic/lower_hash.c` write the default `==` and `hash`. `lower_struct_descriptor` of `src/antic/lower_desc.c` writes the descriptor.

### What it costs

In this table and the ones after it, `opt` is the optimizer of LLVM, which runs in a release build.

| What | In a dev build | In a release build |
|---|---|---|
| Bytes of a struct | the fields and the padding of C: `Rect` 16, `Mixed` 32, `Line` 48 | the same |
| Extra bytes besides those | 0 | 0 |
| Reading or writing a field | one load or store at a fixed offset | the same, one instruction |
| A literal | one store for each field | the same, or fewer if the compiler can combine them |
| A copy | the bytes are moved through registers if the struct is small, for example at 128 bytes. A call of `memcpy` if it is large, for example at 320 bytes | the same |
| `a == b` | one comparison and one branch for each number, a loop for an array, one call of the runtime for a `str` | the same |
| `a.hash()` | four multiplications for each number, a loop for an array. For a `str`, two multiplications and one call of the runtime | the same, so `key` has eight `imulq` for the two fields of `Point` |
| Heap memory | 0 | 0 |
| Calls into the runtime | 0, but one for each `str` field in `==` and in `hash` | the same |
| Checks added by the compiler | none for the struct. The operators on its fields still have their checks | none |
| Read-only data for each struct | in the object file: a descriptor of 80 bytes, a record of 168 bytes for `anti.json`, and 48 bytes for each field in both. In the program: only what is used | in the program: only what is used |

The padding is part of the cost, and you can make it smaller by changing the order of the fields. If you write the fields of `Mixed` in the order `total`, `count`, `last`, `tag`, `flag`, it has 16 bytes. The compiler never changes the order for you, because the layout must be the same as in C.

There are three ways to group values:

- A **struct** costs only the bytes of its fields and the padding. Use it for data that your program calculates with, for thousands of values in an array, and for data that you pass to C.
- An object of a **class** has 8 more bytes, for a pointer to a table. Making an object therefore needs one extra store. In return a class can have private fields, a base class, `construct` and `destruct`, and functions that an extending class can replace. [Chapter 9]({{% relref "09-classes" %}}) gives the cost of each. If your type needs none of these, use a struct.
- A **tuple** has the same layout as a struct with the same fields, but it has no name. Use it when a function returns two or three values and no other function needs a name for them. See [chapter 3]({{% relref "03-values" %}}).

### What to watch out for

For a Java programmer:

- A struct is a value. `let copy = r;` makes a second struct. If you change `copy`, `r` stays the same.
- `==` compares the fields, and not whether both are the same object. Two structs with equal fields are equal.
- A function in a struct gets `self` as a pointer. No other type can replace that function, so `r.area()` always calls the function of `Rect`.

For a C programmer:

- A literal must name every field that has no default value. A field that you forget is not set to zero, but gives a compiler error.
- `==` works on two structs and compares field by field. It never looks at the padding.
- Two structs with the same fields are two types, and you cannot convert the values with `as`. You can convert a pointer, as in `&a as *Extent`. [Chapter 12]({{% relref "12-memory" %}}) says what you may read through such a pointer.

For a C++ programmer:

- A struct has no constructor and no destructor. If your type needs one, make it a class.
- The default value of a field must be a constant. In C++ a default member initializer can be a constant too, but it does not have to be.
- You get `==` without declaring it. You never get `<` without declaring it.

## Controlling the layout with packed and align

### In short

A processor reads a number best at an address that is a multiple of its size. The compiler therefore leaves unused bytes between some fields, called padding. `packed` removes the padding. You need this when a file format or a network message says exactly which byte is where. `align(N)` does the opposite: it adds bytes, so that the whole value starts at an address that is a multiple of `N`.

The next program prints the bytes of a message header as they would be sent over a network.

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

The line with `[]byte { ... }` makes a slice, a view of the bytes of `h`. It consists of the address of the first byte and the number of bytes. `&h as *byte` is the address of `h`, used as a pointer to bytes. [Chapter 12]({{% relref "12-memory" %}}) describes this.

The first byte is `kind`. `length` starts directly after it, at byte 1. On all six targets the lowest byte of a number is stored first, so 1000 is printed as `e8 03 00 00`.

Use `packed` only if something outside your program prescribes the layout. If you want to save memory in your own struct, write the large fields first. For example, `Padded` has 8 bytes instead of 12 if you write `length` first.

Cost: the size of a packed struct is the sum of its fields. Reading a packed field is one read from memory, like any other field. `align(64)` rounds the size up to a multiple of 64.

### Compared with Java, C and C++

C and C++ remove padding with `#pragma pack` or `__attribute__((packed))`, and raise an alignment with `_Alignas` or `alignas`. Programs use this for network messages and file headers. They also use it to keep two values that are used often in different cache lines. A cache line is the block of memory, often 64 bytes, that a processor loads at once. In Java you cannot control the layout of an object.

### All the rules

Write `packed` before `struct` or `union` to remove the padding. Every field then starts directly after the one before it, and the type has alignment 1. It can then start at any address.

Write `align(N)` after the name to raise the alignment of the type to `N` bytes. Every value of the type then starts at an address that is a multiple of `N`. The size of the type is rounded up to a multiple of `N` too, so that this is also true for each element of an array. `N` must be a constant and a power of two, and at most 4096, which is the size of a memory page. You cannot use `packed` or `align` for a class or an enum.

You can use both in one declaration. `packed struct Frame align(4)` in the program below has no padding between its fields. Its fields take 5 bytes, and its size is rounded up to 8, a multiple of 4.

A packed struct inside another struct keeps its alignment of 1. `Pair` below therefore has 28 bytes, two times 14, without padding.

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

`&t.total` is a pointer of type `*u64` to byte 6 of the struct. That address is not a multiple of 8. Writing through the pointer still works on all six targets, because their processors can read and write an integer at any address.

The compiler does not accept the following programs.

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

`align(N)` cannot make the alignment smaller than the fields need. The compiler finds this mistake late, when it calculates the layout for the target. For `struct Low align(2) { a: u64 }` the build ends with this message:

```text
antic: `low.Low` has align(2), below its alignment 8 on linux-x86_64
```

### How the compiler implements it

In the IR, `packed` and `align(N)` are two marks on the type.

```ir excerpt=wire target=linux-x86_64 mode=release
type wire.Loose = struct { tag: i8, count: i32, flag: i8, total: i64 }
type wire.Tight = packed struct { tag: i8, count: i32, flag: i8, total: i64 }
type wire.Cell = struct align(64) { hits: i64 }
type wire.Frame = packed struct align(4) { tag: i8, count: i32 }
```

When the compiler calculates the layout of a packed type, it uses alignment 1 for every field. For `align(N)` it checks whether `N` is larger than what the fields need. If so, `N` becomes the alignment of the type, and the size is rounded up to a multiple of it.

The next excerpt is the LLVM IR of two functions that read the field `total`.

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

`total` is at offset 16 in `Loose` and at offset 6 in `Tight`. Apart from that, only the sizes 24 and 14 are different. The `load` of the packed field says `align 8`, which is the alignment of a `u64`. The real address does not have that alignment, because it is byte 6 of a struct with alignment 1.

```llvm excerpt=wire target=linux-x86_64 mode=dev
define hidden noundef i64 @wire.main() noinline #0 {
...
  %s0 = alloca [24 x i8], align 8
  %s1 = alloca [14 x i8], align 1
  %s2 = alloca [64 x i8], align 64
```

These are the places in the stack frame of `main` for `l`, `t` and `c`. The `Tight` has 14 bytes and can be at any address. The `Cell` has 64 bytes and must be at a multiple of 64. For this reason `main` first aligns its whole stack frame to 64.

```asm excerpt=wire target=linux-x86_64 mode=release
<loose_total>:
movq 0x10(%rdi), %rax
retq
...
<tight_total>:
movq 0x6(%rdi), %rax
retq
```

In machine code, both functions read the field with one `movq`. On arm64 the aligned read is `ldr x0, [x0, #0x10]`, and the packed one is `ldur x0, [x0, #0x6]`. `ldur` is the form of the instruction for an offset that is not a multiple of 8.

In the source of the compiler: `item_level` and `struct_item` of `src/antic/parser_item.c` read the two words. `compute` of `src/antic/layout.c` uses `t->packed` and `t->align`. `src/antic/header.c` writes the C header.

The C header must give a C compiler the same layout. There are three cases:

- **Only `packed`**: The header writes `#pragma pack(push, 1)` before the type. This tells the C compiler to leave out the padding.
- **Only `align(N)`**: The first field of the struct or union gets `ANTI_ALIGNAS(N)`. The header defines this macro as `_Alignas(n)` for C and as `alignas(n)` for C++. The whole type then gets the alignment of its first field.
- **Both**: `_Alignas` on a field does not work here, because `#pragma pack` limits the alignment of every field. The type itself therefore gets the macro `ANTI_ALIGNED(N)`. This is `__attribute__((aligned(n)))`, or `__declspec(align(n))` for MSVC, the C compiler of Microsoft.

The function `aligned_on_type` of `src/antic/header.c` chooses between the two macros.

### What it costs

| What | In a dev build | In a release build |
|---|---|---|
| Bytes of `Loose` | 24 | 24 |
| Bytes of `Tight`, the same fields but packed | 14 | 14 |
| Bytes of `Cell`, 8 bytes of fields with `align(64)` | 64 | 64 |
| Reading a packed field | one load, as for an aligned field | one instruction on x86-64 and arm64 |
| A function with a local variable of `align(64)` | aligns its stack frame at the start, with `andq $-0x40, %rsp` | the same, if the variable stays in memory |
| Heap memory, calls into the runtime | 0 | 0 |
| Checks added by the compiler | none | none |

In this example `packed` saves 10 of 24 bytes and needs no extra instruction. It can still be slower. The processor needs more time if one part of a number is in one cache line or page and the rest is in the next. You do not see this when you count instructions. `align(64)` gives a value its own cache line. For `Cell` this costs 56 extra bytes for each value.

### What to watch out for

For a Java programmer:

- The layout is part of the type. If you add `packed`, the bytes that you write to a file or a network connection change.

For a C programmer:

- `packed` is a word of the language, and you write it before `struct`. `align(N)` comes after the name.
- `&t.total` of a packed struct gives an ordinary `*u64`, without a warning. A C compiler warns about such an address.
- An `align(N)` below the natural alignment is an error, as it is for `_Alignas` in C. The message has no line number, because the last part of the compiler finds the mistake.

For a C++ programmer:

- `align(N)` is the same as `alignas(N)` on the type. You cannot write `align` for a single field.
- You can use `packed` and `align(N)` for a struct or a union, but not for a class. If a class needs an alignment, give it a field of a struct with that alignment.

## Unions and bitfields

### In short

The fields of a union all use the same bytes. You can therefore write a value as one type and read it as another. A bitfield is a field of only a few bits, so that more than one of them fits in one number. You mostly need both for C libraries and file formats.

For example, a FAT disk stores a date in 16 bits. Five bits are for the day, four for the month, and seven for the number of years since 1980.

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

The program reads a date as the number `0x5D97`. The union `Stamp` lets it read the same 16 bits as a `Date`. The bitfields of `Date` then give the day, the month and the year. You do not have to write the shifts and masks for this yourself. The second half of the program goes the other way: it changes the day and prints the new number.

A union does not remember which field you wrote last. If your program must know this, put the union in a struct, together with an enum that says which field is in use. Do not use a bitfield where a few extra bytes do no harm. An ordinary field is better there.

Cost: a union is as large as its largest field, and reading a field is one read from memory. Reading a bitfield takes about three instructions, and writing one takes about five. A dev build also checks that the value fits when you write it.

### Compared with Java, C and C++

In C and C++, all members of a `union` start at offset 0, and nothing records which one was written last. Bitfields put small integers together in one larger integer. The C standard lets the compiler choose their order and the size of that integer. The ABI of each platform, the rules by which compiled code works together, then fixes both.

Java has neither. A Java program packs bits by hand, with shifts and masks.

### All the rules

You declare a union with the word `union`. Its fields share the same bytes. The size of the union is the size of its largest field, rounded up to its alignment. A literal names exactly one field. You can read every field at any time. The bytes are then read as the type of that field, whatever you wrote before.

A union has no `==` and no `hash`, because the compiler cannot know which field contains the value. You cannot declare an `operator fn` in a union either. Compare the field that you mean. A struct with a union as a field has no default `==` and `hash`, but you can write them yourself in the struct, as in the next program.

A union can only contain fields, and no functions. If `low` is a function for the union `Word`, you call it as `low(w)`. For `w.low()` the compiler reports `` `Word` has no field `low` ``.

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

The two words are written through different fields, but they contain the same 8 bytes. This is because all six targets are little-endian: they store the lowest byte of a number first. The program can therefore compare them through `whole`. The struct `Cell` does this in its own `eq`, so `c == d` works.

You declare a bitfield by writing its width in bits after the type, as in `kind: u8 : 4`. The type must be an integer type with a fixed size, such as `u8` or `i32`. The width can be from 1 up to the number of bits of the type.

- **Reading** gives a value of the type of the field. If the type is signed, the bitfield can contain negative numbers. For example, `mid: i32 : 5` can contain -16 to 15, and you read it as an `i32`.
- **Writing** needs a value that fits in the width. If the value is a constant that does not fit, the compiler gives an error. This is true for an assignment, a literal and the default value of a field. If the value is not a constant, a dev build checks it when the program runs. It does so for an assignment, for operators such as `+=`, and for a literal. If the value does not fit, the program stops, as it does for a conversion with `as`. A release build stores only the lowest bits of the value.
- **Wrapping**: `+%=`, `-%=` and `*%=` continue at the lowest value when the result does not fit the width. They are never checked.
- **Address**: A bitfield has no address, so `&h.kind` is not allowed.
- **Width zero**: `_: u32 : 0` is the zero-width bitfield of C. It contains no data. It makes the next field start at the next multiple of the alignment of its type, here `u32`. `_` is not a real name, so you do not write it in a literal.
- **Where**: You can use bitfields in a struct and in a union, but not in a class. A union cannot have a bitfield of width zero.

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

The second output is for Windows, where `Wide` has another size. The part "How the compiler implements it" explains why.

- `h.kind = 15` stores the largest value that fits in four bits. For `h.kind = 16` the compiler reports `` `16` does not fit the 4 bits of `kind` ``.
- `set_mid(&b, -11)` stores the five bits `10101`. The number 21 has the same five lowest bits. A dev build therefore stops at `set_mid(&b, 21)`, with `value out of range for the 5 bits of mid: value 21`.
- `Bits` has 33 bits in total. The first three fields fill one `u32`, so `last` starts a second one, and the size is 8 bytes.

The compiler does not accept the following programs.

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

### How the compiler implements it

In the IR, all fields of a union have offset 0. A bitfield is a field with a width in bits, and a mark that says whether it is signed. `signext` stands for signed and `zeroext` for unsigned.

```ir excerpt=bits target=linux-x86_64 mode=release
type bits.Bits = struct { low: i32 : 3 zeroext, mid: i32 : 5 signext, high: i32 : 24 zeroext, last: i32 : 1 zeroext }
...
type bits.Word = union { whole: i64, halves: [2]u32, small: [8]byte }
type bits.Header = struct { kind: i8 : 4 zeroext, mode: i8 : 4 zeroext, _: i32 : 0, length: i32 }
```

When the compiler calculates the layout, it gives each bitfield a position in bits. A processor cannot read single bits from memory, so the program reads a whole integer that contains them. This integer is called the unit of the bitfield. It has 1, 2, 4 or 8 bytes, contains all bits of the field, and starts at the byte with the first bit. The program then moves the bits to the right place with a shift, and removes the other bits with a mask.

The next excerpt is the LLVM IR of `mid`, which reads a bitfield, and of `set_mid`, which writes one.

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

The field `mid` uses bits 3 to 7 of the struct. These are in the first byte, so the unit is an `i8`.

- **The read** in `mid` loads the byte. `ashr i8 %v1, 3` shifts the bits down to the lowest position and keeps the sign. `sext` then makes an `i32` of it, the type of the field. For an unsigned field the program uses the shift `lshr` and a mask.
- **The check** in `set_mid` exists only in a dev build. `add i32 %v0, 16` moves the range -16 to 15 to the range 0 to 31. Then one comparison is enough for both ends, `icmp ult i32 %v2, 32`. If the value does not fit, the program goes to a block that calls `anti_rt_check_failed`.
- **The write** in `set_mid` loads the old byte, because the other bits must not change. `trunc`, `and i8 %v14, 31` and `shl` take five bits of the new value and move them into position. `and i8 %v13, 7` clears the old bits of the field. `or` combines the two, and `store` writes the byte back.

So writing a bitfield reads and writes its whole unit. If two threads write two bitfields of the same unit at the same time, one of the changes can be lost. This is called a data race, and C has it too.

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

In a release build, `set_mid` does not need a mask for the new value. It shifts the value by 3 inside one byte, and all bits above the fifth are lost there. `high_half` reads `w.halves[1]` with one load at offset 4. So a union costs nothing extra.

The rules for the position of a bitfield depend on the operating system:

- Linux and macOS follow the System V rules. A field starts directly after the one before it, unless it would cross a boundary of its own type.
- Windows follows the rules of MSVC. A field starts a new unit if its type has another size than the unit in use.

`Wide` contains a `u8`, a `u16` and a `u8`, so the two rules give different sizes.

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

In the IR of antic, `size_of(Wide)` is still a name. The compiler fills in the number for each target. Both numbers are the same as those of the C compiler of the platform.

In the source of the compiler: `compute` and `bit_unit` of `src/antic/layout.c` calculate the positions. `lower_place` of `src/antic/lower_place.c` marks an access as one to a bitfield. `ir_bitload` and `ir_bitstore` of `src/antic/ir.c` are the two instructions for it. `bits` of `src/antic/llvm_emit_function.c` writes the shifts and masks.

### What it costs

| What | In a dev build | In a release build |
|---|---|---|
| Bytes of a union | the largest field, rounded up to the alignment: `Word` 8, `Odd` 3 | the same |
| Bytes of bitfields | the bits, in units of the field types: `Header` 8, `Bits` 8, `Wide` 4, and 6 on Windows | the same |
| Reading a field of a union | one load | one instruction |
| Reading a bitfield | one load, one or two shifts or a mask, one conversion to the type of the field | three instructions in `mid` |
| Writing a bitfield | one load, two masks, one shift, one `or`, one store | five instructions in `set_mid` |
| Heap memory, calls into the runtime | 0 | 0 |
| Atomic operations, which are safe between threads, and locks | 0, so a write is not safe between threads | 0 |
| Checks added by the compiler | one comparison and one branch for each write of a value that is not a constant | none, and a value that is too large loses its highest bits |

How to choose:

- Use a union to read the same bytes as another type, as `Word` shows, or to match a C library. It costs nothing extra.
- Use a bitfield to save memory. In return, a read takes three instructions and a write takes five, where an ordinary field takes one. Two threads may not write bitfields of the same unit. So use an ordinary field for a value that you write often, or that more than one thread writes.
- If you need a set of flags, and you only know at run time how many there are, use a `Set<int>`. See [chapter 16]({{% relref "16-collections" %}}).

### What to watch out for

For a Java programmer:

- A union does not know which of its fields contains the value.
- If you write a value to a bitfield that is too large for it, a dev build stops. A release build drops the bits that do not fit, and tells you nothing.

For a C programmer:

- A bitfield of width zero has the name `_`. In C it has no name.
- A bitfield cannot have the type `bool` or an enum type. Use an integer with a fixed size, and compare it with 0.
- A literal of a union must name one field. It cannot be empty.

For a C++ programmer:

- A union contains only plain data. A field cannot be an object of a class, so no field ever needs a destructor.
- On Windows, bitfields have the layout of MSVC. If the fields have different types, it differs from the layout on Linux and macOS.

## Enums

### In short

An enum gives names to a fixed set of choices, such as the states of an order. A variable of an enum type contains one of them. The compiler knows all the choices. If a `switch` forgets one, the program does not compile.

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

The program starts with a placed order. The function `next` returns the state that follows, or `none` after the last one. The loop prints each state until there is no next one.

In `next`, `self` is a pointer to the value, so `*self` is the value itself. You write a value with the name of its type, as in `State.Paid`. If you put it into a text, you get its name.

Suppose that you add `Returned` to the enum later. The compiler then gives an error at the `switch`, until you say what comes after `Returned`.

Use an enum instead of numbers or texts that stand for a choice. If the set can grow while the program runs, use a list or a map.

Cost: an enum is one integer of 4 bytes. You can choose a smaller type, as in `enum State: u8`. Comparing two values takes one comparison. A `switch` compares the value with one arm after the other, but a release build may use a table instead.

### Compared with Java, C and C++

In C, an `enum` is an `int` with names, and you can store any integer in it without a check. C++ also has `enum class`. You write its values with the name of the type, and you need a cast to convert them. In Java, an enum is a class with one object for each value. It can have its own fields and methods.

### All the rules

`enum` declares a new type that is stored as an integer, together with its values.

These rules are about the numbers behind the values:

- The first value is 0, and each next value is one more than the one before it. You can choose a number yourself with `=`.
- After `=` you write a constant expression. In it you can use the values that come before, without the name of the enum: `All = Read | Write`. They count as numbers there. You cannot use a value that comes later, or the value itself. Otherwise the number of a value could depend on itself.
- After the name of the enum you can choose the integer type that stores it, as in `enum Mode: u8`. This is called the underlying type. Without it, the type is `c.int`. Every value must fit in this type.
- The number after `=` must be a constant of the underlying type. You cannot calculate it with `size_of`. A conversion `n as E` is not a constant expression, so you cannot use it for a value or in a `const`.
- Two values may have the same number, as in `Ok = 0, Success = 0`. They are then equal. A `switch` cannot have an arm for both of them.
- An enum without values is allowed, and has the size of `c.int`.

These rules are about using a value:

- You write a value with its type, as in `Kind.Circle`. It is a constant expression.
- You can compare two values of the same enum with `==` and `!=`. `<` and the other comparisons of order are not allowed.
- You convert an enum to a number, and an integer to an enum, with `as`. You cannot convert a float or a value of another enum directly. Convert to an integer first: `x as int as Mode`.
- When you convert a number to an enum, a dev build checks that the enum has a value with that number. If not, the program stops with `value not declared by Mode`. A release build does not check this.
- In a `switch` on an enum, you write each value with its type. The `switch` must have an arm for every value, or an `else`.
- `k.hash()` gives the hash of the number.

These rules are about the name of a value as text:

- `f"{k}"` gives the name of the value, such as `Circle`. If two values have the same number, you get the first name. If no value has the number, you get the number.
- The text of a `List`, a `Map` or a `Set` with values of an enum also contains the names: `[Circle, Square]`.
- In a release build, both are only certain for a number from the lowest to the highest value of the enum. For any other number, the text can be anything.

You declare an enum directly in a module. You cannot declare one inside a class, a struct or a function.

An enum can also contain functions and constants, which you write after the values. If a function has the parameter `self`, that is a pointer to the value. The call `s.rank()` passes `&s`. A function without `self` belongs to the type, as in a struct, and you call it with the name of the enum. You use a constant as `Speed.LIMIT`. Both can only be used inside their module, unless you write `pub` before them. They do not make the enum larger.

Because `self` is a pointer, the value must be stored in a variable, a field or another place with an address. `Speed.Fast.rank()` is therefore not allowed. Put the value into a variable first.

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

`Empty` has no values, and is stored as a `c.int` of 4 bytes. `Ok` and `Success` have the same number, so they are equal. `s` is `Slow`, so `s.rank()` returns 2.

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

In `Mode`, `Both` comes after `Write` with the number 2, so it is 3. In `Level`, `Mid` comes after `Low` with the number -1, so it is 0. The sizes 4, 1 and 2 are those of `c.int`, `u8` and `i16`.

The compiler does not accept the following programs.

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

### How the compiler implements it

After the compiler has checked your program, an enum is only an integer. The IR has no type for enums, and a value of an enum is a constant number. One thing is kept: the range of the numbers, from the lowest to the highest value. antic passes it to LLVM, which can use it to make the code faster.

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

- The result of `mode_of` is an `i8` with `range(i8 0, 4)`. This tells the optimizer that a `Mode` is always below 4.
- The three `icmp` are the check that a dev build does for `n as Mode`. It compares the number with each value of the enum. If none is equal, the program goes to `b1`. There it calls `anti_rt_check_failed` with the text `value not declared by Mode`.

The next excerpt is the machine code of a release build.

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

- `next` is the `switch` on a `Kind`. It has an arm for every value and each arm returns, so no `return` is needed after the `switch`. antic writes one comparison for each arm, and tells LLVM that the program never gets past the last one. `opt` therefore needs only two comparisons: a value that is not `Circle` and not `Square` must be `Empty`.
- `writes` checks for two values with one mask and one comparison.
- `mode_of` returns its argument unchanged. In a release build the conversion costs nothing, and checks nothing.

If you build a library, the C header contains an `enum` of C for each exported enum, so that C code can use the names. C does not fix the size of an `enum`. A struct field or a parameter therefore gets the integer type itself: `int32_t` for a `Kind` and `uint8_t` for a `Mode`. If a function in the enum is `pub`, it is in the header too, with a name such as `Mode_rank`.

A function in an enum is an ordinary function of the module. Its `self` is a pointer to the integer. This is the function `rank` of the program `speeds`, and the call of it:

```ir excerpt=speeds target=linux-x86_64 mode=release
fn speeds.Speed.rank(%0: ptr nonnull deref(size_of i32)) -> i64 {
b0:
    %1 = load i32 %0 range 0, 2 !type i32
    %2 = eq i8 %1, 0
...
    %17 = call i64 @speeds.Speed.rank(%0)
```

- `deref(size_of i32)` gives the size of the integer that the pointer refers to. `Speed` is stored as a `c.int`, which is an `i32`. The `load` also contains the range of the two values.
- `s.rank()` is a direct call with `&s`, and `opt` may inline it: copy the code of the function to the place of the call. The constant `LIMIT` is a number in the code.

The names of the values are not part of the type. A program that needs them stores them separately:

- For `f"{k}"` it contains one constant text with all names, such as `0=Circle;1=Square;2=Empty;`. It calls `Format.name` of `anti.lang`, which searches this text for the number and writes the name after it. If the enum has an unsigned type, it calls `Format.natural_name`, which takes a `u64`.
- For the text of a collection it contains a descriptor of the enum, a table with a record of 48 bytes for each name.
- `anti.json` has the names as well.

A release build of a program that uses none of these three contains no names.

In the source of the compiler: `sema_declare_enums` of `src/antic/sema_declare.c` gives each value its number. `enum_check` of `src/antic/lower_check.c` writes the check of a dev build. `lower_switch` of `src/antic/lower_stmt.c` writes the comparisons of a `switch`.

### What it costs

| What | In a dev build | In a release build |
|---|---|---|
| Bytes of an enum | those of its underlying type: `Kind` 4, `Mode` 1, `Level` 2 | the same |
| A value | a constant | a constant |
| `a == b` | one comparison of integers | the same |
| Converting an enum to a number with `as` | a conversion to a larger integer, or nothing | the same |
| Converting a number to an enum with `as` | one comparison for each value of the enum, and a branch | nothing |
| A `switch` on an enum | one comparison for each arm, in the order in which you wrote them | a table or a tree of comparisons, as `opt` chooses |
| `f"{k}"` | one direct call that searches the names in order, and one constant text with `<number>=<name>;` for each value | the same |
| An enum in the text of a collection | a descriptor of 80 bytes, and 48 bytes plus the name for each value | the same |
| Heap memory | 0 | 0 |
| Calls into the runtime | 0, if no check fails | 0 |
| Checks added by the compiler | the check of `as` to an enum | none |

A release build does not check a number that you convert to an enum. If the enum has no such value, the number can be outside the `range` that LLVM was given. That is undefined behaviour, so the program can then do anything.

How to choose:

- Use an enum for a fixed set of states that have no data of their own. It takes one byte for `Mode` and one comparison for `==`. The compiler also checks that your `switch` is complete.
- Use a `const` of an integer type for a number that only needs a name. This also works for flags that you combine with `|`. With an enum, each combination would need a value of its own.

### What to watch out for

For a Java programmer:

- An enum is an integer. It has no fields and no `values()`. It can have functions and constants, and these add no bytes to a value.
- In a `switch` you write `Kind.Circle`, with the type.

For a C programmer:

- An enum is not converted to an `int` automatically, and an integer is not converted to an enum. Write `as` in both directions.
- The underlying type is `c.int` by default, as in C. With `enum Mode: u8` it is one byte.
- Two enums are two different types, and you cannot compare them with `==`.

For a C++ programmer:

- You always write the name of the type before a value, as with `enum class`.
- A dev build checks `n as Mode`. A release build does not check it, like a `static_cast` to an enum in C++.
