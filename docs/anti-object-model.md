# The Anti object model

This document is of Anti v1. `docs/v2-spec.md` states the language of today and goes
first, with `docs/v2-decisions.md`. Where both are silent, this document holds for what
v2 keeps, which `docs/v2-feature-ledger.md` lists.

The complete description of structs, enums, classes and errors in Anti. `docs/decisions.md` refers to the object model document and repeats none of it. A work order refers to it for what to build. The book's chapters must agree with it, and a difference is a bug in the chapter.

Settled on 2026-09-19. Replaces every earlier description.

Contents:

- [Principles](#principles)
- [Struct](#struct)
- [Enum](#enum)
- [Class declaration](#class-declaration)
- [Fields](#fields)
- [Functions](#functions)
- [Visibility](#visibility)
- [Inheritance](#inheritance)
- [Interfaces](#interfaces)
- [Composition](#composition)
- [Literals and construction](#literals-and-construction)
- [Destruction](#destruction)
- [Ownership and copies](#ownership-and-copies)
- [Pointers and conversions](#pointers-and-conversions)
- [Tables and dispatch](#tables-and-dispatch)
- [Descriptor and reflection](#descriptor-and-reflection)
- [The root class](#the-root-class)
- [Operators](#operators)
- [Static fields and singletons](#static-fields-and-singletons)
- [Threads](#threads)
- [Errors](#errors)
- [The C view](#the-c-view)
- [Messages](#messages)
- [Keywords](#keywords)
- [Not in the language](#not-in-the-language)
- [Example](#example)
- [Consistency checklist for the book](#consistency-checklist-for-the-book)

## Principles

- A struct is data that C declares, and nothing else. Its bytes are exactly the bytes C sees.
- A class is an object with behaviour. Its first field is a pointer to a table of functions. Every byte of a class is declared in the generated C header, so C can create, read and call it.
- Every rule is decided at compile time. The run-time work is a load and an indirect call for dispatch. A checked cast is a compare. Reflection is a lookup in a read-only table.
- Nothing runs that the program did not write, with three named exceptions. `construct` runs after creation. `destruct` runs at the end of a value's scope. Dispatch runs through a table.
- There is one implicit conversion in the language. A pointer to a class converts to a pointer to any of its bases and interfaces.

## Struct

- `struct Rect { x: f32, y: f32, w: f32, h: f32 }`. A struct body holds fields, nothing else. No functions, no constants, no defaults, no `inherits`, no visibility markers. Every field is readable and writable everywhere.
- A struct has C layout on the target. Unions, bitfields, `packed` and `align(N)` follow the rules of `docs/decisions.md`. The largest N of `align(N)` is 4096.
- The method-call sugar of the core applies. `v.f(args)` rewrites to `f(&v, args)` or `f(v, args)` for a free function `f` in the module that declares `v`'s type. The struct does not know the function exists.
- A struct bound from C with `anti bind` is a struct. An exported struct is a struct.
- A struct that appears in a class, or is exported, gets a descriptor in read-only data. The struct does not reference it. See [Descriptor and reflection](#descriptor-and-reflection).
- A struct cannot inherit, implement or `use` anything, and cannot be inherited or implemented.
- A value is owning when its teardown does something. A class value is owning when its chain declares `destruct` or holds an `own` field or an owning part, and a collection is one. A struct or a tuple is owning when any of its parts owns something, transitively: an owning class value, a collection, an `own fn`, a `?T` or an array of an owning type, or an owning struct, tuple or variant. A variant is owning when a field of any of its cases owns something. A union owns nothing, since no teardown knows which field it holds. An owning struct, tuple or variant follows the value rules of a class value, which [Destruction](#destruction) and [Ownership and copies](#ownership-and-copies) give. A struct, a tuple or a variant that owns nothing keeps the rules of plain C data: `=` copies it and nothing is torn down. Owning pointer fields stay a class feature, and a struct takes no `own` field.

## Enum

- `enum Color { Red, Green, Blue }` declares a named integer type with values from 0. `enum Mode: u8 { A = 1, B = 4 }` names the underlying type and gives explicit values. Without an underlying type it is `c.int`. A value without `=` is one more than the value before it, and every value must fit the underlying type, so `enum E: u8 { A = 255, B }` is refused.
- An enum has C layout. It converts with `as` to and from its underlying type, both ways unchecked. It compares with `== != < <= > >=`. A value is written `Kind.Circle`.
- An enum value is a constant expression.
- `switch` on an enum without `else` must cover every value. The message names the missing ones.
- The value of an enum after `=` is a constant expression. It may name the values before it by their bare names, as numbers of the underlying type, `All = Read | Write`. A later value is refused, so no cycle forms.
- `anti bind` emits a C enum as an Anti enum, and the header writes `enum`.

## Class declaration

```anti
class Circle inherits Shape
{
	implements ser: Serializable,
	implements dr: Drawable,

	r: f32,
	pub label: str = "circle",

	const MAX_R: f32 = 1000.0;
	static atomic count: int = 0;

	fn construct(self, r: f32) may fail { }
	fn destruct(self) { }
	pub fn area(self) -> f32 { }
	concrete fn Serializable::serialize(self, out: *text.Builder) { }
	protected fn recompute(self) { }
	fn helper(self) { }
	pub fn new(r: f32) -> Circle { }
}
```

- `class Name { }` declares a class. The body holds, in this order by convention and in any order by grammar: `implements` lines, `use` lines, nested types, fields, constants, static fields, functions.
- A class body may declare a `struct`, `enum` or `class`. The nested type is private to the class, only the enclosing class can name it, and a public signature that names it is a compile error. Its full name is the enclosing class's name followed by its own, `PeopleList.Node`, which the symbols and the C header use. A class and the classes nested in it reach the private and the protected members of each other, in both directions and at any depth, as in Java. A type that users work with directly stays at module level. "Nested types" in `docs/anti-language-additions.md` gives the rules. Eddie reversed the rule that every type is declared at module level on 2026-09-23.
- `synchronized class Name { }` and `concurrent class Name { }` declare a thread-safe class. "Concurrent classes" in `docs/anti-language-additions.md` gives both.
- `class Name inherits Base { }` names the base class in the header. At most one. Without it the class inherits `anti.lang.Object`, the root. The base is nested whole at offset 0, trailing padding included, and the class's own fields follow at `size_of(Base)`. The base part is reached as `self.super`.
- The base is no member of the body. It sits at offset 0, has no name of its own, is reached as `self.super`, and a class has at most one, so it belongs to the header. `implements` and `use` stay in the body, because each is a named sub-object with a place in the layout. `inherits` in the body is refused: `inherits belongs in the class header: class Circle inherits Shape`.
- A base of another module is qualified by it: `class Circle inherits shapes.Shape { }`. The header takes the base after every modifier: `abstract class`, `final class`, `singleton class`, `pub class` and `packed class`.
- `implements name: Interface,` places an interface sub-object in the class at a named field. Any number. See [Interfaces](#interfaces).
- `use name: T,` is a field with promotion. See [Composition](#composition).
- `abstract class Name { }` is required for a class with any function that has no body, own or inherited. A class with an open function and no `abstract` is refused, naming the open functions.
- `final class Name { }` forbids inheritance. `final` is a contextual word before `class` and before `fn`.
- `singleton class Name { }` declares a class with one instance. See [Static fields and singletons](#static-fields-and-singletons).
- A class may not redeclare a field, a function that takes `self`, or a constant that its base chain already has, except a `concrete fn`. A static function is namespaced by its class and may have the same name as a static in the chain, since `Class.f` names one of them and never the other. Two `implements` of one interface in a class or its chain are refused.
- `packed` and `align(N)` apply to classes as to structs and leave a base, interface or `use` part as it is.
- The first field of every class is its table pointer. The Anti programmer never names it. See [Tables and dispatch](#tables-and-dispatch).

## Fields

- `name: T` declares a field. `name: T = e` gives a default, a constant expression, applied by every literal that omits the field.
- The default of a field of a function type may name a function declared at module level in the module of its class. A function of another module, an `extern fn` and a function of the body of a class are no constant expression. A library file carries none of them.
- A field is private unless marked. `pub name: T` is visible everywhere. `protected name: T` is visible to the class and every class in its chain below. A field without a marker is visible to the class only. See [Visibility](#visibility).
- `own name: *T`, `own name: []T` and `own name: []byte` mark a pointer or slice field as owned. See [Ownership and copies](#ownership-and-copies).
- A field of class or struct type is inline and owned by definition. `own` on it is refused as redundant.
- A class field may be a bitfield, `flags: u32 : 3`, as a struct field may.
- `transient name: ?*T` marks derived state, such as a cache the class builds from its other fields. See [Ownership and copies](#ownership-and-copies).
- `atomic name: T` declares an atomic field. See [Static fields and singletons](#static-fields-and-singletons).
- `const NAME: T = e;` declares a constant of the class. Inside the class, in its fields, their defaults and its functions, the bare `NAME` reaches it. Outside the class it is reached as `Name.NAME`. A local or a parameter of the same name wins, as the nearest declaration does everywhere. `self.NAME` is refused.

## Functions

- Functions are declared between the braces. Their symbol is `module.Class.f`. Two classes in one module may both declare `f`.
- `self` is the receiver, of type `*Class`, written as the first parameter. Fields are reached through `self.x`. A bare `x` in a function body is a local, a parameter or a module item, never a field.
- A function without `self` is a static function, called as `Class.f(args)`.
- `pub fn` has an entry in the class's table and is visible everywhere. `protected fn` and `fn` without a marker have no entry and are called directly. See [Visibility](#visibility).
- `abstract fn f(self) -> R;` is a `pub` function without a body. It takes `self`, and one without is refused. `construct` and `destruct` are never abstract, since the class runs its own.
- `concrete fn` marks a function that replaces an inherited entry. See [Tables and dispatch](#tables-and-dispatch).
- `final fn` forbids replacement in any derived class.
- `operator fn` marks a function that an operator calls. See [Operators](#operators).
- `fn construct(self, args...) may fail` and `fn destruct(self)` are the constructor and destructor. See [Literals and construction](#literals-and-construction) and [Destruction](#destruction).
- `v.f(args)` resolves in the class first, then its base chain, then its `use` fields, then the module. A field wins over a function. `Class.f(&v, args)` calls the same function without the sugar.
- `self.super.f(args)` calls the base class's entry for `f`, found in the base's table at compile time. It is a direct call.
- `let f = c.area;` is a bound function, a value of two words, object and entry, with the function type of `area` without `self`. `f()` calls it. No captures.

## Visibility

Four levels, and each applies where it makes sense:

| Marker | Module item | Class function | Class field |
|---|---|---|---|
| `pub` | every module | everywhere, in the table | everywhere |
| `internal` | modules under the same package root | not allowed | not allowed |
| `protected` | not allowed | the class and its chain below | the class and its chain below |
| none | the module | the class only | the class only |

- `internal` items go into the `.antl` interface marked as internal. The loader checks that the importing module shares the package root. `anti doc` puts them in the developer docs.
- `abstract fn`, `concrete fn` and `operator fn` are `pub`. `export fn` inside a class requires `pub`.
- A private or protected function is always a direct call. It has no table entry and does not appear in the C header.
- An `operator fn` at module level reaches the private and protected fields and functions of the classes declared in its own module. It gives them their `==`, hash and order. An ordinary function of the module does not, and neither does an operator of another module.
- Visibility is checked in name resolution and costs nothing at run time. The C header declares every field regardless, with `/* private */` on the ones that are.
- `use` promotes `pub` members only. Reflection reaches every field.

## Inheritance

- One base per class, named by `inherits` in the class header. The chain ends at `anti.lang.Object`.
- The derived class adds fields after the base's. It cannot remove, reorder or retype a base field. A pointer to the derived class is a pointer to the base at the same address.
- A generic call infers its type arguments through the bases of an argument. `drain(&c)` with `Countdown inherits Source<int>`, for a parameter `*Source<T>`, gives `T = int`. Inheritance is single, so the walk up the bases has one path, and the first base that matches decides.
- A derived class inherits every table entry and every non-private function of its base. It replaces an entry with `concrete fn`. It reaches the replaced body with `self.super.f()`.
- `final class` stops the chain. `` `Circle` cannot inherit `final` class `Dot` `` is the message.
- A class with any open entry is abstract and must say so. An abstract class has no complete value: no `let s: Shape`, no `alloc(Shape, n)`, no `alloc Shape { }`, no literal, no plain field of type `Shape`. It appears as a base, as an interface, and behind a pointer.
- An interface in Anti is an abstract class. It may carry fields, constants, private helpers and public functions with bodies. Every derived or implementing class shares those bodies unless it replaces them. There is no other interface form.

## Interfaces

- `implements ser: Serializable,` places a sub-object of the abstract class `Serializable` inside the class at a named field. Only an abstract class may be implemented. A complete class or a struct is refused.
- The sub-object holds the interface's table pointer and the interface's fields. Its fields are reached as `self.ser.x`.
- `&c` converts to `*Serializable` by taking the address of the sub-object. The pointer points into the middle of the object, at a table for `Serializable`. That table belongs to `Circle` and its entries point at thunks. A thunk subtracts the sub-object's offset and jumps to `Circle`'s function with `self` as a `*Circle`. So every function is written once and serves both the direct and the interface call.
- A class may implement more than one interface. Each has its own sub-object and its own table. The same interface twice in a class or its chain is refused.
- An interface may inherit another abstract class. Its sub-object then contains the base's table pointer as well.
- Two implemented interfaces that declare a function with one name and one signature are filled by one unqualified `concrete fn`. Two that declare one name with different signatures are filled by two qualified ones. See [Tables and dispatch](#tables-and-dispatch).
- `implements` promotes the interface's `pub` members onto the class as `use` does. A name provided by two sub-objects is an error at the call, naming both.

## Composition

- `use name: T,` is an ordinary field with promotion. `T` is a struct or a complete class.
- The `pub` functions and the `pub` fields of `T` are reachable on the containing class. `v.f(args)` rewrites to `T.f(&v.name, args)`, and `v.x` to `v.name.x`. A promoted call is direct. The containing class is not `T` and does not convert to `*T`.
- A `use` field may sit anywhere, and a class may have more than one. Own names win. A name two `use` fields both provide is an error at the call that names both. Promotion follows a chain of `use` fields.
- The reading for chapter 2. A class inherits what it is. It implements what it can act as. It uses what it is made of.

## Literals and construction

- A class literal names fields of the whole inheritance chain directly, in any order: `Circle { x: 0.0, r: 2.0 }`. Defaults from any level apply. The base is never written as a nested value. `use` and `implements` fields are written nested by name, because two of them may hold the same field names.
- A literal outside the class may name `pub` fields only. Private and protected fields take their defaults. A literal inside the class's own functions may name any field.
- An inline class field without a default defaults to `T { }` when every field of `T` has a default or `T` has none, and `construct` runs on it. Otherwise the field is required in the literal, like any field without a default. A zero table in an inline field never happens for a constructed object.
- A literal sets the table pointers of the class and of every interface sub-object, writes every default, then runs `construct`. Lowering may copy a read-only prototype and store only the named fields.
- `fn construct(self)` runs after every literal and every `alloc` of the class, base first down the chain. It takes no arguments in this form and cannot fail.
- `fn construct(self, args...) may fail` takes arguments and may fail. It leaves with `fail` on the error path and succeeds by reaching its end or at `return;`. It names no result. A `construct` that can fail is written `may fail` and never `-> ?*Error`, and the two channels of a failing function apply to it as to any other `may fail` function. The class is then created with `alloc Circle(10.0)` on the heap or `Circle(10.0)` as a value, which carry the error of `construct` and take a handler like any failing call. Defaults are applied, then `construct` runs with the arguments. On an error the heap object is freed, or the value is discarded, and the error is handed to the caller. See [Errors](#errors).
- A `construct` with arguments is the one its class declares. A class that declares none is built by a literal, whatever its base declares.
- The compiler cannot know the arguments of a base's `construct`, so a derived `construct` that wants the base initialised calls `self.super.construct(args)` itself, as the first statement of its body. It handles the base's error the normal way: `try self.super.construct(args);` forwards it, so a failed base `construct` aborts the derived one through the error path and the object is not created. A call of `self.super.construct` anywhere else is refused. A derived `construct` that does not call it leaves the base's fields at their defaults, as a literal of the derived class leaves them.
- In a `construct`, every field that has no default and is not set by the literal must be assigned on every path that succeeds. Those paths end at `return;` or at the closing brace. A path that fails needs nothing. The compiler refuses the construct and names the field otherwise. It is definite assignment, as a local has it, applied to the fields of `self`.
- One `construct` per class. Every alternative constructor is a static function with a name: `Circle.from_points(a, b)`.
- `alloc Circle { r: 2.0 }` allocates one object on the heap, writes the literal into it, runs `construct`, and returns `*Circle`. `alloc(T, n)` stays the raw form for any type. For a class it fills the memory with zeros, so an element not filled yet has a zero table, and for a struct or a primitive it stays `malloc` and returns uninitialised memory. The memory stands at the alignment of `T`, also where `align(N)` raises it above 16, by R050 of "Rules of 2026-10-13".
- `[&c, &s]` has type `[2]*Shape` only when the context gives that type. Without context each element keeps its own pointer type.

## Destruction

- `fn destruct(self)` is the destructor. A class declares it for anything the `own` rule cannot express. It never calls `self.super.destruct()`, because the compiler chains it.
- `delete(p)` runs the concrete `destruct`, then each base's up the chain, destroys every owned object and frees every owned buffer, then frees the object. `p` must be a heap object.
- `destroy(&c)` runs the same chain without the final free, for an object on the stack or inline in another object. `destroy(&c)` of a local counts as moving `c` out: the block then skips its teardown, naming `c` again is refused, and a `destroy` in one branch is a move in one branch. `destroy` of a part of a local, `&s.k`, is refused, and the message says to destroy the whole value or to give the part a class with its own teardown. `destroy(p)` through a pointer that the rules of locals do not govern, the memory of an allocator or a deserialized object, is unchanged. `destroy(p)` of a pointer to a value of any other type tears that value down in place. An owning struct or tuple goes part by part, an owning variant by the fields of the case its tag names, and a value that owns nothing is left as it is.
- Memory goes back to the allocator it came from, and whoever chose the allocator says which one. `destroy(p, from)` runs the destruct chain of `p` and of everything it owns and returns each piece of owned memory to `from`, an `anti.mem.Allocator`, instead of the C library. `delete(p, from)` does the same and also returns the object itself to `from`. `delete(p)` and `destroy(p)` without an allocator mean the C library's `malloc` and `free` on every system, the same as the language's `alloc` and `free`.
- Over an `ArenaAllocator`, returning one piece does nothing, so `destroy(p, &arena)` runs every `destruct` and `arena.free_all()` returns the memory in one go.
- Memory a class takes itself in its `construct` stays its own, and its `destruct` frees it the way it took it.
- A local of class type whose chain declares `destruct`, replaces the `destroyed` hook or has `own` fields is destroyed at the end of its block, as if `destroy(&c)` had been written as the last `defer`. A heap object is never destroyed by itself.
- A local array of such a class is destroyed element by element at the end of its block, last to first.
- A local of an owning struct or tuple is torn down part by part at the end of its block, on every exit. A class value is torn down so too. A local of an owning variant is torn down by its tag: the fields of the case it holds, and nothing else. Held as a field, an array element, a collection element or the value of a `?T`, an owning struct, tuple or variant goes with its owner.
- An `own` slice of class values destroys its elements last to first before its buffer is freed. Every sequence of class values has that one order.
- A direct call `c.destruct()` is refused.
- A function deletes or destroys only what it received as `own`. `delete(p)` and `destroy(p)` of a parameter without `own`, and `destroy(&b)` of one, are refused, and the message names `own`. A lent parameter keeps the message of a lent pointer. `delete` and `destroy` of a part of a singleton are refused as well, since the singleton outlives the program. `free` of `anti.mem` stays for memory from C.
- When a `construct` fails, the parts that were built before it are torn down in reverse order. The fields of the failing class go first, last to first: each field already set, and a field not set yet holds nothing. The part of the base goes after them, as an object of the base does: the `destruct` of every base whose `construct` finished, then the fields. The `destruct` of the failing class itself does not run. A `construct` without arguments finished before the failing one began, and one with arguments finished when `self.super.construct(args)` gave no error. What a `construct` holds in a local at its `fail` goes on the fail path, which `undo` writes.
- The memory model stays C's for heap objects. Nothing frees a heap object but `delete`, the teardown of its owner and `=` to the `own` field that holds it.

## Ownership and copies

- `own` before a pointer or slice field says the object owns the memory behind it. It is refused on `str`, which is immutable and shared. It is refused on inline class and struct fields, which are owned by definition. A class value held inline is destroyed with what holds it. A local whose inline field needs a teardown is therefore torn down at the end of its block. Ownership is a tree by rule, and antic checks it where one function shows the mistake. A reference to a local or a parameter that would outlive it fails the safety check `escaping-local`. A use of a value after `delete`, `destroy` or a move of it fails the safety check `use-after-free`. Two places that hold one object, of which one frees it while the other keeps its pointer, are left to the run time, where `--memory-checks` and the versions of a `Pool` find them. "Compile-time checks of 2026-10-20" in `docs/decisions.md` holds both checks.
- `dup` gives the kind it is given. `dup(x)` of a class value gives a value, copied as a class value held inline is copied, and dispatches `copied`. `dup(p)` of a pointer gives a new object and a pointer. `*` applied directly to the result of `dup` or `alloc` is refused, since nothing could ever free the object it points at. `dup(*p)` or `dup(x)` copies the value, and a `let` keeps the pointer. `dup(p)` allocates the object's concrete size from the descriptor and copies it. Value fields copy. `own` fields and inline class fields get fresh memory and a copy of their contents, recursively. Other pointer fields copy the address. `Object.copy(self, to: *Object)` is the function behind it. It fills `to`, which `dup` has already allocated at the concrete size from the descriptor. A class may replace it with `concrete fn copy(self, to: *Object)`, which fills the fields of `to` and never allocates. `dup` returns a pointer of the same static type as `p`.
- `=` between two values of a class with `own` fields anywhere in its chain is refused, because a byte copy would give two owners. `dup` is the way, and the message says so. The refusal applies to copying an existing value. A fresh value on the right, a literal, `T(args)` or the result of `dup(x)`, is a move and stays allowed, so `shelf.items[0] = Item { ... }` compiles. `=` into a place that holds an owning value destroys the old value first, then moves the new one in. A place whose table is zero, an unfilled element of `alloc(T, n)`, holds no value, and nothing is destroyed. The zero-table trap stays for use, not for assignment into. Every place a program can assign into before it holds a value has a zero table there: `alloc(T, n)` zeroes its elements, and the compiler zeroes the storage it supplies for the out pointer of a `catch` binding before the call. `=` between values without `own` fields copies bytes, table pointers included.
- `=` to an `own` field first tears down the value the field held, as `unique_ptr` does in C++. The object behind an `own` pointer is deleted through its table, and an `own` slice tears its elements down last to first and frees its buffer. The new value is complete before the old one goes, and the old memory goes back to the C library. A field given the pointer it holds keeps it. An `own` field of `self` that `delete`, `destroy` or a move left dead holds no value, and `=` to it tears nothing down, by the safety check `use-after-free`. Through any other object, a program that deleted the old value before the `=` would free it twice. A store through a pointer to the field, `let at = &o.f; *at = v;`, is no `=` to the field and tears nothing down, as `release` gives up the object of a `unique_ptr`.
- `take(x.f)` moves the object out of an `own ?*T` field and leaves `none` in it. It takes an `own` field of an optional pointer alone, and a field that cannot be `none` is refused. The value is a fresh owner, which moves on as every `own` value does. A statement that drops the value is refused, since nothing would own the object. A list whose nodes own their successor pushes at its front with `n.next = take(self.head);`.
- An owning struct, tuple or variant follows the same rules. `=` refuses to copy an existing one and `dup(s)` copies it, each part that owns something as `dup` copies it. `dup` of a variant copies the fields of the case its tag names. It moves when it is returned or passed to an `own` parameter, and naming it after a move is refused. `dup` of a struct, a tuple or a variant that owns nothing gives its bytes. `dup(x)` of a value of a type parameter copies the value itself in every copy of the generic, so a pointer argument gives its address and never a copy of the object.
- An owning local named in a tuple literal, an array literal, a struct literal, a class literal or the literal of a variant case moves into it, as into an `own` parameter, and naming it after the move is refused. So does an `own` parameter. The local moves once the literal has read every part, so a later part may still read it, and `(k, k)` and `[k, k]` are refused. A parameter that is not `own` does not move into a literal.
- In generic code a local of a type parameter moves on `let` and `=`, and into a literal, for every `T`, since the checker cannot know whether the `T` of a copy owns something. So does a local of a value that holds a type parameter in place, such as `(T, int)` or `?T`. Naming it after the move is refused, and `dup(x)` is the copy. The copy that a `for` walk gives stays with its collection, so `let kept = x;` in a generic walk is refused and `dup(x)` copies.
- A parameter that is not `own` belongs to the caller, and it leaves the function in no way that gives it a second owner. `let` and `=`, a tuple, struct, class or variant literal, an `own` argument and `return` refuse one whose value owns something, and in generic code one whose type is a type parameter, since the `T` of a copy may own something. That holds for generic and non-generic parameters alike. The message names both fixes: `own` on the parameter takes the value over, and `dup(p)` copies it. So `fn max<T: lt>(own a: T, own b: T) -> T` takes both values, returns one and tears down the other. A plain pointer owns nothing: `own x: T` whose `T` is a plain pointer such as `*Key` owns the pointer value, one word, and not the object it names, and nothing deletes the object there. Only `own p: *Key` owns the object.
- A value that owns nothing and holds no pointer is copied into an `own` parameter and does not move. The type is concrete at the call site, so a caller that passes `int` locals to `max` keeps them. A value that owns something, one of a type parameter and one that holds a pointer move.
- `serialize` follows `own` fields and writes other pointers as addresses. `equals` compares the contents of `own` fields and the addresses of others. `destruct` frees `own` fields.
- `transient` before a `?*T` or a `?fn(...)` field marks derived state, which the class rebuilds from its other fields. `dup` writes `none` into the copy, which derives its own. The field list of the descriptor leaves the field out, so the default `equals`, `hash` and `serialize` pass over it. The class frees what the field holds in its own `destruct`, and `own` on a transient field is refused.

## Pointers and conversions

- `none` is the pointer that points to no value. It is a concept of the language, and zero is today's encoding of it.
- `&d` converts implicitly to `*B` for every `B` in `d`'s base chain, `*anti.lang.Object` included, and to `*I` for every interface `d` implements. A base conversion is the same address. An interface conversion adds the sub-object's offset. A conversion with two paths, an interface reached through two sub-objects, is refused, and the program names the path: `&c.ser as *Closable`.
- Values never convert. Passing a `Circle` where a `Shape` is expected is an error, and `c.super` is the explicit base part.
- `p is *T` gives a `bool`. `p as *T` on a class pointer is checked and traps on a mismatch. `p as? *T` gives `none` instead. All three work from any base or interface pointer, because every table's descriptor records the offset to the enclosing object.
- `==` and `!=` on class pointers compare object identity: each pointer is adjusted by its offset to the enclosing object, then the addresses are compared. So a `*Serializable` and a `*Drawable` taken from one circle are equal. Pointers of two unrelated class types are a type error. Struct pointers compare addresses.
- `delete`, `destroy`, `dup`, `is`, `as` and every dispatch check the table pointer for zero and trap with the class name. `delete`, `destroy` and `dup` are calls into the runtime and check in every mode, since the check is cheap there. So do the teardown and the copy of a class value held inline. `is`, `as` and a dispatch check in dev mode, and release mode keeps the raw load.

## Tables and dispatch

- Every class has one primary table and one table per implemented interface. A table is a read-only global per concrete class, `anti_Circle_vtable` and `anti_Circle_Serializable_vtable`.
- Entry 0 of every table points at the class descriptor. The remaining entries are the `pub` functions.
- The primary table holds one entry per `pub` function of the base chain. Base entries come first in declaration order, own entries are appended. A derived class's table starts as a copy of its base's.
- An interface table holds one entry per `pub` function of the interface and its chain, in the same order. Its entries point at thunks.
- `concrete fn f(self)` unqualified fills every table that has an entry named `f` and no qualified body of its class. All those entries must share one signature, or the message names the ones that differ.
- The nearest body wins. An unqualified body of a derived class replaces an inherited qualified one in every table with that name, unless the derived class qualifies its own.
- `concrete fn Circle::f(self)`, the class's own name, means the same as the unqualified form and may be written for clarity. Declaring both for one name is an error.
- `concrete fn Serializable::f(self)`, a base or an interface, fills that table only, with that table's signature. A qualified body wins in its table over an unqualified one of its class.
- `concrete` is required on every replacement. A function that matches an inherited entry without it is an error. A `concrete fn` that matches nothing is an error. A replacement of a `final fn` is an error.
- An abstract entry is zero until a class fills it. A class with any zero entry is abstract.
- A call through a pointer is direct when the function is `final`, the class is `final`, or release mode proves no class replaces it. Otherwise it loads the entry and calls it with the object as `self`. Release mode devirtualises across the whole program. Dev mode compiles one module and relies on `final`.
- `self.super.f()` is a direct call to the base's entry. `Serializable.serialize(&self.ser)` is a direct call to the interface's own body by name. A direct call of an abstract function is refused, because it has no body: ``` `area` is abstract in `Shape` and has no body to call ```.
- `c.f()` on a `*Circle` resolves to the unqualified function when there is one. A single qualified body is not ambiguous. When the bodies of `f` are qualified by one interface alone, a call, a bound function and `Circle.f` reach the nearest of them through that interface's table entry. A replacement in a derived class is therefore honoured. When two or more interfaces have qualified bodies of `f` and no unqualified body exists, the use is ambiguous and the message names the interfaces. The caller writes `c.ser.f()` or converts to the interface pointer.

## Descriptor and reflection

- The class descriptor is a read-only record that entry 0 of every table points at. It holds the class name, a pointer to the descriptor of its module, the parent descriptor, size and alignment. The descriptor of a module is a record of its own that holds the module path. Each module has one, written by the module that declares the classes, and `serialize` writes `module.Class` from it. It holds the depth in the chain and an array of ancestor descriptors. For an interface table it holds the offset to the enclosing object. It holds the field list, with name, offset, type id, visibility and an `own` bit. A class or struct field also carries its descriptor. It holds the function list, with name, signature id and table slot.
- `p is *T` is one comparison: the ancestor at `T`'s depth equals `T`'s descriptor. This is Cohen's display.
- A struct that appears in a class or is exported has a descriptor too, unreferenced by the struct. `type_of(T)` gives any type's descriptor.
- `anti.reflect` reads descriptors: `describe(obj) -> ?*byte`, `field_count(d)` and `field(d, index)`, `function_count(d)` and `function(d, index)`, `get(obj, d, index) -> Value`, `set(obj, d, index, value) may fail`, `call(obj, index, args: []Value) -> Value may fail` and `new(name: str) -> ?*Object`, which gives `none` for a class it cannot build. `call` of a function that may fail calls it and fails with the error the function fails with. `Value` is a tagged union of the primitive types, `str` and pointers.
- `call` goes through the table like any dispatch. The compiler emits one trampoline per distinct signature in the program that unpacks a `[]Value` into a call. `new` reads a registry of every class descriptor that the link step writes, allocates, applies defaults and runs `construct`.
- Reflection reaches every field, private ones included, because the descriptor is the class's own data. A `transient` field has no record in the list and is the one exception.
- `--no-reflect` drops the field list, the function list, the trampolines and the registry. It keeps the name, the parent, the size and the ancestors, so `is` and `as` still work.

## The root class

- `anti.lang.Object` is the base of every class without `inherits`. It has no fields beyond the table pointer.
- It declares seven `pub` functions with default bodies over the descriptor: `type_name(self) -> str`, `to_text(self) -> str`, `equals(self, other: *Object) -> bool`, `hash(self) -> u64`, `serialize(self, out: *text.Builder)`, `copy(self, to: *Object)`, and `destruct(self)`, which is empty. A static `Object.deserialize(input, from)` is the counterpart of `serialize`, in the format `anti.json` defines. It takes the object, its strings and the objects it owns from `from`, an `anti.mem.Allocator`. The caller ends the object's life with `destroy(p, from)`, which runs the destruct chain and returns the owned memory to `from`, and then frees what `from` still holds, the object and its strings, through it. A text that fails runs the destruct of every object whose `construct` already ran, newest first, and then gives every block back to `from`.
- A class may replace any of them with `concrete fn`. Replacing `equals` without `hash`, or the reverse, is refused, by decision 27 of "Decisions of 2026-10-11" in `docs/decisions.md`. Beside a replaced `hash`, an `operator fn eq` of the class or of its module stands for `equals`, and beside a replaced `equals` an `operator fn hash` of its module stands for `hash`. The default bodies walk the field list and are slow by design.
- Every table starts with these seven entries after the descriptor pointer, and the nine hooks that "Hooks and tracing" of `docs/anti-language-additions.md` adds follow them. A C program that has the header of one class knows the head of every table.

## Operators

- `operator fn add(self, other: Vec2) -> Vec2` marks a function that an operator calls. `operator` is a contextual word before `fn` and implies `pub`.
- The mapping is a closed table:

| Operator | Function | |
|---|---|---|
| `a + b` | `add` | |
| `a - b` | `sub` | |
| `a * b` | `mul` | |
| `a / b` | `div` | |
| `a % b` | `rem` | |
| `-a` | `neg` | unary |
| `a == b` | `eq` | returns `bool`. `!=` is `!eq` |
| `a < b` | `lt` | returns `bool`. `>` swaps, `<=` and `>=` derive |
| `a & b` | `and` | |
| `a \| b` | `or` | |
| `a ^ b` | `xor` | |
| `a << b` | `shl` | |
| `a >> b` | `shr` | |
| `~a` | `not` | unary |

- `a op b` rewrites to `a.f(b)` when the left operand's type declares `operator fn f`. Only the left operand's type is looked up. A compound assignment does not derive from the binary form. `a += b` on a type whose `operator fn add` gives `+` is refused, and the program writes `a = a + b`. The compound assignments apply to the built-in numbers. They apply lane by lane to a simd struct wherever the operator itself applies, by R037 of "Answers of 2026-10-18". On a value of a type parameter they are refused.
- The language hooks extend the table beyond the operators: `iter` on a collection and `next` and `value` on its iterator for `for x in e`, `index` and `set_index` for `e[i]` and `e[i] = v`, and `hash` for a key of a hashing collection. "Language hooks", "Iteration" and "Hashing and order" in `docs/anti-language-additions.md` give them. `operator fn` with a name outside the table is an error listing the valid names, and a hook with the wrong signature is an error that states the right one. An `operator fn` is also an ordinary method, so `a.add(b)` is the same call as `a + b`.
- For a struct the operator is a free function in the module that declares the type: `operator fn add(a: Vector2, b: Vector2) -> Vector2`.
- Not overloadable: `=`, `&&`, `||`, `.`, `()`, `as`.
- `operator fn eq` gives a `bool`. One that gives another type, or that takes by value a class with a Mutex, is refused where it is declared.
- Without an `operator fn eq`, `==` on a class value or a struct value is undefined, as before. `==` on class pointers is identity, see [Pointers and conversions](#pointers-and-conversions).

## Static fields and singletons

- `static atomic count: int = 0;` declares a field of the class, reached as `Class.count`. It is a global with the class's mangled symbol. A `static` field must be `atomic`. Mutable globals exist only as atomics, so `parallel` keeps its guarantee.
- `atomic` applies to integer types, `bool` and pointers, on static and on instance fields. An atomic field has no `=` and no `+=`. It has `load()`, `store(v)`, `add(v)`, `sub(v)`, `and(v)`, `or(v)`, `swap(v)` and `compare_swap(expected, new) -> bool`. `add`, `sub`, `and`, `or` and `swap` return the value the field held before the operation. `add` and `sub` take an integer, and `and` and `or` an integer or a `bool`, so a pointer has `load`, `store`, `swap` and `compare_swap` alone. Each operation is a call into the runtime, compiled per target, and the closing guide lists inline sequences as a later optimisation. Reading it without `load()` is refused. Memory order is sequentially consistent, always. `atomic` also marks a local, `let hits: atomic int = 0;`, as "Concurrent classes" in `docs/anti-language-additions.md` gives.
- A static field is the one kind of global the program writes, so it goes to the writable data section of its object format. The sections that hold literals and relocated constants are both protected, and a write to either faults.
- `singleton class Config { }` declares a class with one instance. `Config.get() -> *Config` is generated: lazy, created once with `compare_swap`, from the defaults and then from `construct` when the class declares one. No `alloc` of a singleton by the program, no literal of it outside the class, and `delete` on it is refused.
- The `construct` of a singleton takes no parameters, and the class declares no `get`, since the compiler writes it. No class inherits a singleton. A singleton is never copied: `dup(Config.get())` and `*Config.get()` are refused.
- In a singleton, a field without a marker is read-only after creation. It may be set in `construct` and nowhere else. `atomic` fields are as above. `mutable` fields are ordinary fields the program may write anywhere. `mutable` is a contextual word allowed only in a singleton.
- A read or write of a `mutable` singleton field inside a `worker fn` is an error naming the field and the worker. The same holds inside any function a `worker fn` calls. The check is a whole-program pass over IR, run in every build mode. See [Threads](#threads).

## Threads

- The pointer-free test of `parallel` exempts the table pointer and `own` fields. A class value whose other fields are pointer-free is pointer-free, so `[]Circle` chunks like any array. `[]*Shape` is refused with a message that points at `dispatch`.
- `dispatch obj -> f(args)` submits one object to the pool for `worker fn f(o: *T, args...) -> R`. The other arguments follow the pointer-free rule. The job keeps its arguments. A value that already lives somewhere and owns something, passed to a parameter that is not `own`, stays with the caller, and the job holds a `dup` of it that it tears down once the worker has returned. It returns a `Job` struct. The pool records the object's address in an in-flight map before running and removes it after. A `dispatch` of an object already in flight returns a job whose handle is `none`. `join(job) -> R` blocks and returns the result. `join_all(jobs: []Job)` waits for a set. A dispatched worker may not `delete` its object. Same pool, same inline fallback, same `threads` key of the runtime configuration as `parallel`. The object header stays one word, and the in-flight state is the pool's.
- The value `recv` gives belongs to the block that holds the `recv`, the block of the local a `let` binds it to. The end of that block tears it down unless the program moves it on. `delete(c)` of a channel tears down every value it still holds, the oldest first.
- A worker may take a pointer to a thread-safe object, the one exception to the rule that its parameters hold no pointer. "Concurrent classes" in `docs/anti-language-additions.md` defines a thread-safe class.
- Analysis that only reports runs on the whole program's IR in every build mode. It runs after the last module compiles and before the link. The singleton check, an abstract class no concrete class fills, and a `delete` inside a worker live there. Optimisation that changes code runs on the whole program in release mode only.

## Errors

- `anti.lang.Error` is a class with `pub code: int`, `pub message: str`, `protected own cause: ?*Error = none`, `transient text_cache: ?*byte = none`, `transient kept: ?*byte = none`, `pub at: SourceLocation` and `own frames: ?*StackTrace`. The last two are the origin and the trace, which `fail` fills. See "Error origin and stack traces" in `docs/anti-language-additions.md`. `anti.lang.NoneDereference` inherits it and is the error of a `catch` on a `?*T`. The class lives in `anti.lang`, the root of the standard library, which imports nothing, so every module names it without an import cycle. Libraries subclass it. `Error.new(code, message)` and `Error.wrap(code, message, cause)` build one.
- `text_cache` is private and holds the text of the error. `e.text()` forms it at the first call, ends it with a NUL and keeps it, and later calls give the same bytes. The `str` it returns is valid for the life of the error, and `destruct` frees the buffer. The field is `transient`, so `dup` leaves the copy without it and the copy forms its own, and the default `equals`, `hash` and `serialize` pass over it.
- `kept` is private and holds the bytes of `message` when the error owns them, as an error of `fail` with a `str` that is no literal does. `destruct` frees them. The field is `transient`, and the `copied` hook of `Error` gives the copy that `dup` makes a copy of the bytes of its own.
- `fail` takes any `str`, an `f"..."` among them. The error owns a copy of the text, so the bytes the text came from may go before the error does. `fail "text"` with a literal is `fail Error.new(0, "text")`, and every such error has code 0.
- `e.text()` gives the origin, the code, the message and the cause chain, and the trace when there is one. Each error of the chain is `error N: message`, or the message alone when its code is 0, and each cause follows on its own line after `  caused by: `. `e.print()` writes the text and a newline to stderr. `e.fatal()` prints and exits with `e.code`, or 1 when the code is 0.
- `anti.error` holds the conveniences. `error.SystemError` inherits `Error` and adds `pub errno: int`, the number the system gave. `SystemError.from_errno()` and `SystemError.from_win32()` build one, with the number in both `errno` and `code`. `error.on_fatal(f)` registers one function that runs before `fatal` exits. It stores the function in an `internal` singleton of `anti.lang`, which `fatal` reads. `error.check(e)` calls `fatal` on an error that is not `none`.
- A function that can fail is written with `may fail`, which "Failing functions" in `docs/anti-language-additions.md` gives. A function that cannot fail returns its value. A function whose only failure is "not present" may return `bool`.
- A call to a failing function must handle the error. A bare call that drops it is a compile error.
- `let n = f(args) catch e { ... };` handles it at the call. The compiler supplies the out pointer for `n`, over storage whose table it zeroes first, so the `=` the callee writes destroys nothing. The handler either leaves the enclosing block or ends with `yield v`, a value of `n`'s type that takes the place of the result. At a parameter or a `let` that names its type, that type is `n`'s type, so the handler of a call at a `*Shape` may yield any `*Shape`. `n` is a local of its type and is destroyed at the end of its block, as any other is. A handler that leaves the block instead passes over it, since the call wrote nothing there. `catch { }` binds no name. `catch fatal` prints and exits. `catch none` counts a failure as `none`, where the result can be `none`.
- `try f(args)` is `f(args) catch e { fail e; }` and is allowed only in a function that may fail. The error a handler binds is the `*Error` of that result, since the handler runs on the failure alone.
- `try { ... } catch e { ... }` handles every unhandled failing call in the block. The first error abandons the rest of the block and runs `defer` statements on the way out. Then the handler runs, and execution continues after the block unless the handler left the function. Nothing crosses a function boundary, so nothing is unwound. Nested blocks bind inward. The handler of the block is a handler: `yield;` ends it and goes on after the block, and a `yield` belongs to the innermost handler that holds it. The block gives no value, so its `yield` takes none. `try f(args)` inside the block forwards to the handler of the block and not to the caller.
- The name after `catch` is any identifier, scoped to the handler. It shadows an outer name, and `anti check` warns when it does.
- An error bound by `catch e` is deleted when the handler exits, by `yield`, by falling off the end, by `break` or `continue`. `return e` and `try` pass it to the caller instead. Passing `e` to a parameter of type `own ?*Error` moves it out of the handler, which then does not delete it, and `Error.wrap` takes its cause so. `delete(e)` moves it the same way, and the handler names it no more after the `delete`. `catch { }` deletes it at once. A handler that keeps the error writes `dup(e)`, and a bare `e` stored into anything is refused.
- A `construct` that may fail uses the same forms: `let c = alloc Circle(10.0) catch fatal;`.

## The C view

- The header of an exported class declares the full layout as nested C structs: `struct Shape { struct anti_Object base; float x; float y; }` and `struct Circle { struct Shape base; struct Serializable ser; float r; }`, with `struct anti_Object { const struct anti_Object_vtable *vtable; }` innermost. Private fields carry `/* private */`, `own` fields carry `/* own */`.
- It declares the table type per class and per interface, `struct Shape_vtable` and `struct Serializable_vtable`, with the descriptor pointer first and one function pointer per `pub` function of the chain. It declares one `extern const` table per concrete class per table, `anti_Circle_vtable` and `anti_Circle_Serializable_vtable`, and each descriptor as `extern const`.
- An abstract class gets layout and table type, no table symbol and no init, with a comment saying why.
- It declares a prototype per `pub` function, `float Circle_area(struct Circle *self);`, and per static function, `struct Circle Circle_new(float r);`. Private and protected functions do not appear. Static atomic fields appear as `_Atomic` globals under the `anti_` prefix.
- Every generated helper is under the `anti_` prefix and never collides with a user function: `anti_Circle_init(c)` sets every table pointer and writes every default, then runs `construct` when it takes no arguments. `anti_Circle_construct(c, args...)` is the counterpart of `Circle(args)`: it prepares `c` as `anti_Circle_init` does, runs a `construct` with arguments on it and returns `struct anti_Error *` when that `construct` may fail. `anti_Circle_delete(c)` runs the `destruct` chain, frees `own` fields and the object. `anti_Circle_destroy(c)` runs the chain without the free. `anti_Shape_area(s)` is a `static inline` dispatch wrapper through the table, beside the direct `Shape_area`. `anti_Circle_as_Serializable(c)` returns the interface pointer.
- The header compiles as C11 and as C++17. Names that are keywords in either get a trailing `_`, and so does a parameter or a field named after the macro of an export constant. An `export fn` named after a keyword is refused, since its name is its symbol. No generated struct is named `class`.
- A bound function crosses as a struct of two pointers. A class is exportable when every `pub` function follows the export signature rule. `anti bind --header` writes all of the above from the `.antl`.
- A bound struct is never a class. A C library's struct has no table pointer and gets none.
- An owning struct, tuple or variant keeps its layout in the header, and a comment before it marks it as owning. C code then does not copy it by value and keep both copies.

## Messages

- `` `r` is private to `Circle` ``
- `` `recompute` is protected in `Shape` ``
- `` `helper` is private to `Counter` ``
- `` `Counter` has no function `rest` ``
- `` `Counter` has no field `rest` ``
- `` `Shape` has open functions `area` and `draw` and must be `abstract` ``
- `` `Shape` is abstract and has no complete value ``
- `` `Circle.area` replaces `Shape.area` and needs `concrete` ``
- `` `Circle.aera` is `concrete` and replaces nothing ``
- `` `Circle` cannot inherit `final` class `Dot` ``
- `` `Circle.area` replaces `final` function `Shape.area` ``
- `` `Serializable` is not abstract and cannot be implemented ``
- `` `serialize` is provided by both `ser` and `log` ``
- `` `&c` converts to `*Closable` through `ser` and through `w`, name one ``
- `` `r` is already a field of `Shape` ``
- `` `count` is `static` and must be `atomic` ``
- `` `destruct` is never called directly, use `delete` or `destroy` ``
- `` `title` is `mutable` in singleton `Config` and `worker fn render` reaches it ``
- `` `Circle` has `own` fields, use `dup` instead of `=` ``
- `` `construct` of `Circle` returns `none` before it sets `r` ``
- `` `construct` returns nothing, and one that can fail is written `may fail` ``
- `` `self.super.construct` is called at the top of the body of `construct` ``
- `` `destruct` cannot fail ``
- `` the error of `parse_int` is not handled ``
- `` `e` outlives its `catch`, use `dup` ``
- `` `[]Shape` holds no complete values, use `[]*Shape` ``
- `` `Sprite` replaces `equals` without `hash` ``
- `` `e` shadows the outer `e` [shadowed-catch] `` as a warning

## Keywords

- Keywords: `class`, `self`, `super`, `abstract`, `concrete`, `enum`, `use`, `inherits`, `implements`, `is`, `dup`, `delete`, `destroy`, `static`, `singleton`, `internal`, `protected`, `catch`, `try`, `yield`. `atomic`, `dispatch`, `join` and `yield` were reserved already.
- Contextual words: `final`, `own`, `transient`, `operator`, `mutable`. They join `packed`, `align`, `by`, `in` after a `for` binding and `fatal` and `none` after `catch`. The keywords and contextual words of rounds four and five are listed under "Keywords" in `docs/anti-language-additions.md`.
- Tokens: `::` in a `concrete fn` qualifier, `as?`, `=>` in `switch`.

## Not in the language

Multiple concrete bases and virtual bases. An `interface` keyword. `virtual` and `override`. Overloading by signature. Generics are specified under "Generics" in `docs/anti-language-additions.md`, compiled as one copy per use. Closures are specified under "Anonymous functions and closures" in `docs/anti-language-additions.md`. Retroactive conformance, a type gaining an interface from outside its declaration. Value polymorphism. Exceptions. Properties and annotations. Anonymous classes. Covariant return types beyond `dup`.

## Example

```anti
import anti.io;
import anti.lang;
import anti.text;

const PI: f32 = 3.14159;

enum Kind: u8 { Circle, Square }

struct Rect
{
	x: f32,
	y: f32,
	w: f32,
	h: f32,
}

abstract class Drawable
{
	abstract fn draw(self);
}

abstract class Serializable
{
	abstract fn serialize(self, out: *text.Builder);
}

abstract class Shape inherits Drawable
{
	pub kind: Kind,
	pub x: f32 = 0.0,
	pub y: f32 = 0.0,

	const MAX_SIDE: f32 = 1000.0;
	static atomic count: int = 0;

	abstract fn area(self) -> f32;

	fn construct(self)
	{
		Shape.count.add(1);
	}

	pub fn move(self, dx: f32, dy: f32)
	{
		self.x = self.x + dx;
		self.y = self.y + dy;
	}

	pub fn describe(self) -> str
	{
		return self.type_name();
	}
}

final class Circle inherits Shape
{
	implements ser: Serializable,

	r: f32,

	fn construct(self, r: f32) may fail
	{
		if r <= 0.0 {
			fail lang.Error.new(1, "radius must be positive");
		}
		self.kind = Kind.Circle;
		self.r = r;
	}

	concrete fn area(self) -> f32
	{
		return PI * self.r * self.r;
	}

	concrete fn draw(self)
	{
		io.println("circle");
	}

	concrete fn Serializable::serialize(self, out: *text.Builder)
	{
		out.append(f"circle {self.r}");
	}
}

class Square inherits Shape
{
	side: f32,
	own label: []byte,

	pub fn new(side: f32) -> Square
	{
		let buf = []byte { ptr: alloc(byte, 8), len: 8 };
		return Square { kind: Kind.Square, side: side, label: buf };
	}

	concrete fn area(self) -> f32
	{
		return self.side * self.side;
	}

	concrete fn draw(self)
	{
		io.println("square");
	}

	concrete fn describe(self) -> str
	{
		self.clamp();
		return self.super.describe();
	}

	fn clamp(self)
	{
		if self.side > Shape.MAX_SIDE {
			self.side = Shape.MAX_SIDE;
		}
	}
}

class Sprite
{
	use rect: Rect,
	pub texture: int,
}

class Vec2
{
	pub x: f32,
	pub y: f32,

	operator fn add(self, o: Vec2) -> Vec2
	{
		return Vec2 { x: self.x + o.x, y: self.y + o.y };
	}
}

singleton class Config
{
	path: str = "config.toml",
	atomic requests: int = 0,
	mutable title: str = "untitled",
}

fn total(shapes: []*Shape) -> f32
{
	let sum: f32 = 0.0;
	for s in shapes {
		sum = sum + s.area();
		s.draw();
	}
	return sum;
}

fn main() -> int
{
	let c = alloc Circle(2.0) catch fatal;
	defer delete(c);
	let s = Square.new(3.0);
	c.move(1.0, 1.0);
	let shapes: [2]*Shape = [c, &s];
	let t = total(shapes[0..2]);
	if shapes[1] is *Square {
		let q = shapes[1] as *Square;
		io.println(q.describe());
	}
	let copy = dup(c);
	let f = c.area;
	let a = f();
	assert(a > 12.0);
	delete(copy);
	let ser = c as *Serializable;
	let b = text.Builder.new();
	ser.serialize(&b);
	let sp = Sprite { rect: Rect { x: 0.0, y: 0.0, w: 8.0, h: 8.0 }, texture: 7 };
	sp.x = 4.0;
	let v = Vec2 { x: 1.0, y: 2.0 } + Vec2 { x: 3.0, y: 4.0 };
	Config.get().requests.add(1);
	io.println(Config.get().title);
	return 0;
}
```

The example shows, in order: an enum with an underlying type, a struct that is only data, two interfaces, an abstract class that inherits one and leaves both open. Then public fields with defaults, a constant, a static atomic, a `construct` without arguments, a shared function and a root call. Then a `final` class with a private field, a `construct` with an argument that can fail, three replacements including one qualified by interface. Then a class with an `own` field filled from `alloc` and a static `new`, a replacement that calls `super`, a private helper, a class that uses a struct, an operator, and a singleton. Then a `for` over a slice with dispatch, `alloc` with arguments and `catch fatal`, `defer delete`, `is` and a checked `as`, a deep `dup`, a bound function, an interface pointer, an operator in use, and the singleton in use. `s` is destroyed at the end of `main` because `Square` has an `own` field.

## Consistency checklist for the book

Every chapter is checked against the object model document. A chapter that says otherwise is corrected to match. The points most likely to disagree with older text:

- Chapter 2: structs are fields only. Classes are the only place for functions, defaults, constants, `inherits`, `implements` and `use`. Fields are private unless `pub`. `for` and `switch` exist. `construct` and `destruct` exist and run when the model says. The error forms are `catch`, `try` and the `try` block, and a bare failing call is an error.
- Chapter 4: the keywords and contextual words listed above, `::`, `as?` and `=>`.
- Chapter 5: the class body grammar, `abstract class`, `final`, `singleton class`, `alloc T { }` and `alloc T(args)`, `is`, `dup`, `delete`, `destroy`, `catch` and `try` forms, `operator fn`, `concrete fn X::f`.
- Chapter 6: resolution order, the four visibility levels, table layout and replacement checking, abstractness. The pointer conversions and the two-path refusal, the export rule, the handled-error rule, every message listed above.
- Chapter 7: atomic operations, `assert`, and the error branch as IR.
- Chapter 8: tables, thunks, descriptors and prototypes as read-only globals. Literal lowering, `construct` and `destruct` chains, scope-end destruction, the indirect call, `super`, `is`, `as`, `dup`, bound functions, `catch` and `try` lowering.
- Chapter 9: classes, tables, descriptors, `internal` and visibility bits in the interface and the IR of a library file.
- Chapter 10: devirtualisation in release mode, the whole-program analysis pass in every mode.
- Chapters 14 and 15: the atomic patterns, thunks.
- Chapter 18: class layout, interface sub-objects, the nested base with its padding, defaults in literals.
- Chapter 22: the exemptions, `dispatch`, `join`, the in-flight map, the singleton check.
- Chapter 23: the C view above, with the two worked examples.
- Chapter 24: the compiler's side of the model, in the order above.
- Every listing in every chapter compiles under the rules above and is pinned by a test.
