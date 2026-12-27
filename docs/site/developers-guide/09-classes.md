---
title: "Classes"
description: "How to make objects with fields and functions, base classes, interfaces, your own operators, and how to ask an object for its class."
summary: "Classes and how an object is stored in memory. `construct` and `destruct`, which run when an object is made and destroyed. Fields, methods, base classes, interfaces, operators and descriptors. Each section explains how antic builds the feature and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 90
tags: [compilers, programming-languages]
keywords: [classes, objects, constructors, destructors, virtual dispatch, interfaces, vtable, operators, descriptors]
---

Some parts of a program are more than data. The balance of an account should only be changed by the functions of the account. A connection must be closed when you are done with it. Every kind of shape is drawn in a different way.

For such cases you write a class. A class combines data with the functions that work on it. This chapter also describes interfaces. With an interface, you write one function that works with many types.

Each section starts with a part called "In short". It explains what the feature is for, shows a small program and tells you what the feature costs. If you are learning the language, read those six parts first. The other parts of a section contain all the rules, explain what the compiler makes of the feature, and give the exact cost.

| You want to | Section |
|---|---|
| make an object with fields and functions | [Classes and the object in memory](#classes-and-the-object-in-memory) |
| run code when an object is made and when it is destroyed | [construct and destruct](#construct-and-destruct) |
| write the functions of a class, or replace a function of its base class | [Fields and methods](#fields-and-methods) |
| write one function that works with many types | [Interfaces](#interfaces) |
| use `+`, `==`, `<` or `[ ]` on your own type | [Operators](#operators) |
| find out which class an object has | [Asking an object for its class](#asking-an-object-for-its-class) |

Three rules are true for the whole chapter.

- An object is never copied. It stays at the place in memory where it was made. Other code uses it through a pointer, which contains the address of the object.
- Every object knows its class. It starts with a hidden field of 8 bytes, which tells the program which class the object has.
- A class has at most one base class. It can implement any number of interfaces.

If a type is only data, use a struct, which [chapter 8]({{% relref "08-structs-enums" %}}) describes. [Chapter 11]({{% relref "11-ownership" %}}) explains which object destroys which other object.

## Classes and the object in memory

### In short

A class describes a kind of object. It lists the fields of the object and the functions that work on them. You make an object with `Account { ... }`. Such an expression is called a literal.

If you store the object in a variable with `let`, it is destroyed at the end of the block. If you write `alloc Account { ... }`, the object is made on the heap. The heap is the part of memory from which a program reserves pieces while it runs. An object on the heap exists until you call `delete` for it.

```anti
//! name: account
import anti.io;

class Account
{
	pub owner: str,
	cents: int = 0,

	pub fn deposit(self, cents: int)
	{
		self.cents += cents;
	}

	pub fn balance(self) -> int
	{
		return self.cents;
	}
}

fn pay_interest(account: *Account, percent: int)
{
	account.deposit(account.balance() * percent / 100);
}

fn main() -> int
{
	let savings = Account { owner: "ann" };
	savings.deposit(20000);
	pay_interest(&savings, 3);
	io.println(f"{savings.owner} has {savings.balance()} cents");
	return 0;
}
```

```text output
ann has 20600 cents
```

The field `owner` is marked `pub`, so every module can read it. The field `cents` has no `pub`, so only code in the file that declares `Account` can use it. Other modules must call `deposit` and `balance`.

`&savings` is the address of the object. `pay_interest` receives this address and not a copy, so it changes the balance of `savings` itself.

You may want a function that makes an object and returns it. You cannot write `return l;` for a local object `l`, because that would copy the object. You cannot write `return &l;` either, because `l` is destroyed when the function returns. Instead, make the object on the heap. Give the function the result type `*Account` and write `return alloc Account { owner: "ann" };`. The caller must then delete the object.

Use a class for something that has its own identity, such as an account, a window or a player. Use a struct for values that you want to copy, such as a date or a point.

Cost: an object takes the bytes of its fields, plus 8 bytes for the hidden field with the class. An object in a `let` uses no heap memory. `alloc` reserves heap memory once, and `delete` frees it once.

### Compared with Java, C and C++

In Java every object is on the heap, and you use it through a reference. The object starts with a header of 12 or 16 bytes. The header contains the class of the object, its lock and its hash. The garbage collector frees the object.

In C++ an object with a virtual function starts with a pointer to a vtable, a table with the addresses of its virtual functions. The object is stored where its variable is. It is freed by `delete`, or when its scope ends, which is the block in which it is declared.

In C you write the same thing by hand. You make a struct whose first member points to a struct of function pointers.

### All the rules

In memory, an object is a struct. Its first field is a pointer to a table with the functions of its class. After that pointer come the fields of the base class, and then the fields of the class itself. The fields are laid out as in a C struct.

You declare a class with `class Name { }`. Between the braces you write fields, constants and functions.

- `class Circle inherits Shape` says that `Shape` is the base class of `Circle`. A class without `inherits` has the base class `anti.lang.Object`. If the base class is in another module, you write the module in front of it, as in `shapes.Shape`.
- `abstract class` declares a class that has a function without a body. You cannot make an object of such a class. The literal, `alloc` and a variable of its type are therefore not allowed. You use it as the base of other classes. A pointer such as `*Shape` can then point to an object of one of those classes.
- A field is private to its module, unless you mark it with `pub`. Then every module can use it. All functions in the same module can use a private field. If code in another module uses it, the compiler gives an error such as "`hp` is private to `game.units`".
- A class that inherits from another class can add fields. They come after the fields of the base class. It cannot declare a field or a function again that one of its base classes already has. The exception is `concrete fn`, which replaces a function.

You decide for each object where it is stored: directly in a variable, field or array, or on the heap.

- `Circle { r: 2.0 }` makes an object directly in the place where you write it. In a `let` this is the stack, the memory for the local variables of a function. In a field of a class, the object is stored inside the outer object. In an array, it is stored as an element of the array.
- Such an object stays where it is. It is never copied, passed to a function or returned. To let other code use it, you pass its address `&c`.
- In the literal you can set the fields of the class and of all its base classes, in any order. Fields that you leave out get their default value. Outside the module that declares the class, you can set only `pub` fields.
- You can make an object only in these three places and with `alloc`. `Circle { }` is not allowed as an argument, in front of a dot, or in an assignment such as `c = Circle { };`. The object would have no place where it could stay.
- `alloc Circle { r: 2.0 }` makes the object on the heap and returns a `*Circle`. `delete(p)` destroys the object and frees its memory. Only `delete` frees a heap object.
- `&c` has the type `*Circle`. You can use it where a `*Shape` or an `*Object` is expected, without a cast. The address stays the same, because the base class is stored at the start of the object.
- An object itself is never converted. You cannot use a `Circle` as a `Shape`. With `&c.super` you get a pointer to the part of the object that belongs to its base class.

A `*Shape` can point to an object of `Shape` or of any class that inherits from it. This chapter calls those the classes below `Shape`. The base classes of `Shape` are the classes above it. While the program runs, you can ask which class the object has.

- `p as? *Box` checks whether the object is a `Box` or an object of a class below `Box`. The result has the type `?*Box`, a pointer that can also be `none`. It is the pointer to the object if the check succeeds, and `none` if it does not. With `if let b = p as? *Box { }` you give the pointer a name.
- `as?` also works on a pointer to an interface. If that pointer points to a struct, the result is `none`.
- `as` converts a pointer to a base class, and never the other way round. For a `*Shape`, `p as *Box` is a compiler error. The message tells you to use `as? *Box`.
- After `as?` you write a pointer to a class. An interface or a struct is not allowed there. A class that the object can never have is not allowed either. For a `*Shape` that is a class which is neither a base class of `Shape` nor below it.
- `==` on two pointers to objects checks whether they point to the same object.
- `p.type_name()` returns the name of the class with its module, such as `app.Circle`. For a generic class, the name also contains the types it was made for, as in `anti.collection.List<app.Spot>`.
- Every class has three functions from `Object`: `type_name`, `to_text` and `destruct`. The next section explains `destruct`, and the [last section](#asking-an-object-for-its-class) explains `to_text`.

```anti
//! name: objects
import anti.io;

pub abstract class Shape
{
	pub x: f32 = 0.0,
	pub y: f32 = 0.0,
	sides: u8 = 0,

	abstract fn area(self) -> f32;

	pub fn move(self, dx: f32, dy: f32)
	{
		self.x = self.x + dx;
		self.y = self.y + dy;
	}
}

pub class Circle inherits Shape
{
	pub r: f32 = 1.0,
	hits: int = 0,

	concrete fn area(self) -> f32
	{
		self.hits += 1;
		return 3.0 * self.r * self.r;
	}
}

pub class Box inherits Shape
{
	pub w: f32 = 1.0,
	pub h: f32 = 1.0,

	concrete fn area(self) -> f32
	{
		return self.w * self.h;
	}
}

class Dot { }

pub fn fresh(r: f32) -> *Circle
{
	return alloc Circle { r: r };
}

pub fn radius(c: *Circle) -> f32
{
	return c.r;
}

pub fn drop(c: *Circle)
{
	delete(c);
}

pub fn is_box(s: *Shape) -> bool
{
	return s as? *Box != none;
}

fn main() -> int
{
	let c = Circle { r: 2.0, x: 1.0 };
	let b = Box { w: 3.0 };
	let p = fresh(4.0);
	let s: *Shape = p;
	let again = s as? *Circle;
	let maybe = s as? *Box;
	c.move(1.0, 1.0);
	io.println(f"area {c.area()} {b.area()} {s.area()}, x {c.x}, r {radius(p)}, same {s == again}, is_box {is_box(s)} {is_box(&b)}, maybe {maybe == none}, name {s.type_name()}");
	io.println(f"sizes: Dot {size_of(Dot)}, Circle {size_of(Circle)}, Box {size_of(Box)}, *Circle {size_of(*Circle)}");
	drop(p);
	return 0;
}
```
```text output
area 12 3 48, x 2, r 4, same true, is_box false true, maybe true, name objects.Circle
sizes: Dot 8, Circle 40, Box 32, *Circle 8
```

The first line of output shows how the pointers behave. `s` and `p` point to the same `Circle`, so `s as? *Circle` returns that object and `same` is true. `s as? *Box` returns `none`.

The second line shows the sizes. `Dot` has no fields, so it only contains the table pointer of 8 bytes. `Shape` contains the pointer, two `f32` and one `u8`. That is 17 bytes, and the compiler adds unused bytes, called padding, to make it 24. A `Circle` contains the whole `Shape` with its padding. Its field `r` therefore starts at byte 24, and `hits` at byte 32.

The compiler gives an error for each of the following programs.

```anti refused
//! error: `Shape` is abstract and has no complete value, and a literal needs one
abstract class Shape
{
	abstract fn area(self) -> f32;
}

class Circle inherits Shape
{
	concrete fn area(self) -> f32 { return 3.0; }
}

fn blank() -> f32
{
	let s = Shape { };
	return s.area();
}
```

```anti refused
//! error: `Shape` has the open function `area` and must be `abstract`
class Shape
{
	abstract fn area(self) -> f32;
}
```

```anti refused
//! error: `==` compares pointers of one chain, and `*Circle` and `*Box` share none
class Circle { pub r: int = 1, }

class Box { pub w: int = 1, }

fn same(c: *Circle, b: *Box) -> bool
{
	return c == b;
}
```

```anti refused
//! error: `final` is no mark, a class may be inherited and a `pub` function replaced
final class Dot { pub x: int = 0, }
```

```anti refused
//! error: `protected` is no level, an item or a member is `pub` or private to its module
class Base { protected x: int = 0, }
```

```anti refused
//! error: the literal of `Point` misses the field `x`
class Point { pub x: int, pub y: int = 0, }

fn origin() -> int
{
	let p = Point { };
	return p.y;
}
```

```anti refused
//! error: `x` is already a field of `Base`
class Base { pub x: int = 0, }

class Derived inherits Base { pub x: int = 1, }
```

```anti refused
//! error: expected `Base`, found `Derived`
class Base { pub x: int = 0, }

class Derived inherits Base { pub y: int = 0, }

fn slice(d: *Derived) -> int
{
	let b: Base = *d;
	return b.x;
}
```

```anti refused
//! error: inherits belongs in the class header: class Circle inherits Shape
class Shape { pub x: int = 0, }

class Circle { pub r: int = 0, inherits Shape, }
```

### How the compiler implements it

The compiler first translates your program into IR, an intermediate form between source code and machine code. In the IR a class is a struct. Its first field is called `super` and contains the base class. The class at the top, `Object`, contains only one pointer, which is called `table`.

```ir excerpt=objects target=linux-x86_64 mode=release
type anti.lang.Object = struct { table: ptr }
...
type objects.Shape = struct { super: anti.lang.Object, x: f32, y: f32, sides: i8 }
type objects.Circle = struct { super: objects.Shape, r: f32, hits: i64 }
...
fn objects.fresh(%0: f32) -> ptr {
b0:
    %1 = call ptr @malloc(size_of objects.Circle)
    %2 = eq i8 %1, 0
    branch %2, b1, b2
b1:
    call void @anti_rt_out_of_memory(size_of objects.Circle)
    unreachable
b2:
    %3 = addr @objects.Circle.table:written
    store ptr %3, %1 !table
    %4 = ptradd %1, offset_of objects.Circle.r
    store f32 %0, %4
```

- The three lines that start with `type` show the layout of the classes. First comes the table pointer, then the fields of `Shape`, then the fields of `Circle`.
- `fn objects.fresh` is the function `fresh` of the program. For `alloc Circle { r: r }` it calls `malloc` with the size of the class. `malloc` is the C function that reserves heap memory.
- The lines with `eq` and `branch` check whether `malloc` returned null. If it did, no memory was left, and `anti_rt_out_of_memory` stops the program. The result is therefore never `none`, and `alloc` returns a `*Circle` and not a `?*Circle`.
- `store ptr %3, %1 !table` writes the address of the table of `Circle` into the first 8 bytes. From then on the memory is a `Circle`.
- The next instructions store the field that you named, `r`, and then the default values of all other fields. The base classes are included.

Each class has one table, which is stored in the read-only data of the program. Every entry of the table is a pointer.

```llvm excerpt=objects target=linux-x86_64 mode=dev
define hidden noundef i64 @objects.main() noinline #0 {
...
  %s0 = alloca [40 x i8], align 8
...
  store ptr @objects.Circle.table$3awritten, ptr
...
<{ ptr @objects.Circle.descriptor$3awritten, ptr @anti_lang_Object_type_name, ptr @anti_lang_Object_to_text, ptr @objects.Circle.destroy,
```

The line with `alloca` belongs to the local variable `c` in `main`, which is called `%s0` here. It reserves 40 bytes on the stack, which is the size of a `Circle`. The `store` below it writes the table pointer into the object. An object in a variable therefore needs no heap memory, and it has nothing in front of its own bytes.

The last line is a part of the table of `Circle`. In the IR this table is called `objects.Circle.table:written`. The LLVM text writes the `:` as `$3a`. The table contains 6 pointers.

- Entry 0 points to the descriptor of the class. This is a small record with the name and the base classes, which the [last section](#asking-an-object-for-its-class) explains.
- Entries 1 to 3 are the three functions of `Object`. `type_name` and `to_text` come from the runtime, the small library that is part of every Anti program. The compiler writes a function `destroy` for each class. It does the teardown, which is the work that is done when an object is destroyed.
- Entries 4 and 5 come at the end of the line, which the excerpt leaves out. They are `Circle.area` and `Shape.move`. These are the functions with `self` of the class and its bases, in the order in which they are declared.

This is the machine code of a release build.

```asm excerpt=objects target=linux-x86_64 mode=release keep=functions
<objects.fresh>:
...
movl $0x28, %edi
callq 0x17 <objects.fresh+0x17>
testq %rax, %rax
je 0x5e <objects.fresh+0x5e>
leaq (%rip), %rcx
movq %rcx, (%rax)
vmovaps -0x10(%rbp), %xmm2
vcmpunordss %xmm2, %xmm2, %xmm0
vbroadcastss (%rip), %xmm1
vblendvps %xmm0, %xmm1, %xmm2, %xmm0
vmovss %xmm0, 0x18(%rax)
...
<objects.is_box>:
movq (%rdi), %rax
movq (%rax), %rax
cmpq $0x1, 0x20(%rax)
jle 0x20 <objects.is_box+0x20>
movq 0x28(%rax), %rax
```

`fresh` calls `malloc` for `0x28` bytes, which is 40, and checks the result. Then it stores the address of the table at offset 0 and the field `r` at offset `0x18`, which is 24. An offset is the distance in bytes from the start of the object.

The instructions `vcmpunordss` and `vblendvps` are there for NaN, the floating point value that means "not a number". A NaN can have different bits on different processors. The compiler gives it the same bits everywhere before storing it, because other code may read the bytes of heap memory. After the shown instructions, `fresh` stores the default values.

`is_box` contains `s as? *Box != none` for a `*Shape`. It works in these steps.

1. It loads the table of the object, and from entry 0 of the table the descriptor.
2. At offset `0x20` the descriptor contains the depth of the class: how many classes are above it. At offset `0x28` it contains the address of a list of those classes, the ancestors.
3. `Box` has depth 2. `is_box` therefore reads ancestor 2 of the class of the object, and compares it with the descriptor of `Box`.

This takes the same time for a class with many base classes as for a class with few.

A dev build adds a check before `as?` and before a dispatch, which is a call that looks up the function in the table. If the table pointer is zero, `anti_rt_table_check_failed` stops the program. The message contains the name of the class and the place in the source.

Before an object is destroyed, both dev builds and release builds check the table pointer. If it is zero, `anti_rt_table_unset` stops the program. The table pointer can be zero when the memory came from C, or when C code cleared the object. This is possible because an `extern fn` can take or return a `?*Circle`.

In the source of the compiler: `lower_class_record` and `table_of` of `src/antic/lower_desc.c` write the tables and the descriptors. `lower_init_function` of `src/antic/lower_class.c` writes the instructions that fill a new object. In the runtime, `anti_rt_delete` and `checked_object` are in `src/rt/object.c`.

### What it costs

| What | Dev build | Release build |
|---|---|---|
| Size of an object | 8 bytes for the table pointer, then the fields of all base classes and of the class, laid out as in C: `Dot` 8, `Circle` 40 | the same |
| Read-only data for each class | a table of 8 bytes per entry, with 4 entries before the first function of the program, and a descriptor of 80 bytes | the same |
| An object in a local variable or a field | no heap memory, one store of the table pointer, one store per field, and one direct call per field that contains an object | the same, or the calls are replaced by their code |
| `alloc T { }` | one `malloc`, one check of its result, and the same stores | the same |
| `delete(p)` | one call of `anti_rt_delete` | the same |
| Using `&d` as a pointer to a base class | nothing | nothing |
| `p as? *T` | six loads, two comparisons and the check of the table pointer | five loads and two comparisons |
| Locks and atomic operations, which are needed between threads | 0 | 0 |
| Checks that the compiler adds | whether the table pointer is zero, before `as?`, a dispatch and a teardown | the same check, only before a teardown |

The next program compares a struct with a class. Both have two fields. Each function makes one local object and reads a field.

```anti
//! name: valuecost
class P { pub x: int = 0, pub y: int = 0, }

struct Q { x: int, y: int }

export fn make_class(a: int) -> int
{
	let p = P { x: a };
	return p.x;
}

export fn make_struct(a: int) -> int
{
	let q = Q { x: a, y: 0 };
	return q.x;
}
```

```asm excerpt=valuecost target=linux-x86_64 mode=release
<make_class>:
movq %rdi, %rax
retq
...
<make_struct>:
movq %rdi, %rax
retq
```

The two functions have the same machine code. They move the argument into the register for the result and return. A register is a small storage place inside the processor. Nothing in `make_class` uses the address of the object. The optimizer of LLVM, which is called `opt`, therefore removes the stores of the table pointer and the fields.

This list helps you choose between a struct and a class.

- A struct of [chapter 8]({{% relref "08-structs-enums" %}}) takes only the bytes of its fields. A function that makes one and reads it may not use memory at all, as `make_struct` shows.
- An object of a class that you do not put on the heap takes 8 bytes more. Making it takes one more store, for the table pointer. In return you can use private fields, a base class, `construct`, `destruct`, dispatch, `as?` and `type_name`.
- An object on the heap also needs a `malloc` and a `delete`. Choose this when the object must exist longer than one block, or when the code that keeps it does not know its exact class.
- For many small values of one kind in a loop, use a struct. For something with its own identity and behaviour that exists for a longer time, use a class.

### What to watch out for

If you know Java:

- `let c = Circle { };` stores the object itself in the variable, on the stack. `let d = c;` is not allowed. `let d = &c;` gives you a pointer to the same object. `alloc` makes an object on the heap, as Java does.
- There is no garbage collector for heap objects. You need one `delete` for each `alloc`.
- An object has 8 bytes in front of its fields, for the table pointer. It has no lock and no hash there.

If you know C:

- The table pointer is the first field of every object, so a `memset` over an object erases it. A class is never part of the C header of a library. C code can receive the address of an object, but it has no declaration of the fields.
- `as` converts a class pointer only to a base class, and costs nothing. `as?` converts to a class below it, and checks the class of the object.

If you know C++:

- An object of a class is never passed or copied by value. It can therefore not lose the fields of the derived class, which C++ calls slicing.
- Every class has a table, also a class without functions. Use a struct for a type without behaviour.
- `==` on two class pointers checks whether they point to the same object. A class cannot change that.

## construct and destruct

### In short

`construct` is a function that runs when an object is made. `destruct` runs when it is destroyed. Use them for two actions that belong together, such as opening and closing a file. The compiler calls `destruct` for you, in whatever way the program leaves the block.

In this example, a booking takes a seat in a hall. When the booking is destroyed, the seat is free again.

```anti
//! name: booking
import anti.io;

struct Hall { free: int }

class Booking
{
	hall: *Hall,

	fn construct(self, keep hall: *Hall) may fail
	{
		if hall.free == 0 {
			fail "the hall is full";
		}
		hall.free -= 1;
		self.hall = hall;
	}

	fn destruct(self) { self.hall.free += 1; }
}

fn visit(keep hall: *Hall) may fail
{
	let mine = try Booking(hall);
	io.println(f"seated, {hall.free} left");
	let friend = try Booking(hall);
	io.println(f"friend seated, {hall.free} left");
}

fn main() -> int
{
	let hall = alloc Hall { free: 1 };
	defer delete(hall);
	visit(hall) catch e {
		io.println(f"sorry, {e.message}");
	};
	io.println(f"afterwards {hall.free} free");
	return 0;
}
```

```text output
seated, 0 left
sorry, the hall is full
afterwards 1 free
```

If a class has a `construct`, you make an object with parentheses: `Booking(hall)`. This `construct` is marked `may fail`, so you must write `try` or handle the error at every call.

The hall has one free seat. The first booking takes it. The second booking fails, and `try` makes `visit` return early with the error. The first booking is still destroyed at that moment, so its seat is free again. The last line of the output shows this.

The word `keep` marks a pointer that a function stores for later use. Here `construct` stores the pointer in `self.hall`. The object behind such a pointer must still exist when it is used later. You therefore usually pass an object that you made with `alloc`, as `main` does with `hall`. The compiler does not accept the address of a local variable for a `keep` parameter. That is so even when both objects would be destroyed at the same time.

You do not need a `construct` when default values and a literal are enough. If you need a cleanup in one place only, and not for every object of a type, use `defer` of [chapter 4]({{% relref "04-flow" %}}).

Cost: one direct call for each `construct` and each `destruct` of the class and its base classes. If a class has no `destruct` and owns nothing, destroying the object at the end of a block costs nothing.

### Compared with Java, C and C++

In C++ a constructor first runs the constructors of the base classes and the members. A destructor runs in the reverse order, also when an exception leaves the block.

In Java a constructor calls `super(...)` as its first statement. Java has no destructor. You call `close` yourself, or you use `try` with resources.

In C you write functions for this, such as `init` and `free`, and call them yourself.

### All the rules

If a class has a `construct`, you can only make an object with `Circle(...)`. If it has none, you can only use the literal `Circle { ... }`. You can write `alloc` in front of both. First the fields get their default values. Then `construct` runs.

- A `construct` without parameters runs when you write `Circle()`. It also runs for the literal of a class that inherits from `Circle` and has no `construct` itself. That literal must still name every field of the base class that has no default value.
- If the `construct` of the base class has parameters or may fail, the class that inherits needs its own `construct`.
- `fn construct(self, args)` has parameters. You then write `Circle(args)` for an object in a variable, or `alloc Circle(args)` for an object on the heap.
- A `construct` without `pub` is private to its module, so only functions in that module can make an object. A class in another module cannot run or call it either. The compiler then gives the error "`construct` is private to `game.units`". This is useful when a module wants to give out its objects through its own functions.
- If a `construct` can fail, you mark it with `may fail`. It fails with a `fail` statement. It succeeds when it reaches its end or a `return`. You handle the error at the call, as for every function that can fail. When it fails, everything that was already built is destroyed. If you used `alloc`, the memory of the object is freed too.
- If a `construct` stores the address of its own object somewhere, you write `construct(keep self)`. You can make such an object only with `alloc`, because it must still exist after the block ends.
- A class has at most one `construct`. If you want a second way to make an object, write a static function with a name. A static function is a function of the class without `self`.
- A `construct` calls the `construct` of its base class with `self.super.construct(args)`. This must be its first statement. If the base can fail, write `try` in front of the call to pass the error on. You cannot handle the error there and continue.
- If the `construct` of the base class has parameters, your class needs a `construct` that makes this call. In all other cases you may leave out the call. The fields of the base class then keep their default values. Your `construct` must set the base fields that have no default.
- When a `construct` succeeds, every field without a default value must have been set. Fields and arrays that contain objects of a class are an exception. The compiler fills them with `T { }` or `T()` if the class allows that, so you do not have to set them.

You write the destructor as `fn destruct(self)`. It cannot fail. You never call the destructor of the base class in it, because the compiler does that for you.

`delete(p)` destroys a heap object in this order:

1. It runs `destruct` of the class.
2. It destroys the `own` fields, which [chapter 11]({{% relref "11-ownership" %}}) describes. It starts with the field that is declared last.
3. It destroys the objects that are stored directly in fields. It again starts with the last one.
4. It repeats these three steps for each base class, from the nearest to the farthest.
5. It frees the memory of the object.

A local object is destroyed at the end of its block, however the program leaves the block. This happens if the class or one of its base classes has a `destruct` or an `own` field. It also happens if a field contains an object that must be destroyed. The first four steps are the same. The fifth is not needed.

When the `destruct` of a base class runs, the fields of the derived class are already destroyed. This has some consequences.

- If the `destruct` of the base class calls a function of the object, the function of the base class runs. `as?` and `type_name()` also treat the object as an object of the base class.
- If the function is abstract in the base class, there is nothing to run. The program stops and names the function.
- A pointer to an interface that you made before the `delete` still leads to the functions of the derived class. Do not call a function through a stored interface pointer in a `destruct`.

You cannot call `destruct` by its name. Call `delete`, which runs it.

If a `construct` fails, the `destruct` of that class does not run for the object. Only the parts that were built before the failure are destroyed. These are the fields that were already set, and each base class whose `construct` finished. For those base classes, `destruct` does run.

```anti
//! name: build
import anti.io;
import anti.lang;

class Base
{
	pub id: int = 7,

	fn construct(self)
	{
		io.println("construct Base");
	}

	fn destruct(self)
	{
		io.println("destruct Base");
	}
}

class Part
{
	pub tag: int = 0,

	fn destruct(self)
	{
		io.println(f"destruct Part {self.tag}");
	}
}

class Named inherits Base
{
	pub name: str,
	pub part: Part,
	own buffer: ?*Part = none,

	fn construct(self, keep name: str) may fail
	{
		self.super.construct();
		if name.len == 0 {
			fail "a name is not empty";
		}
		self.name = name;
		self.part.tag = 1;
		self.buffer = alloc Part { tag: 2 };
		io.println("construct Named");
	}

	fn destruct(self)
	{
		io.println("destruct Named");
	}
}

pub class Meter
{
	pub total: int = 0,

	fn construct(self, start: int)
	{
		self.total = start;
	}

	fn destruct(self)
	{
		self.total = 0;
	}
}

pub fn meter(start: int) -> *Meter
{
	return alloc Meter(start);
}

pub fn end(m: *Meter)
{
	delete(m);
}

fn scoped()
{
	let n = Named("local") catch fatal;
	io.println("end of scope");
}

fn main() -> int
{
	let p = alloc Named("heap") catch fatal;
	delete(p);
	io.println("--");
	scoped();
	io.println("--");
	let bad = alloc Named("") catch e {
		io.println(f"failed: {e.message}");
		return 0;
	};
	delete(bad);
	return 1;
}
```
```text output
construct Base
construct Named
destruct Named
destruct Part 2
destruct Part 1
destruct Base
--
construct Base
construct Named
end of scope
destruct Named
destruct Part 2
destruct Part 1
destruct Base
--
construct Base
destruct Part 0
destruct Base
failed: a name is not empty
```

The output has three parts, separated by `--`.

In the first part, `delete(p)` destroys a heap object. `destruct Named` runs first. Then `buffer` is destroyed, which is `Part 2`, because it is an `own` field. Then comes `part`, which is `Part 1`, and at the end the base class.

In the second part, `scoped` makes a local object. It is destroyed in the same order at the end of the block.

In the third part, the `construct` of `Base` finishes, and the `construct` of `Named` fails because the name is empty. `destruct Named` does not run, because that `construct` did not finish. The fields of `Named` are destroyed first. `part` contains a `Part` with the tag 0, and `buffer` contains `none`. Then `destruct Base` runs, because the `construct` of `Base` did finish.

A field that a `construct` sets before its `fail` is destroyed in the same way. A local variable of the `construct` is not a field. If it contains something that you must free when the function fails, use a `defer` with a flag. [Chapter 4]({{% relref "04-flow" %}}) shows how.

The compiler gives an error for each of the following programs.

```anti refused
//! error: `Size` has one `construct`, and every other maker is a static function
class Size
{
	pub w: int = 0,

	fn construct(self, w: int) { self.w = w; }

	fn construct(self) { }
}
```

```anti refused
//! error: `construct` of `Size` returns `none` before it sets `w`
class Size
{
	pub w: int,

	fn construct(self, w: int)
	{
		if w > 0 {
			self.w = w;
		}
	}
}
```

```anti refused
//! error: `Square` must call the `construct` of `Shape`
class Shape
{
	pub side: int = 0,

	fn construct(self, side: int) { self.side = side; }
}

class Square inherits Shape
{
	fn construct(self) { }
}
```

```anti refused
//! error: `self.super.construct` is called at the top of the body of `construct`
class Base
{
	pub id: int = 0,

	fn construct(self, id: int) { self.id = id; }
}

class Derived inherits Base
{
	pub extra: int = 0,

	fn construct(self, id: int)
	{
		self.extra = id;
		self.super.construct(id);
	}
}
```

```anti refused
//! error: `Size.construct` may fail and its error is not handled
class Size
{
	pub w: int = 0,

	fn construct(self, w: int) may fail
	{
		if w < 0 {
			fail "negative";
		}
		self.w = w;
	}
}

fn make() -> int
{
	let s = Size(1);
	return s.w;
}
```

```anti refused
//! error: `Size` has no `construct`, write `Size { ... }`
class Size { pub w: int = 0, }

fn make() -> int
{
	let s = Size(1);
	return s.w;
}
```

```anti refused
//! error: `Size` has a `construct`, write `Size(...)`
class Size
{
	pub w: int = 0,

	fn construct(self, w: int) { self.w = w; }
}

fn make() -> int
{
	let s = Size { w: 1 };
	return s.w;
}
```

```anti refused
//! error: `destruct` is never called directly, use `delete`
class Handle
{
	pub fd: int = 0,

	fn destruct(self) { }
}

fn close(h: *Handle)
{
	h.destruct();
}
```

```anti refused
//! error: `destruct` cannot fail
class Size
{
	pub w: int = 0,

	fn destruct(self) may fail { }
}
```

### How the compiler implements it

For `alloc Meter(start)`, the compiler writes the same instructions as in the previous section: it reserves memory and stores the fields. After that it adds a direct call of `construct`. A direct call jumps to a fixed address, without looking up the function in a table.

```ir excerpt=build target=linux-x86_64 mode=release
fn build.meter(%0: i64) -> ptr {
b0:
    %1 = call ptr @malloc(size_of build.Meter)
...
    %3 = addr @build.Meter.table:written
    store ptr %3, %1 !table
    %4 = ptradd %1, offset_of build.Meter.total
    store i64 0, %4
    call void @build.Meter.construct(%1, %0)
    ret ptr %1
}
fn build.end(%0: ptr nonnull deref(size_of build.Meter)) {
b0:
    %1 = addr @build.Meter.descriptor:written
    call void @anti_rt_delete(%0, %1)
```

In `build.meter` you see the `malloc`, the store of the table pointer and the store of the default value 0 into `total`. Then comes the call of `construct`. The 0 is stored even though this `construct` overwrites it. `construct` is an ordinary function whose first parameter is `self`. The call can be direct, because the compiler knows the class of a new object.

In `build.end`, `delete(m)` is one call of `anti_rt_delete`. Its arguments are the object and the descriptor of `Meter`, the class in the type of the pointer. The object itself may have a class that inherits from `Meter`. The runtime therefore reads the table of the object and calls entry 3. Entry 3 is the function `destroy`, which the compiler writes for every class. This is the one for `Named` in the same program.

```ir excerpt=build target=linux-x86_64 mode=release
fn build.Named.destroy(%0: ptr) {
b0:
    call void @build.Named.destruct(%0)
    %1 = ptradd %0, offset_of build.Named.buffer
    %2 = load ptr %1
    %3 = addr @build.Part.descriptor:written
    call void @anti_rt_delete(%2, %3)
    store ptr 0, %1
    %4 = ptradd %0, offset_of build.Named.part
...
    call void @build.Part.destroy(%4)
    %8 = call ptr @llvm.launder.invariant.group.p0(%0)
    %9 = addr @build.Base.table:written
    store ptr %9, %8 !table
    call void @build.Base.destruct(%8)
```

- The function first calls `Named.destruct`. At the end it calls `Base.destruct`, after the fields of `Named` are destroyed. Both are direct calls.
- `buffer` is an `own` field. `anti_rt_delete` destroys the `Part` it points to and frees its memory.
- `part` is stored inside the object. The function `destroy` of its class destroys it, and no memory is freed.
- Before `Base.destruct` runs, the object gets the table of `Base`. A function call in that `destruct` therefore reaches the functions of `Base`. If a base class has no `destruct`, the table is not changed.

The compiler uses the same function for a local object. At the end of the block of `scoped`, the program calls the teardown of `n` without freeing memory.

In the source of the compiler: `lower_run_construct` of `src/antic/lower_class.c` writes the calls of `construct`. `teardown_level`, `level_tables` and `lower_destroy_owned` of `src/antic/lower_owning.c` write the teardown of each class and of local variables. In the runtime, `anti_rt_delete` and `anti_rt_destroy` are in `src/rt/object.c`.

### What it costs

| What | Dev build | Release build |
|---|---|---|
| A `construct` | one direct call for the class and for each base class that has one | the same, or the call is replaced by its code |
| `alloc T(args)` | one `malloc`, the stores and the calls of `construct` | the same |
| `alloc T(args)` that fails | one `free`, and the work for the error | the same |
| `delete(p)` | one call of `anti_rt_delete`, one call through the table for the teardown, one direct call per `destruct`, and one `free` | the same |
| Each `own` pointer field | one call of `anti_rt_delete` | the same |
| Each field that contains an object | one direct call of its teardown | the same |
| Each base class with a `destruct` | one store of a table pointer | the same |
| The end of a block with a local object that owns something | the teardown without the `free` | the same |
| Heap memory for an object in a variable | 0 | 0 |
| Checks that the compiler adds | whether the table pointer is zero, before each teardown. The check is in `anti_rt_delete` or at the place itself. If it is zero, the program stops and names the class | the same |

If a class and its base classes have no `destruct` and own nothing, there is nothing to do at the end of a block. A local object of such a class costs nothing there.

This list helps you choose how to make an object and how to end its use.

- A literal with default values calls no function of the class. It only costs the stores of the fields.
- A `construct` without parameters runs for every `Circle()`. It also runs for every literal of a class below it that has no `construct`. It costs one direct call. Use it when something must be true for every object of the class.
- A class can have only one `construct`, with or without parameters. If you need a second way to make an object, write a static function that makes it with `alloc` and returns the pointer.
- `destruct` runs for every object of the class, at `delete` or at the end of a block. If you need the cleanup in only one place of one function, use `defer` of [chapter 4]({{% relref "04-flow" %}}).

### What to watch out for

If you know Java:

- You know when `destruct` runs: at `delete`, or at the end of the block of a local object. It is not a finalizer that runs at some later time.
- You make an object with `Circle(2.0)`, without `new`. To make it on the heap, write `alloc Circle(2.0)`.
- If the `construct` of the base class has parameters, the derived class must call it as its first statement. If you forget the call, the compiler gives an error.

If you know C:

- `delete(p)` also frees everything that the object owns through its `own` fields. If you call `delete` for such a field too, the memory is freed twice.
- `alloc T { }` never returns null, so you do not have to check the result.

If you know C++:

- When a `construct` fails, the destructor runs for each base class whose `construct` finished, and the fields that were already set are destroyed. The destructor of the class itself does not run. This is the same as in C++. For something in a local variable, use a `defer` with a flag.
- An object is destroyed as in C++: first `destruct` of the class, then its fields, then its base class. The order of the fields is different. Anti destroys all `own` fields first, and then the objects that are stored inside. In each group it starts with the last one. C++ destroys all members in one reverse order.
- There is no copy constructor and no move constructor, because an object of a class is never copied. If you want to copy something, make it a struct.

## Fields and methods

### In short

A function in the body of a class has a first parameter `self`. This is a pointer to the object that the function works on. You reach the fields of the object with `self.name`.

A class can inherit from another class. It then has all fields and functions of that base class. To replace a function of the base class, write `concrete fn`. In Java you mark such a function with `@Override`, but in Anti the word is required. You do not write `pub` in front of it, because the function stays as visible as the one it replaces.

```anti
//! name: payroll
import anti.io;

class Employee
{
	pub name: str,
	pub salary: int,

	pub fn pay(self) -> int
	{
		return self.salary / 12;
	}
}

class Manager inherits Employee
{
	pub bonus: int = 0,

	concrete fn pay(self) -> int
	{
		return self.super.pay() + self.bonus;
	}
}

fn print_pay(who: *Employee)
{
	io.println(f"{who.name} gets {who.pay()}");
}

fn main() -> int
{
	let ann = Employee { name: "ann", salary: 36000 };
	let bob = Manager { name: "bob", salary: 48000, bonus: 500 };
	print_pay(&ann);
	print_pay(&bob);
	return 0;
}
```

```text output
ann gets 3000
bob gets 4500
```

`Manager` inherits from `Employee` and replaces `pay`. In the new `pay`, `self.super.pay()` calls the function of the base class, and then the bonus is added.

`print_pay` accepts a `*Employee` and does not know the class `Manager`. For `bob`, the call `who.pay()` still runs the `pay` of `Manager`, because the object is a `Manager`.

Use a base class when the new class is a special case of the old one and needs the same fields. If types have only their behaviour in common, use an interface.

Cost: reading a field is one read of memory. For a call through a pointer, such as `who.pay()`, the program first looks up the function in the table of the object. That takes two reads of memory. A call on the variable itself, `bob.pay()`, goes directly to the function.

### Compared with Java, C and C++

In Java a method is virtual, unless it is `private`, `static` or `final`. Virtual means that the class of the object decides which function runs. The virtual machine skips the lookup when it sees only one possible function. In C++ a member function is only virtual if you declare it with `virtual`. In both languages you can use a field without writing `this`. In C you pass the struct to the function as an ordinary first argument.

### All the rules

A function of a class has `self` as its first parameter. The type of `self` is `*Class`, and you do not write it. You always write `self.x` for a field. A name without `self`, such as `x`, means a local variable, a parameter, a constant of the class or something that the module declares.

You can write these kinds of functions and constants in a class:

- `pub fn` declares a function that every module can call. It gets an entry in the table of the class.
- `fn` without `pub` declares a function that is private to the module. It also gets an entry in the table. A class in the same module can replace it with `concrete fn`, and the new function is private too. A class in another module can use the same name for a function of its own. The two functions then have nothing to do with each other.
- `abstract fn f(self) -> R;` declares a function without a body. It can be `pub` or private, and it always gets an entry in the table. It must have `self`, because it can only be called through the table of an object. A class with an abstract function must be an `abstract class`.
- Only a class in the same module can write the body of a private abstract function. If a class still has such a function without a body, you cannot inherit from that class in another module.
- `concrete fn f(self)` replaces a function of a base class. It is `pub` or private, like the function that it replaces. The word is required in both directions. The compiler gives an error if you replace a function without `concrete`, and also if a `concrete fn` replaces nothing.
- A function without `self` is static. You call it with the name of the class, as in `Circle.unit()`.
- `const NAME: T = e;` declares a constant of the class, such as `UNIT`. Inside the class you write only `UNIT`. You can use it in other constants, in the type and the default value of a field, and in every function. Outside the class you write `Shape.UNIT`. A class that inherits from `Shape` must write that too. `self.UNIT` is not allowed.
- If a local variable or a parameter has the same name as the constant, the name means the variable or parameter. If something in the module has the same name, the name means the constant.
- `self.super.f(args)` calls the function of the base class directly.
- `let f = c.scaled;` is not allowed. A function of an object cannot be stored as a value, because the value could still be used after the statement that made it. Call it with `c.scaled()`. If you need a function value, write a closure that calls `c.scaled()`.

A field can have a default value, as in `pub r: f32 = 1.0`. The default must be a constant expression. Every literal that does not name the field uses it.

A field can also contain an object of another class, such as `part: Part`. These rules apply to it:

- If the field has no default value, it starts as `Part { }` or `Part()`.
- The default can be a literal, as in `part: Part = Part { tag: 3 }`.
- If the `construct` of `Part` has parameters, the literal of the outer class must give the field a value: `Car { part: Part(3) }`.
- If the outer class has a `construct`, you cannot make it with a literal. It can therefore not contain a `Part` whose `construct` has parameters.
- If the `construct` of `Part` may fail, no class can contain a `Part` directly.
- In the last two cases, use a pointer marked with `own`, which [chapter 11]({{% relref "11-ownership" %}}) describes.

Every object has its own fields. If you need one value for a whole module, use a module variable of [chapter 3]({{% relref "03-values" %}}).

For `v.f(args)` the compiler searches for `f` in the class, and then in the base classes, starting with the nearest. A function of the module that is not in the class is called as `f(&v)`.

You can also name the class and pass the object yourself, as in `Ticket.price(p)`. This always calls the function of `Ticket`. That is so even when `p` points to an object of a derived class that replaces the function. `p.price()` calls the function of the class that the object has.

```anti
//! name: tickets
import anti.io;

class Ticket
{
	pub cents: int = 1000,

	pub fn price(self) -> int { return self.cents; }
}

class ChildTicket inherits Ticket
{
	concrete fn price(self) -> int { return self.cents / 2; }
}

fn show(ticket: *Ticket)
{
	io.println(f"to pay {ticket.price()}, full price {Ticket.price(ticket)}");
}

fn main() -> int
{
	let adult = Ticket { };
	let child = ChildTicket { };
	show(&adult);
	show(&child);
	return 0;
}
```

```text output
to pay 1000, full price 1000
to pay 500, full price 1000
```

For the child ticket, `ticket.price()` runs the function of `ChildTicket` and returns 500. `Ticket.price(ticket)` runs the function of `Ticket` for the same object and returns 1000.

You should normally write `p.price()`. Use the other form only when you need the function of one specific class. An abstract function has no body, so a call such as `Shape.area(p)` is not allowed.

If a field contains an object, you reach its members through the field, as in `car.engine.start()`. You cannot leave out the name of the field. Some languages can add the members of a field to the outer class, but Anti cannot. The word `use` in front of a field is a compiler error.

You declare every type at the level of the module, and never inside a class. If only one class needs a type, declare it in the same module without `pub`.

```anti
class Engine
{
	pub power: int = 90,

	pub fn start(self) -> int { return self.power; }
}

class Base
{
	pub fn describe(self) -> int { return 1; }
}

struct Wheel { size: int }

class Car inherits Base
{
	pub engine: Engine,
	spare: Wheel = Wheel { size: 16 },

	concrete fn describe(self) -> int
	{
		return self.super.describe() + self.spare.size;
	}
}

fn drive(c: *Car) -> int
{
	return c.engine.start() + c.engine.power + c.describe();
}
```

`Car` contains an `Engine` in its field `engine`. The function `drive` reaches `start` and `power` through that field. `Wheel` has no `pub`, so it is private to the module. `self.super.describe()` calls the function of `Base`.

The next program uses all these kinds of functions together. The part "How the compiler implements it" below shows how the compiler translates it.

```anti
//! name: calls
import anti.io;

pub abstract class Shape
{
	pub scale: f32 = 1.0,
	const UNIT: f32 = 1.0;

	abstract fn area(self) -> f32;

	pub fn scaled(self) -> f32
	{
		return self.area() * self.scale;
	}

	fn doubled(self) -> f32
	{
		return 2.0 * self.scale;
	}
}

pub class Circle inherits Shape
{
	pub r: f32 = 1.0,

	concrete fn area(self) -> f32
	{
		return 3.0 * self.square();
	}

	fn square(self) -> f32
	{
		return self.r * self.r;
	}

	pub fn unit() -> *Circle
	{
		return alloc Circle { r: Shape.UNIT };
	}
}

pub class Box inherits Shape
{
	pub w: f32 = 1.0,
	pub h: f32 = 1.0,

	concrete fn area(self) -> f32
	{
		return self.w * self.h;
	}
}

pub abstract class Counter
{
	pub count: int = 0,

	abstract fn step(self) -> int;
}

pub class Up inherits Counter
{
	concrete fn step(self) -> int
	{
		self.count += 1;
		return self.count;
	}
}

pub fn any_area(s: *Shape) -> f32
{
	return s.area();
}

pub fn twice(s: *Shape) -> f32
{
	return s.doubled();
}

pub fn circle_area(c: *Circle) -> f32
{
	return c.area();
}

pub fn advance(c: *Counter) -> int
{
	return c.step();
}

fn main() -> int
{
	let c = Circle.unit();
	c.r = 2.0;
	c.scale = 0.5;
	let b = Box { w: 3.0, h: 4.0 };
	let u = Up { };
	let first = advance(&u);
	io.println(f"area {any_area(c)} {any_area(&b)} {circle_area(c)}, scaled {c.scaled()} {c.scaled()}, twice {twice(&b)}, step {first} {advance(&u)}");
	delete(c);
	return 0;
}
```
```text output
area 12 12 12, scaled 6 6, twice 2, step 1 2
```

`any_area` returns the area of a `Circle` and of a `Box`, because both classes write a body for the abstract function `area`. `scaled` is a function of `Shape`. For the circle it calls the `area` of `Circle`, multiplies 12 by the scale 0.5 and returns 6. `Circle.unit()` is a static function, so it is called without an object.

The compiler gives an error for each of the following programs.

```anti refused
//! error: unknown name `r`
class Circle
{
	pub r: f32 = 1.0,

	pub fn twice(self) -> f32 { return r * 2.0; }
}
```

```anti refused
//! error: `Loud.speak` replaces `Animal.speak` and needs `concrete`
class Animal
{
	pub fn speak(self) -> int { return 1; }
}

class Loud inherits Animal
{
	pub fn speak(self) -> int { return 2; }
}
```

```anti refused
//! error: `Loud.run` is `concrete` and replaces nothing
class Animal { pub legs: int = 4, }

class Loud inherits Animal
{
	concrete fn run(self) -> int { return 2; }
}
```

```anti refused
//! error: `abstract fn make` takes `self` as its first parameter
abstract class Shape
{
	abstract fn make() -> int;
}
```

```anti refused
//! error: `Wheel` stands in the body of `Car`, and a type is declared at module level
class Car
{
	struct Wheel { size: int }

	spare: int = 16,
}
```

A library can contain a class with a private function. If you call that function from another module, the compiler says that it is private and names the module that declares it.

The next program contains a different mistake. A `Car` contains an `Engine`, but it does not inherit from it. A `*Car` is therefore not a `*Engine`. The function would have to return `&c.engine`.

```anti refused
//! error: expected `*Engine`, found `*Car`
class Engine
{
	pub fn start(self) -> int { return 1; }
}

class Car { pub engine: Engine, }

fn engine_of(c: *Car) -> *Engine
{
	return c;
}
```

### How the compiler implements it

A field has a fixed offset in the struct of its class: its distance in bytes from the start of the object. Reading a field of an object is therefore the same as reading a field of a struct.

A function call has one of two forms: a direct call, or a call through the table. This excerpt shows calls through the table in a dev build.

```ir excerpt=calls target=linux-x86_64 mode=dev
fn calls.any_area(%0: ptr nonnull deref(size_of calls.Shape)) -> f32 {
b0:
    %1 = load ptr %0 !table
    %2 = eq i8 %1, 0
    branch %2, b1, b2
b1:
    %3 = addr @calls.37
    call void @anti_rt_table_check_failed(%3, 27)
    unreachable
b2:
    %4 = mul i64 4, size_of ptr
    %5 = ptradd %1, %4
    %6 = load ptr %5 !entry
    %7 = call f32 %6 via @calls.fn.0(%0) table @calls.Shape.descriptor:written 4
    ret f32 %7
}
fn calls.twice(%0: ptr nonnull deref(size_of calls.Shape)) -> f32 {
...
    %4 = mul i64 6, size_of ptr
```

`any_area` calls `s.area()` for a `*Shape`. The compiler does not know the class of the object, so the program has to look up the function.

- `load ptr %0 !table` reads the table pointer from the object.
- The comparison with 0 and the block `b1` are the check of a dev build. They stop the program if the table pointer is zero.
- `mul i64 4, size_of ptr` calculates the position of the entry in the table: 4 times the size of a pointer. `area` is entry 4, because it is the first function with `self` that these classes declare. The descriptor and the three functions of `Object` come before it.
- `load ptr %5 !entry` reads the address of the function. The next line calls it, with the object as `self`. The words after the arguments name the class and the entry. A later step of the compiler uses them.

`twice` calls the private function `doubled`. Private functions are in the table too, so the call has the same form. It uses entry 6.

A release build has an extra step, the whole-program pass. It looks at the IR of all modules together. For each call through a table, it checks which functions the call can reach. If there is only one, the pass replaces the call by a direct call.

```asm excerpt=calls target=linux-x86_64 mode=release keep=functions
<calls.any_area>:
...
movq (%rdi), %rax
jmpq *0x20(%rax)
...
<calls.twice>:
vmovss 0x8(%rdi), %xmm0
vaddss %xmm0, %xmm0, %xmm0
...
<calls.circle_area>:
vmovss 0x10(%rdi), %xmm0
vmulss %xmm0, %xmm0, %xmm0
vmulss (%rip), %xmm0, %xmm0
retq
...
<calls.advance>:
movq 0x8(%rdi), %rax
incq %rax
movq %rax, 0x8(%rdi)
retq
```

- `any_area` still looks up the function, because both `Circle` and `Box` have their own `area`. It loads the table and jumps to the function at `0x20`, which is 4 times 8. It uses a jump and not a call, because nothing is left to do afterwards.
- `twice` contains the code of `doubled` itself, because no class replaces that function. Putting the code of a function in the place of a call is called inlining.
- `circle_area` calls `area` for a `*Circle`. No class below `Circle` replaces the function, so the call is direct. The optimizer `opt` then inlines `area` and the private function `square`. Three instructions and a return remain.
- `advance` calls `step` for a `*Counter`, which is an abstract class. `Up` is the only class in the program that writes a body for `step`. The pass therefore calls `Up.step` directly, and `opt` inlines it.

Only a release build does this, in `whole_program` of `src/antic/whole.c`. A dev build compiles one module at a time, so it keeps every call through a table.

In the source of the compiler: `lower_load_table` of `src/antic/lower_expr.c` loads the table and writes the check of the dev build. `devirtualise` of `src/antic/whole.c` makes calls direct. `docs/notes/whole-program.md` explains the choices of this pass.

### What it costs

| What | Dev build | Release build |
|---|---|---|
| Reading or writing a field | one load or store at a fixed offset | one instruction |
| Calling a static function | one direct call | one direct call, or the function is inlined |
| Calling a function with `self` through a pointer | two loads, one check of the table pointer, and one call to the address that was loaded | two loads and that call, or a direct call if only one function is possible |
| Calling a function with `self` on the object itself | one direct call, because the compiler knows the class | the same, or the function is inlined |
| Memory for each function with `self` | 8 bytes in the table of the class and of every class below it | the same |
| Heap memory and calls of the runtime | 0 | 0 |
| Checks that the compiler adds | whether the table pointer is zero, before a call through the table | none |

This list helps you choose what kind of function to write.

- A static function is called directly in every build, and `opt` may inline it.
- A function with `self` has an entry in the table, whether it is private or `pub`. Called through a pointer, it costs two loads and an indirect call in a dev build. A release build keeps this cost only when more than one class provides the function. Use such a function for behaviour that a derived class can change.
- A function of the module that has the object as its first parameter is always called directly. It can use all members of the class, also the private ones. Use it for an operation that does not need to be a part of the class.
- A closure of [chapter 5]({{% relref "05-functions" %}}) that calls `c.scaled()` is a function value. It also stores which variables it uses.

### What to watch out for

If you know Java:

- You must write `self` in the parameter list and in front of every field.
- A function is private unless you write `pub`. In Java a method without a modifier is visible in the whole package.
- To replace a function you must write `concrete`. If a function has the same name as an inherited one and no `concrete`, the compiler gives an error. In Java it would replace the method without a message.
- In a derived class you write `Shape.UNIT` for a constant of the base class. In Java you can use an inherited `static final` field by its name only.

If you know C:

- `self` is the pointer to the struct that you would pass to a C function. With `Ticket.price(&t)` you pass it yourself, as in C. This calls the function of `Ticket` directly. `p.price()` on a pointer looks up the function in the table.

If you know C++:

- Every function with `self` is virtual, also a private one, and you do not mark it. Outside the module, only a `pub` function can be replaced. A release build finds out itself which calls can be direct.
- A release build may call the function of an abstract class directly, if only one class provides it. If you add a second class that provides it, the calls go through the table again.

## Interfaces

### In short

An interface is a list of functions that a type must have. It contains nothing else. A class or a struct declares with `implements` that it has these functions, and then you must write all of them. A function that accepts a pointer to the interface works with every such type. This includes types that somebody writes later.

```anti
//! name: checkout
import anti.io;

interface Discount
{
	fn apply(self, cents: int) -> int;
}

struct Percent implements Discount
{
	off: int,

	pub fn apply(self, cents: int) -> int { return cents - cents * self.off / 100; }
}

class Voucher implements Discount
{
	cents: int,

	pub fn apply(self, cents: int) -> int
	{
		let off = self.cents;
		self.cents = 0;
		return cents - off;
	}
}

fn to_pay(cents: int, first: *Discount, second: *Discount) -> int
{
	return second.apply(first.apply(cents));
}

fn main() -> int
{
	let sale = Percent { off: 10 };
	let voucher = Voucher { cents: 500 };
	io.println(f"first order {to_pay(4000, &sale, &voucher)}");
	io.println(f"second order {to_pay(4000, &sale, &voucher)}");
	return 0;
}
```

```text output
first order 3100
second order 3600
```

`to_pay` accepts any two discounts. It does not know the types `Percent` and `Voucher`. `&sale` has the type `*Percent`. The compiler converts it to a `*Discount`, because `Percent` implements that interface.

In the first order, the price of 4000 becomes 3600 after 10 percent, and 3100 after the voucher of 500. `apply` sets the value of the voucher to 0. The second order therefore only gets the 10 percent.

Use an interface when you only know the type while the program runs, for example when one list contains objects of different types. If the compiler knows the type at each call, you can use a generic with a constraint of [chapter 10]({{% relref "10-generics" %}}). It calls the function directly.

Cost: an interface does not make an object larger. A pointer to an interface is 16 bytes. It contains the address of the object and the address of a table with the functions for its type. A call reads the function from that table. This lookup is called dispatch. If only one type in the program implements the interface, a release build calls the function directly.

### Compared with Java, C and C++

In Java a class can implement any number of interfaces. When you call a method through an interface, the virtual machine searches for it in the class of the object. It remembers earlier results to make this faster.

In C++ a class can inherit from more than one base class. The object then contains a vtable pointer for each of them. A pointer to the second base class points into the middle of the object. A virtual call through it needs a small extra function, a thunk, that corrects `this`.

C has no interfaces. You use a struct with function pointers and a pointer to your data.

### All the rules

An interface contains only functions. Each function has `self` as its first parameter and has no body. Fields, constants and functions with a body are not allowed.

You name the interfaces in the header of a class or a struct, as in `implements Drawable, Named`. If the class has a base class, `implements` comes after `inherits`. The type must have each function of these interfaces as a `pub fn`, with the same name, parameters and result.

- The functions of an interface are always public. You do not write `pub` in the interface. In the type you must write it, because a private function does not count.
- A class also implements the interfaces of its base class. A derived class replaces such a function with `concrete fn`, like every other function.
- If two interfaces declare the same function with the same parameters and result, you write the function once for both. If the name is the same but the parameters or the result differ, one type cannot implement both.
- A pointer to an interface consists of two addresses. The first is the address of the object. The second is the address of a table with the functions of the interface for the type of that object.
- `&c` becomes a `*Drawable` when that type is expected, or when you write `as`. A pointer to one interface cannot be converted to a pointer to another interface.
- `?*Drawable` can also be `none`, and is still two addresses large. `delete(d)` destroys the object and frees its memory, whatever type it has.
- `==` on two pointers to the same interface checks whether they point to the same object.

`*d` and `d[i]` are not allowed for a pointer to an interface. They would read a value of type `Drawable`, and no such value exists. An interface only lists functions. The object itself always has the type of a class or a struct.

C has no interfaces. An `export fn`, which C code can call, can therefore not have an interface as a parameter.

```anti
//! name: faces
import anti.io;

pub interface Drawable
{
	fn draw(self) -> int;
	fn above(self, other: int) -> bool;
}

pub interface Named
{
	fn rank(self) -> int;
}

pub class Circle implements Drawable, Named
{
	pub r: int = 1,
	pub layer: int = 0,

	pub fn draw(self) -> int
	{
		return self.r * 2;
	}

	pub fn above(self, other: int) -> bool
	{
		return self.layer > other;
	}

	pub fn rank(self) -> int
	{
		return self.r + 100;
	}
}

pub struct Square implements Drawable
{
	side: int,

	pub fn draw(self) -> int
	{
		return self.side * 4;
	}

	pub fn above(self, other: int) -> bool
	{
		return false;
	}
}

pub fn render(d: *Drawable) -> int
{
	return d.draw();
}

pub fn rank_of(n: *Named) -> int
{
	return n.rank();
}

pub fn either(c: *Circle, s: *Square, round: bool) -> int
{
	let d: *Drawable = s;
	if round {
		d = c;
	}
	return render(d);
}

pub fn rank_of_circle(c: *Circle) -> int
{
	return rank_of(c);
}

fn main() -> int
{
	let c = Circle { r: 5, layer: 2 };
	let s = Square { side: 3 };
	let d: *Drawable = &c;
	let e: *Drawable = &c;
	io.println(f"render {render(d)} {either(&c, &s, false)}, rank {rank_of_circle(&c)}, direct {c.draw()}, above {d.above(1)} {d.above(5)}, same {d == e}");
	io.println(f"sizes: pointer {size_of(*Drawable)}, Circle {size_of(Circle)}, Square {size_of(Square)}");
	return 0;
}
```
```text output
render 10 12, rank 105, direct 10, above true false, same true
sizes: pointer 16, Circle 24, Square 8
```

`render` works with a `Circle` and with a `Square`, although one is a class and the other a struct. `d` and `e` point to the same object, so `same` is true.

The second line shows that an interface does not make an object larger. A `Circle` contains its table pointer and two fields, which is 24 bytes. A `Square` contains only its field of 8 bytes.

The compiler gives an error for each of the following programs.

```anti refused
//! error: `Circle` implements `Drawable` and gives no `pub fn draw` of the signature `fn() -> int`
interface Drawable
{
	fn draw(self) -> int;
}

class Circle implements Drawable
{
	pub r: int = 1,
}
```

```anti refused
//! error: `Point` is no interface
class Point { pub x: int = 0, }

class Circle implements Point { }
```

```anti refused
//! error: `Circle` implements `Drawable` twice
interface Drawable
{
	fn draw(self) -> int;
}

class Circle implements Drawable, Drawable
{
	pub fn draw(self) -> int { return 1; }
}
```

```anti refused
//! error: `Step` and `Flag` declare `go` with two signatures, and `Both` implements both
interface Step
{
	fn go(self) -> int;
}

interface Flag
{
	fn go(self) -> bool;
}

class Both implements Step, Flag
{
	pub fn go(self) -> int { return 1; }
}
```

### How the compiler implements it

In the IR, a pointer to an interface is a struct of two pointers. It is the same struct for every interface.

```ir excerpt=faces target=linux-x86_64 mode=release
type interface pointer = struct { object: ptr, table: ptr }
...
type faces.Circle = struct { super: anti.lang.Object, r: i64, layer: i64 }
...
fn faces.render(%0: agg interface pointer) -> i64 {
b0:
    %1 = load ptr %0
    %2 = ptradd %0, size_of ptr
    %3 = load ptr %2
    %4 = mul i64 2, size_of ptr
    %5 = ptradd %3, %4
    %6 = load ptr %5 !entry
    %7 = call i64 %6 via @faces.fn.0(%1) table @faces.Drawable.interface:written 2
    ret i64 %7
...
    %1 = load ptr %0 !table
    %2 = mul i64 8, size_of ptr
    %3 = ptradd %1, %2
    %4 = load ptr %3 !entry
    store ptr %0, %5
```

The first line shows this struct. `object` is the address of the object, and `table` is the address of the table with its functions.

The function `render` calls `d.draw()`. It works in these steps.

1. `%1` is the address of the object, and `%3` is the address of the table.
2. `%6` is entry 2 of that table, which contains the address of `draw`.
3. The line with `call` calls `draw` and passes the object to it. For a `Circle` the function is `Circle.draw` itself, with no extra function in between.

The last five lines are from `rank_of_circle`. It has a `*Circle` and needs a `*Named`, so it must find the table for `Named`. The object may have a class below `Circle`, with other functions. Only the object itself knows which table is the right one. The program therefore first loads the table of the class from the object. Entry 8 of that table contains the address of the table for `Named`.

For a struct the compiler knows the table already, because no type can inherit from a struct.

Each type has one table for each interface that it implements. In the LLVM text, `Circle` has the table of the class and a separate table for `Drawable`. `Square` is a struct, so it only has the table for `Drawable`.

```llvm excerpt=faces target=linux-x86_64 mode=dev
@faces.Circle.table$3awritten = hidden constant
...
@faces.Circle.faces.Drawable.table$3awritten = hidden constant
...
@faces.Square.faces.Drawable.table$3awritten = hidden constant
```

Such a table has this content:

- Entry 0 is the teardown of the class, which `delete` calls. For a struct it is null, because a struct has no teardown.
- Entry 1 is the address of the descriptor of the type.
- Then come the functions of the interface, in the order in which the interface declares them.

The table of the class itself ends with one entry for each interface. That entry contains the address of the table for the interface.

```asm excerpt=faces target=linux-x86_64 mode=release keep=functions
<faces.either>:
testb $0x1, %dl
je
movq (%rdi), %rax
movq 0x38(%rax), %rax
jmpq *0x10(%rax)
leaq
movq %rsi, %rdi
jmpq *0x10(%rax)
...
<faces.rank_of_circle>:
movq 0x8(%rdi), %rax
addq $0x64, %rax
retq
```

- `render` is inlined into `either`. The code jumps to the function in entry 2, at offset `0x10` of the table. For the `Circle`, it first reads that table from the table of the object. For the `Square`, the address of the table is a constant.
- `Circle` is the only type that implements `Named`. The whole-program pass therefore replaces `n.rank()` in `rank_of` by a direct call of `Circle.rank`. After inlining, one load and one addition remain.

In the source of the compiler: `src/antic/lower_interface.c` writes the tables, the conversion and the call. `devirtualise` of `src/antic/whole.c` makes the calls direct.

### What it costs

| What | Dev build | Release build |
|---|---|---|
| Extra bytes in each object, for each interface | 0 | 0 |
| Bytes for each type, for each interface | 16, plus 8 for each function, plus 8 in the table of a class | the same, without the parts that the program never uses |
| A pointer to an interface | 16 bytes, passed to a function in two registers. On windows-x86_64 it is passed as a pointer to a copy | the same |
| Converting `&c` to a pointer to an interface | two loads for a class, one address for a struct | the same, or calculated by the compiler |
| A call through a pointer to an interface | one load and one call to the address that was loaded | the same, from registers |
| The same call when only one type in the program implements the interface | the same as above | a direct call, or the function is inlined |
| Heap memory and calls of the runtime | 0 | 0 |
| Checks that the compiler adds | whether the table pointer is zero, when a class pointer is converted | none |

A call through a pointer to an interface needs one load less than a call through a class pointer. The pointer already contains the address of the table. The conversion to the interface did that load earlier.

The next program calls the same function in three ways. `Square` and `Disc` both implement `Shape`, so the whole-program pass cannot make a call through `Shape` direct.

```anti
//! name: routes
pub interface Shape
{
	fn area(self) -> int;
}

pub class Square implements Shape
{
	pub side: int = 1,

	pub fn area(self) -> int
	{
		return self.side * self.side;
	}
}

pub class Disc implements Shape
{
	pub r: int = 1,

	pub fn area(self) -> int
	{
		return 3 * self.r * self.r;
	}
}

fn area_of<S: Shape>(s: S) -> int
{
	return s.area();
}

pub fn by_copy(q: *Square) -> int
{
	return area_of(q);
}

pub fn by_face(q: *Square, d: *Disc, round: bool) -> int
{
	let s: *Shape = q;
	if round {
		s = d;
	}
	return s.area();
}

pub fn by_class(q: *Square) -> int
{
	return q.area();
}
```

```asm excerpt=routes target=linux-x86_64 mode=release keep=functions
<routes.by_copy>:
movq 0x8(%rdi), %rax
imulq %rax, %rax
retq
...
<routes.by_face>:
testb $0x1, %dl
cmovneq %rsi, %rdi
movq (%rdi), %rax
movq 0x28(%rax), %rax
jmpq *0x10(%rax)
...
<routes.by_class>:
movq 0x8(%rdi), %rax
imulq %rax, %rax
retq
```

- `by_face` calls the function through the interface. The compiler first converts the class pointer. It loads the table of the class, and from it the address of the table for `Shape`. The last instruction jumps to the function in entry 2 of that table.
- `by_copy` calls `area_of<*Square>`. This is the copy of the generic function `area_of` that the compiler made for `*Square`. The copy knows its type, so it calls `Square.area` directly, and `opt` inlined it.
- `by_class` calls `area` for a `*Square`. No class below `Square` replaces the function, so the call is direct and the function is inlined.

This list helps you choose between the three.

- With a pointer to the interface, `*Shape`, each call goes through the table. Use it when one list contains objects of more than one type. A release build makes the call direct if only one type in the program provides the function.
- A generic with an interface as its constraint, such as `area_of<S: Shape>`, gets one copy for each type. Each copy calls the function of its own type. The cost is the code of each copy.
- A call on the class itself is direct and may be inlined. Use it when your code knows the class.

### What to watch out for

If you know Java:

- An interface has no default methods and no constants, and it cannot extend another interface. If many types need the same function, write a function in the module that accepts the interface.
- `==` compares two pointers to the same interface. You cannot compare a pointer to an interface with a pointer to the object.

If you know C:

- A `*Drawable` consists of two addresses, so you cannot cast it to `*byte`. `delete(d)` destroys the object and frees its memory.

If you know C++:

- The object contains no vtable pointer for an interface, and `this` is never corrected. The pointer to the interface contains the address of the table.
- A type cannot implement the same interface twice, neither directly nor through its base classes.
- A release build makes virtual calls direct across all modules of the program.

## Operators

### In short

With `operator fn` you make `+`, `==`, `<` and a few other operators work with your own type. Each operator belongs to a function with a fixed name: `add` for `+`, `eq` for `==` and `lt` for `<`. With `index` you can use brackets, as in `board[i]`.

```anti
//! name: films
import anti.io;

struct Duration
{
	minutes: int,

	operator fn add(self, o: Duration) -> Duration
	{
		return Duration { minutes: self.minutes + o.minutes };
	}

	operator fn lt(self, o: Duration) -> bool
	{
		return self.minutes < o.minutes;
	}
}

fn main() -> int
{
	let films = [Duration { minutes: 95 }, Duration { minutes: 128 }, Duration { minutes: 110 }];
	let total = Duration { minutes: 0 };
	let longest = films[0];
	for film in films {
		total = total + film;
		if film > longest {
			longest = film;
		}
	}
	io.println(f"{total.minutes / 60} h {total.minutes % 60} min in all, longest {longest.minutes} min");
	return 0;
}
```

```text output
5 h 33 min in all, longest 128 min
```

`total + film` calls the function `add` and returns a new `Duration`. `film > longest` works although the struct only declares `lt`. The compiler derives `>`, `<=` and `>=` from `lt`. You cannot add a `Duration` and an `int` by mistake, because `add` only accepts a `Duration`.

A struct has `==` without any extra code. It compares the fields. Declare an operator only when its meaning is obvious, as for an amount of money or a vector. In all other cases a function with a name is easier to understand.

Cost: one call, the same as for a function with a name. For a struct the call is always direct. A release build often puts the code of the function in the place of the call.

### Compared with Java, C and C++

In C++ you can overload almost every operator, as a member or as a separate function. The compiler chooses the function by the types of both operands, the values on the left and right of the operator. Java has no operator overloading. You write `a.add(b)` and `a.equals(b)`, and `==` checks whether two references point to the same object. In C the only operator for whole structs is the assignment `=`.

### All the rules

You write `operator fn` in the body of a struct or a class. Each operator has a function with a fixed name. This manual calls such a function a hook. A hook is always public, even without the word `pub`.

| Operator | Function in a struct `T` | Remark |
|---|---|---|
| `a + b`, `a - b`, `a * b`, `a / b` | `add`, `sub`, `mul`, `div`, each `(self, o: T) -> T` | |
| `-a` | `neg(self) -> T` | works on one value |
| `a == b` | `eq(self, o: T) -> bool` | `!=` gives the opposite result |
| `a < b` | `lt(self, o: T) -> bool` | `>` swaps the two values, `<=` and `>=` give the opposite result of `>` and `<` |

Only the type of the left value decides which function is called. `a + b` means `a.add(b)`, and you can also call the function by that name. You cannot change the other operators. `%`, the operators on bits, `!`, `=`, `&&`, `||`, `.`, a call and `as` always have their normal meaning.

In a class, `eq` and `lt` have a parameter `o: *T`, because an object is passed by its address. A class cannot have `add`, `sub`, `mul`, `div` or `neg`. These functions would have to return an object, and an object of a class is never returned.

There are five more hooks that you declare with `operator fn`: `hash`, `index`, `set_index`, `iter` and `next`. Together that makes twelve names. `index` and `set_index` are for the brackets, and the end of this part explains them. For the other three, see "Going through a collection" and "Hashing and its seed" of [chapter 16]({{% relref "16-collections#going-through-a-collection" %}}).

Some of these functions exist without your doing anything.

- A struct without `eq` has a default `==`, which compares the fields in order. This works only if every field can be compared.
- A struct without `eq` and `hash` has a default `hash` over the same fields. A hash is a number calculated from a value, which a `Map` uses to find a key. Every field must have a hash.
- A class has neither default. If it has no `eq`, `==` on two objects checks whether they are the same object. If it has no `hash`, its objects have no hash.
- A struct or a class has no default `<`. If a generic requires a type that can be ordered, declare `lt`.
- `==` on two pointers to objects always checks whether they point to the same object. It never calls `eq`.

Two values that are equal must have the same hash. Otherwise a `Map` could not find a key. For this reason a struct that declares `eq` loses the default hash. If you need a hash, declare `hash` too.

```anti
//! name: ops
import anti.io;
import anti.text;

export struct Vec2
{
	x: int,
	y: int,

	operator fn add(self, o: Vec2) -> Vec2
	{
		return Vec2 { x: self.x + o.x, y: self.y + o.y };
	}

	operator fn neg(self) -> Vec2
	{
		return Vec2 { x: -self.x, y: -self.y };
	}

	operator fn lt(self, o: Vec2) -> bool
	{
		return self.x * self.x + self.y * self.y < o.x * o.x + o.y * o.y;
	}
}

class Name
{
	pub text: str = "",
	pub uses: int = 0,

	operator fn eq(self, o: *Name) -> bool
	{
		return self.text == o.text;
	}

	operator fn hash(self) -> u64
	{
		return self.text.hash();
	}
}

class Token
{
	pub id: int = 0,
}

export struct Money
{
	cents: i64,

	operator fn add(self, o: Money) -> Money
	{
		return Money { cents: self.cents + o.cents };
	}

	operator fn lt(self, o: Money) -> bool
	{
		return self.cents < o.cents;
	}
}

fn largest<T: lt>(a: T, b: T) -> T
{
	if a < b {
		return b;
	}
	return a;
}

export fn sum(a: *Vec2, b: *Vec2) -> int
{
	let c = *a + *b;
	return c.x + c.y;
}

export fn same(a: *Vec2, b: *Vec2) -> bool
{
	return *a == *b;
}

export fn pay(a: Money, b: Money) -> Money
{
	return a + b;
}

fn main() -> int
{
	let a = Vec2 { x: 1, y: 2 };
	let b = Vec2 { x: 3, y: 4 };
	let c = a + b;
	let d = -a;
	c = c + a;
	let n = Name { text: "id", uses: 1 };
	let m = Name { text: "id", uses: 2 };
	let t = Token { id: 1 };
	let u = Token { id: 1 };
	let total = pay(Money { cents: 150 }, Money { cents: 275 });
	let top = largest(Money { cents: 5 }, Money { cents: 9 });
	io.println(f"c {c.x} {c.y}, d {d.x} {d.y}, sum {sum(&a, &b)}, same {same(&a, &b)} {a == a}, order {a < b} {a >= b} {a.lt(b)}, names {n == m} {n != m} {n.hash() == m.hash()}, pointers {&n == &m}, tokens {t == t} {t == u}, money {total.cents} {top.cents}");
	return 0;
}
```
```text output
c 5 8, d -1 -2, sum 10, same false true, order true false true, names true false true, pointers false, tokens true false, money 425 9
```

These parts of the output need some explanation.

- `n == m` calls the `eq` of `Name`. It compares only the texts and ignores `uses`, so the result is true.
- `&n == &m` compares two addresses. `n` and `m` are different objects, so the result is false.
- `Token` has no `eq`. `t == u` is therefore false, although both objects have the same `id`.

The compiler gives an error for each of the following programs.

```anti refused
//! error: `operator fn` takes one of `eq lt hash add sub mul div neg index set_index iter next`
struct Vec2
{
	x: int,

	operator fn plus(self, o: Vec2) -> Vec2 { return Vec2 { x: self.x + o.x }; }
}
```

```anti refused
//! error: `<` is not defined on `Vec2`. A struct or a class has no default order and declares `operator fn lt`
struct Vec2 { x: int }

fn before(a: Vec2, b: Vec2) -> bool
{
	return a < b;
}
```

```anti refused
//! error: expected `Vec2`, found an integer literal
struct Vec2
{
	x: int,

	operator fn add(self, o: Vec2) -> Vec2 { return Vec2 { x: self.x + o.x }; }
}

fn shifted(a: Vec2) -> Vec2
{
	return 1 + a;
}
```

```anti refused
//! error: `+=` does not apply to `Vec2`
struct Vec2
{
	x: int,

	operator fn add(self, o: Vec2) -> Vec2 { return Vec2 { x: self.x + o.x }; }
}

fn grow(a: *Vec2, by: Vec2)
{
	*a += by;
}
```

```anti refused
//! error: a class takes no `operator fn add`, since a class value is never returned
class Purse
{
	pub cents: int = 0,

	operator fn add(self, o: Purse) -> Purse { return Purse { cents: self.cents + o.cents }; }
}
```

```anti refused
//! error: `operator fn eq` is written `operator fn eq(self, o: Vec2) -> bool`
struct Vec2
{
	x: int,

	operator fn eq(self, o: Vec2) -> int { return 1; }
}
```

```anti refused
//! error: an `operator fn` stands in the body of a struct or a class
struct Money { cents: i64 }

operator fn eq(a: Money, b: Money) -> bool { return a.cents == b.cents; }
```

If a type declares `operator fn index`, the brackets in `e[i]` call `e.index(i)`. You can only write one index between the brackets. For a grid, use a tuple: `e[(x, y)]`. If a type declares `operator fn set_index`, the assignment `e[i] = v` calls `e.set_index(i, v)`. These rules apply to the two functions:

- `operator fn index(self, i: I) -> V` has one index, of any type, and returns a value. It cannot fail, because you could not handle an error inside the brackets.
- `operator fn set_index(self, i: I, v: V)` returns nothing. The types of its parameters must match those of `index`: first the index, then the value. If a type has both functions, you can therefore always write `e[i] = e[i]`.
- If a type has only `index`, you can read with brackets but not write.
- `e[i] += v` is not allowed. It would calculate `e` and `i` twice, once to read and once to write, and you would not see that in the code. Write `e[i] = e[i] + v` instead, which shows both steps.
- The brackets also work on a pointer to an object of a class. In the example below, `b` is a `*Board` in `b[(2, 2)]`.

```anti
//! name: cells
import anti.io;

pub class Board
{
	cells: [9]int = [0; 9],

	operator fn index(self, at: (int, int)) -> int
	{
		return self.cells[at.1 * 3 + at.0];
	}

	operator fn set_index(self, at: (int, int), v: int)
	{
		self.cells[at.1 * 3 + at.0] = v;
	}
}

struct Pair
{
	a: int,
	b: int,

	operator fn index(self, i: int) -> int
	{
		if i == 0 {
			return self.a;
		}
		return self.b;
	}
}

pub fn corner(b: *Board) -> int
{
	return b[(2, 2)];
}

pub fn put(b: *Board, v: int)
{
	b[(0, 2)] = v;
}

fn main() -> int
{
	let b = Board { };
	b[(1, 1)] = 5;
	b[(2, 2)] = b[(1, 1)] + 1;
	put(&b, 9);
	let p = Pair { a: 7, b: 8 };
	io.println(f"centre {b[(1, 1)]}, corner {corner(&b)}, low left {b[(0, 2)]}, pair {p[0]} {p[1]}");
	return 0;
}
```

```text output
centre 5, corner 6, low left 9, pair 7 8
```

The `Board` stores its nine cells in one array. `index` calculates the position in the array from the two numbers of the tuple. `put` and `corner` use the brackets on a `*Board`. `Pair` is a struct with only `index`, so you can read `p[0]` but not assign to it.

The compiler gives an error for each of the following programs.

```anti refused
//! error: `+=` takes no `operator fn set_index`, and `e[i] = e[i] + v` writes it
class Board
{
	cells: [9]int = [0; 9],

	operator fn index(self, at: (int, int)) -> int { return self.cells[at.1 * 3 + at.0]; }

	operator fn set_index(self, at: (int, int), v: int) { self.cells[at.1 * 3 + at.0] = v; }
}

fn bump(b: *Board)
{
	b[(0, 0)] += 1;
}
```

```anti refused
//! error: `Pair` has no `operator fn set_index`, which `e[i] = v` calls
struct Pair
{
	a: int,
	b: int,

	operator fn index(self, i: int) -> int { return self.a; }
}

fn clear()
{
	let p = Pair { a: 1, b: 2 };
	p[0] = 0;
}
```

```anti refused
//! error: `operator fn index` is written `operator fn index(self, i: I) -> V`
class Board
{
	n: int = 0,

	operator fn index(self) -> int { return self.n; }
}
```

```anti refused
//! error: `operator fn set_index` is written `operator fn set_index(self, i: int, v: int)`, as `index` reads
class Board
{
	n: int = 0,

	operator fn index(self, i: int) -> int { return self.n; }

	operator fn set_index(self, i: int, v: str) { }
}
```

### How the compiler implements it

The compiler translates an operator into a call of its function. This is the same call as `a.add(b)`. The compiler knows the type of the left value, so it finds the function when the program is compiled.

For a struct this is always a direct call. A variable that contains an object also has a known class, so there the call is direct too. If you compare two objects through pointers, as in `*p == *q`, the object can have a class below it that replaces `eq`. The program then looks up `eq` in the table of the left object.

```ir excerpt=ops target=linux-x86_64 mode=release
export fn ops.sum(%0: ptr nonnull deref(size_of ops.Vec2), %1: ptr nonnull deref(size_of ops.Vec2)) -> i64 {
b0:
    %2 = slot ops.Vec2
    lifestart %2
    %3 = call agg @ops.Vec2.add(%0, %1)
    memcopy %2, %3, ops.Vec2
...
export fn ops.same(%0: ptr nonnull deref(size_of ops.Vec2), %1: ptr nonnull deref(size_of ops.Vec2)) -> i8 zeroext range 0, 2 {
b0:
    %2 = copy i8 1
    %3 = load i64 %0
    %4 = load i64 %1
    %5 = eq i8 %3, %4
    branch %5, b3, b2
...
export fn ops.pay(%0: agg ops.Money, %1: agg ops.Money) -> agg ops.Money {
b0:
    %2 = call agg @ops.Money.add(%0, %1)
```

- In `sum`, `*a + *b` is a direct call of `Vec2.add` with the two addresses. `memcopy` stores the result in the local variable `c`.
- In `same`, `*a == *b` calls nothing. `Vec2` has no `eq`, so the compiler writes the default comparison at this place. It compares the two fields `x`. If they are equal, it compares the fields `y`.
- In `pay`, `a + b` for two `Money` values is a call of `Money.add`.

`t == u` in `main` compares two objects of a class without `eq`. That is one comparison of two addresses. The default `hash` of a struct uses the fields in the same order as the default `==`.

```asm excerpt=ops target=linux-x86_64 mode=release
<sum>:
movq 0x8(%rsi), %rax
addq (%rsi), %rax
addq (%rdi), %rax
addq 0x8(%rdi), %rax
retq
...
<pay>:
leaq (%rdi,%rsi), %rax
retq
```

In the machine code of a release build, `pay` is one instruction and a return. The call of `add` is inlined, which means that its code replaces the call. The two values are passed in registers. In `sum`, the function `Vec2.add` is inlined too. The code adds the four fields, and no `Vec2` is stored anywhere.

The brackets are calls as well. In `corner`, `b` is a `*Board`, so the object could have a class below `Board`. `b[(2, 2)]` is therefore a call through the table of the object. `index` is entry 4, because it is the first function of `Board`.

```ir excerpt=cells target=linux-x86_64 mode=release
fn cells.corner(%0: ptr nonnull deref(size_of cells.Board)) -> i64 {
b0:
    %1 = slot (int, int)
    store i64 2, %1
    %2 = ptradd %1, offset_of (int, int)._1
    store i64 2, %2
    %3 = load ptr %0 !table
    %4 = mul i64 4, size_of ptr
    %5 = ptradd %3, %4
    %6 = load ptr %5 !entry
    %7 = call i64 %6 via @cells.fn.0(%0, %1) table @cells.Board.descriptor:written 4
```

The first four instructions reserve a place on the stack and store the tuple `(2, 2)` there. The next four read the address of the function from the table. The last line calls it with the object and the tuple. In `put`, `b[(0, 2)] = v` calls entry 5, which is `set_index`, with the tuple and the value. `Board` is the only class in the program that provides these functions. A release build therefore makes both calls direct and inlines them.

```llvm excerpt=cells target=linux-x86_64 mode=release keep=functions
define hidden noundef i64 @cells.corner(
b0:
  %v19.i = getelementptr inbounds nuw i8, ptr %p0, i64 72
  %v21.i = load i64, ptr %v19.i, align 8
  ret i64 %v21.i
...
define hidden void @cells.put(
b0:
  %v19.i = getelementptr inbounds nuw i8, ptr %p0, i64 56
  store i64 %p1, ptr %v19.i, align 8
```

- `corner` is one load. The cell `(2, 2)` is element 8 of the array. The array starts after the table pointer of 8 bytes, and element 8 is 64 bytes further. Together that is offset 72.
- `put` is one store at offset 56. That is element 6, the cell `(0, 2)`.
- A dev build still calls through the table and checks the table pointer. Inside the function it checks that the index in `self.cells[at.1 * 3 + at.0]` is not outside the array.

`p[0]` on a `Pair` is a direct call of `Pair.index`, because `Pair` is a struct.

In the source of the compiler: `src/antic/sema_operator.c` finds the function of an operator. `lower_equals` of `src/antic/lower_eq.c` and `lower_hash` of `src/antic/lower_hash.c` write the default functions. `sema_has_default` of `src/antic/sema_hash.c` decides which types have them.

### What it costs

| What | Dev build | Release build |
|---|---|---|
| An operator on a struct | one direct call | inlined if `opt` decides so, and then one instruction in `pay` |
| `eq` or `lt` on an object | one direct call. For an object behind a pointer, the call goes through the table | the same, or a direct call if no class below replaces the function. It is inlined if `opt` decides so |
| The default `==` of a struct | one comparison for each number, a loop for an array, one call of the runtime for a `str` | the same |
| `==` on two class pointers, or on two objects without `eq` | one comparison of two addresses | the same |
| `e[i]` and `e[i] = v` on your own type | one call of `index` or `set_index`. For a class behind a pointer, the call goes through the table | the same, or one load or store if the call is direct and inlined, as in `corner` |
| Heap memory | 0 | 0 |
| Checks that the compiler adds | the checks of the calculations inside the function | none |

This list helps you decide when to use an operator.

- If you want to add values of a type, make it a struct, because a class cannot have `add`. A struct has no table pointer, and `pay` shows that an addition can be one instruction.
- A function with a name, such as `a.plus(b)`, costs the same as an operator. Use it when no operator fits the operation, or when you need a second variant of it.
- Brackets on your own type cost a call, the same as a function with a name. Use them where a reader expects them, as for the cells of a grid. In other cases, write a function with a name.
- The default `==` and the default hash need no code, and they use every field. If one field should not count, as `uses` in `Name`, declare both `eq` and `hash`.

### What to watch out for

If you know Java:

- `==` on two objects checks whether they are the same object, as in Java, unless the class declares `eq`. On two pointers it always checks this.
- `Object` has no `equals` and no `hashCode`. Declare `eq` and `hash` when you need them. A class without `hash` cannot be the key of a map.

If you know C:

- `a + b` on a struct only compiles if the struct declares `operator fn add`.

If you know C++:

- The type of the right value does not play a role in choosing the function. `1 + v` is not allowed, even where `v + 1` compiles.
- If you declare `+`, you do not get `+=`. Write `a = a + b`.
- The compiler derives `<=`, `>`, `>=` and `!=` from `lt` and `eq`. You cannot declare them yourself.

## Asking an object for its class

### In short

A pointer to a base class can point to an object of any class below it. Sometimes you need to know which class the object has. This section explains how to ask.

Every class has a descriptor. This is a small record with the name of the class and its base classes. The program can find the descriptor of every object. `v as? *Truck` uses it. The result is a `*Truck` if the object is a truck, and `none` if it is not. `type_name()` returns the name of the class, which is useful in messages.

```anti
//! name: toll
import anti.io;

class Vehicle
{
	pub plate: str,
}

class Truck inherits Vehicle
{
	pub tonnes: int,
}

fn toll(v: *Vehicle) -> int
{
	if let truck = v as? *Truck {
		return 500 + truck.tonnes * 100;
	}
	return 250;
}

fn main() -> int
{
	let car = Vehicle { plate: "AB-12" };
	let truck = Truck { plate: "XY-99", tonnes: 12 };
	let passing: [2]*Vehicle = [&car, &truck];
	for v in passing {
		io.println(f"{v.plate} pays {toll(v)} as {v.type_name()}");
	}
	return 0;
}
```

```text output
AB-12 pays 250 as toll.Vehicle
XY-99 pays 1700 as toll.Truck
```

The array `passing` contains pointers to a car and a truck. Inside the `if let`, `truck` has the type `*Truck`, so you can use its field `tonnes`. For the car, `as?` returns `none`, and `toll` returns 250.

Use `as?` when one class is a special case. If every class needs its own answer, write a function in the base class and replace it in each derived class. Then no caller has to ask for the class.

Cost: an object does not become larger. The program contains one descriptor for each class. It takes 80 bytes, plus the name, plus 8 bytes for the class itself and for each class above it. `as?` needs a few reads of memory and two comparisons, however many base classes there are.

### Compared with Java, C and C++

A Java program contains the name, the fields and the methods of every class while it runs. A C++ program contains `type_info` and the data for `dynamic_cast`, but no list of members. A C program contains nothing of this kind.

### All the rules

The descriptor of a class is a read-only record. It contains the name of the class, its size and its base classes. Two parts of the language use it. `as?` checks whether an object belongs to a class. The function `type_name` of `Object` returns the name, with the module in front. The default `to_text` also writes this name.

```anti
//! name: kinds
import anti.collection.{List};
import anti.io;

class Shape { pub x: int = 0, }

class Circle inherits Shape { pub r: int = 1, }

class Ring inherits Circle { pub inner: int = 0, }

fn describe(s: *Shape)
{
	io.print(s.type_name());
	if let c = s as? *Circle {
		io.print(f" with radius {c.r}");
	}
	io.println("");
}

fn main() -> int
{
	let shapes = List<*Shape> { };
	shapes.push(alloc Shape { });
	shapes.push(alloc Circle { r: 2 });
	shapes.push(alloc Ring { r: 5, inner: 4 });
	for s in shapes {
		describe(s);
	}
	collection.delete_all(&shapes);
	return 0;
}
```

```text output
kinds.Shape
kinds.Circle with radius 2
kinds.Ring with radius 5
```

`describe` receives each object as a `*Shape`. `type_name` still returns the class that the object was made with. The `Ring` also prints a radius, because `Ring` inherits from `Circle`, so `as? *Circle` succeeds.

You can put an object into a text, as in `f"{room}"`. The program then calls the function `to_text` of the object. The `to_text` of `Object` writes the name of the class. If you want another text, replace it with `concrete fn to_text(self, out: *Sink)`. A `Sink` is the destination of the text, such as the screen or a file.

You can write an `f"..."` only as an argument of a function. The next program therefore has a small function `put`, which receives the text and writes it to the sink.

```anti
//! name: rooms
import anti.io;

class Room
{
	pub number: int = 0,
}

class Suite inherits Room
{
	pub beds: int = 2,

	concrete fn to_text(self, out: *Sink)
	{
		put(out, f"suite {self.number} with {self.beds} beds");
	}
}

fn put(out: *Sink, words: Format)
{
	words.write(out);
}

fn main() -> int
{
	let small = Room { number: 4 };
	let large = Suite { number: 9 };
	let rooms: [2]*Room = [&small, &large];
	for room in rooms {
		io.println(f"free: {room}");
	}
	return 0;
}
```

```text output
free: rooms.Room
free: suite 9 with 2 beds
```

`Room` has no `to_text` of its own, so the first line shows the name of the class. `Suite` replaces `to_text`. In the loop both objects are a `*Room`, but the call still reaches the function of the class that the object has.

Use the name of a class only for a message or a log. If your program must do something different for one class, use `as?`. You can also declare a function in the base class that each class replaces.

The descriptor of a class does not contain a list of its fields. `anti.json` can save and load an object field by field. For this it uses a separate record, which is only part of programs that use JSON. [Chapter 24]({{% relref "24-json" %}}) describes both.

### How the compiler implements it

The descriptor is a constant in the module that declares the class. This is its type in the IR.

```ir excerpt=kinds target=linux-x86_64 mode=release
type anti.rt.Descriptor = struct { name: ptr, name_length: i64, parent: ptr, size: i64, depth: i64, ancestors: ptr, field_count: i64, fields: ptr, type_arg_count: i64, type_args: ptr }
```

- It has 10 fields of 8 bytes, so 80 bytes. Entry 0 of the table of the class contains its address.
- `name` and `name_length` are the text that `type_name` returns.
- `as?` uses `depth` and `ancestors`. `ancestors` points to a list that starts with `Object` and ends with the class itself.
- `field_count` is 0 for a class. A struct has a descriptor too, with a list of its fields. The `to_text` of a collection reads that list. [Chapter 8]({{% relref "08-structs-enums" %}}) tells how large it is.

In the source of the compiler: `src/antic/lower_desc.c` writes the descriptors. In the runtime, `struct anti_descriptor` of `src/rt/object.h` declares the same record for the C code, and `src/rt/object.c` reads the name.

### What it costs

| What | Dev build | Release build |
|---|---|---|
| Read-only data for each class | a descriptor of 80 bytes, the name, and 8 bytes for the class and for each class above it | the same, for the classes that the program uses |
| Extra bytes in each object | 0 | 0 |
| `type_name()` | one call through the table | the same, or a direct call |

There are three ways to write code that depends on the class or the type of a value.

- Declare a function in the base class or in an interface. A call through a class pointer costs two loads and a call to the address that was loaded. Through a pointer to an interface it costs one load less. If you add a new class, it brings its own function, and the callers stay the same. Choose this when every class has its own answer.
- Use `as?`. You name the class at the place where you ask. This fits when only one class needs special treatment.
- Use a generic of [chapter 10]({{% relref "10-generics" %}}). Each copy of the generic knows its type when the program is compiled. It reads the fields at a fixed offset, like all other code.

### What to watch out for

If you know Java:

- A program cannot ask for a list of the fields or functions of a class. You must name the field that you want to read in your code.

If you know C:

- The descriptor is ordinary read-only data in the program. The C header of a library contains neither a class nor its descriptor.

If you know C++:

- `as?` does not search through the base classes. It compares one entry of the list of ancestors, so it takes the same time for every hierarchy.
