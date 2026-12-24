---
title: "The tool"
description: "Modules and imports, visibility across modules, library files, anti.toml, dependencies and the lock file, anti build and its cache, anti check, anti fmt, anti doc, anti license and anti symbols."
summary: "Modules, imports and direct imports, visibility, library files, the manifest `anti.toml`, dependencies and `anti.lock`, `anti build` and its cache, `anti check`, `anti fmt`, `anti doc`, `anti license` and `anti symbols`."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-24T09:00:00+01:00
draft: true
weight: 180
tags: [compilers, programming-languages]
keywords: [modules, imports, visibility, library files, build tool, manifest, lock file, dependency resolution, build cache, formatter, documentation generator, licence notice, symbols]
---

A program that grows gets more than one file and takes code of others. Somebody has to build it, check it and deliver it. This chapter describes how. The first three sections hold the language side: modules, what they show each other, and the file that a compiled module becomes. The rest holds `anti`, the tool of a project.

Each section opens with "In short": what it is for, an example and its cost. Read those first. The parts after them hold every rule, option and message.

| You want to | Section |
|---|---|
| use code of another file, or name your own files | [Modules and imports](#modules-and-imports) |
| hide a function or a field from other files | [Visibility across modules](#visibility-across-modules) |
| know what a compiled module is | [Library files](#library-files) |
| name your package, its version and its directories | [anti.toml](#antitoml) |
| use a package of somebody else | [Dependencies and the lock file](#dependencies-and-the-lock-file) |
| build and run, and know what is compiled again | [anti build and its cache](#anti-build-and-its-cache) |
| check a project before you share it | [anti check](#anti-check) |
| give every source the same form | [anti fmt](#anti-fmt) |
| write pages from your doc comments | [anti doc](#anti-doc) |
| list the licences in a program | [anti license](#anti-license) |
| read a stack trace of a program that a user runs | [anti symbols](#anti-symbols) |

Three facts hold in the whole chapter. One source file is one module, and a module reaches another through its library file. `anti` reads the manifest `anti.toml` of the current directory. It compiles through the driver of antic, which is linked into it, so no `antic` process starts.

[Chapter 1]({{% relref "01-getting-started" %}}) holds `anti new`, a first `anti build` and `anti run`. [Chapter 17]({{% relref "17-c-interop" %}}) holds `anti bind`, and [chapter 19]({{% relref "19-tests" %}}) `anti test`.

## Modules and imports

### In short

Every source file is a module, and its place on disk is its name. `import` makes a module usable in the file, and you reach its items through its last segment, as in `io.println`. An alias gives the module a shorter name, and `{ }` after the path brings in single names.

```anti
//! name: guests
import anti.collection.{List};
import anti.io;
import anti.text as t;

fn main() -> int
{
	let names = List<str> { };
	names.push(t.trim("  ann "));
	names.push(t.trim("bob  "));
	for name in names {
		io.println(f"[{name}]");
	}
	return 0;
}
```

```text output
[ann]
[bob]
```

`List` stands without a prefix, since the import names it. `t.trim` is `trim` of `anti.text`, and `io.println` needs no more than the plain import. Prefer the plain form, because it shows at each use where a name comes from.

Your own files work the same way. In the project `com.example.cafe`, the file `src/com/example/prices.anti` holds a price.

```anti
//! name: prices
/// The price of `cups` cups of tea, in cents.
pub fn tea(cups: int) -> int
{
	return cups * CUP;
}

const CUP: int = 180;
```

The program in `src/com/example/cafe.anti` imports it and calls the function.

```text
import anti.io;
import com.example.prices;

fn main() -> int
{
	io.println(f"three cups: {prices.tea(3)} cents");
	return 0;
}
```

`anti run` prints `three cups: 540 cents`. `tea` is `pub`, so the program may call it. `CUP` is not, so `prices.CUP` is refused outside its file.

Split a file when a part of it has a purpose of its own, such as reading a format. Two modules cannot import each other, so put what both need in a third.

Cost: none when the program runs. A dev build calls a function of another module and never inlines it, and a release build may.

### What you know

A Java source file names its package, and the directories mirror the packages. `import` names a class, which the class loader finds on the class path at run time. C pastes the text of a header with `#include`, and the linker joins the objects by the names of their symbols. C++ adds namespaces for names, and the modules of C++20 compile an interface into a binary file that an importer reads.

### The feature

One source file is one module. Its module path is the path of the file below the search root that holds it, with dots for the slashes and without `.anti`. Under the root `src`, the file `src/com/example/shapes.anti` is the module `com.example.shapes`. antic makes the file and the root absolute and normalises both first, so `./src/com/example/../example/shapes.anti` names the same module. A file under no root takes its file name alone, `shapes`. `anti build` gives antic the source directory of `[layout]` as the root.

The segments of a module path follow four rules.

- Each segment is a lowercase identifier. `anti build` refuses another file name with `` `bad-name` in ./src/com/example/bad-name.anti is not a lowercase identifier ``.
- No segment is a keyword. antic refuses the file `src/app/defer.anti` with `` antic: `defer` in src/app/defer.anti is a keyword ``, and `import app.defer;` does not parse.
- A path under `anti.` belongs to the standard library. A library with such a path is refused with `the module path ... is reserved for the language's own libraries`.
- A library whose path has one segment gets the warning `single-segment-path`, since such a path is for the files of a program. A third party starts its paths with a root it owns, as `com.example`.

An `import` line makes a module visible in the file. It has three forms.

| Form | The file names |
|---|---|
| `import com.example.shapes;` | `shapes.Square`, by the last segment |
| `import com.example.shapes as sh;` | `sh.Square`, by the alias alone |
| `import com.example.shapes.{Square, CORNERS};` | `Square` and `CORNERS` without a prefix, and `shapes.Square` as well |

The rules of the checker:

- The `import` lines stand first in a file, before every item. An `allow` of the whole file may stand among them.
- A module is imported once in a file. A second import of it is refused, with an alias or a list as well.
- A name of a direct import is a `pub` item of the module. A name that clashes with a name of the file is refused, naming both. `anti fmt` sorts the list.
- An expression reaches a module by its last segment or its alias. A dotted path such as `com.example.shapes.Square` stands in no type and no expression.
- A module the file does not import is unknown, and so are its types.
- Two modules that import each other are refused, and `anti build` names the cycle: `anti: the imports form a cycle: com.example.a -> com.example.b -> com.example.a`.

The program below uses an alias and a direct import on modules of the standard library.

```anti
//! name: imports
import anti.io as out;
import anti.text.{Builder, equal};

pub fn same(a: str, b: str) -> bool
{
	return equal(a, b);
}

export fn same_c(a: ?*byte, b: ?*byte) -> bool
{
	return same(text.from_c(a), text.from_c(b));
}

fn main() -> int
{
	let b = Builder { };
	b.add("one");
	b.add(" two");
	let whole = b.text();
	let x = "a";
	let y = "b";
	let line = text.format(f"{whole}: same {same(whole, whole)}, equal {equal(x, y)}");
	out.println(line);
	delete(line);
	return 0;
}
```

```text output
one two: same true, equal false
```

The checker refuses the following.

```anti refused
//! error: `anti.text` is imported on line
import anti.text;
import anti.text.{equal};
```

```anti refused
//! error: `equal` of `anti.text` clashes with `equal` declared on line
import anti.text.{equal};

fn equal(a: int) -> int
{
	return a;
}
```

```anti refused
//! error: cannot find module `com.example.nowhere`
import com.example.nowhere;
```

```anti refused
//! error: an `f"..."` stands as an argument at a parameter of type `Format`
fn name(n: int) -> str
{
	return f"n is {n}";
}
```

An import reads the library file of the module, never its source. antic looks for `com/example/shapes.antl` under each `-I` root in order, and under `std/` of the runtime archive last. It then reads the imports of each file it found, until every module the program reaches has its file. A library file comes from `antic -c`, so the imported module is compiled first. `anti build` compiles the modules of a project in the order of their imports. A session by hand:

```sh
antic -I src -c src/com/example/shapes.anti
antic -I src src/com/example/prog.anti -o prog
```

A library file named on the command line that holds the module antic compiles is refused: `` antic: com/example/lib.antl holds module `com.example.lib`, which this command compiles ``.

### How antic builds it

A module is a namespace of symbols. Every function has the symbol of its module path and its name, `anti.text.equal`, with the dot, so two modules may declare the same name and no C program can call either by accident. An alias and a direct import change what the file writes and never the symbol: `t.equal` and `equal` above both call `anti.text.equal`.

An import runs no code. It hands the checker the interface of the library file and nothing else.

A dev build compiles one module into one object. A function of the module is a global symbol with `hidden` visibility. The objects of the program link to it, and nothing outside the program sees it. A call into another module is a direct call of a declared symbol:

```llvm excerpt=imports target=linux-x86_64 mode=dev
define hidden noundef zeroext range(i8 0, 2) i8 @imports.same(i64 %p0.0, i64 %p0.1, i64 %p1.0, i64 %p1.1)
...
  %v10 = call range(i8 0, 2) i8 (i64, i64, i64, i64) @anti.text.equal(i64 %v3, i64 %v5, i64 %v7, i64 %v9)
...
declare noundef zeroext range(i8 0, 2) i8 @anti.text.equal(i64, i64, i64, i64)
```

- `same` is `hidden` and carries its module, `imports`, in its symbol.
- The call passes the two `str` values as four integers, a pointer and a length each, by the C convention of [chapter 5]({{% relref "05-functions" %}}).
- The `declare` line is all the object knows of `anti.text.equal`. Its body is in the object of `anti.text`, so a dev build never inlines across modules.

A release build reads the IR of every module from its library file and compiles the whole program as one module. Every function is `internal` there, and opt inlines across the modules:

```llvm excerpt=imports target=linux-x86_64 mode=release
define internal noundef zeroext range(i8 0, 2) i8 @same_c(ptr noundef %p0, ptr noundef %p1)
b0:
  %v1.i = icmp eq ptr %p0, null
...
  %v17.i = tail call { i64, i64 } @anti_rt_text_from_c(ptr nonnull %p0)
...
  %v12.not.i.i = icmp eq i64 %v3, %v8
...
  %bcmp.i.i = tail call i32 @bcmp(ptr %0, ptr %1, i64 %v3)
...
imports.same.exit:
```

- `same_c` tests each C string for `none` and calls the runtime for it. `from_c` of `anti.text` is gone, inlined.
- The compare of the two lengths and the `bcmp` of the bytes are the body of `anti.text.equal`, inlined into `same`, which is inlined into `same_c`. The label `imports.same.exit` is where the inlined `same` ends.

Where it lives: `modpath_of_source` and `modpath_reserved` of `src/antic/modpath.c` give the module path, and `module_name` of `src/antic/driver.c` checks it. `search_roots` and `driver_find_libraries` of `src/antic/driver_search.c` find the library files. `sema_declare_import` and `sema_declare_direct_names` of `src/antic/sema_declare.c` declare the names, and `src/anti/units.c` orders the modules of a project and names a cycle.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| An import at run time | nothing: no code, no data, no start | the same |
| A call into another module | one direct call. The body stands in another object and is never inlined | one call, or none after opt inlines it |
| The symbol of a function | global, `hidden` | `internal` |
| An import at compile time | one read of a library file, and of each file it imports in turn | the same, and the IR of every function of the file joins the program |
| A copy of a generic of another module | compiled in each module that uses it, and merged at the link, as [chapter 10]({{% relref "10-generics" %}}) describes | compiled once |

The three forms of an import give the same code. A plain import keeps the module visible at each use, which a reader of a long file follows. An alias resolves two modules with one last segment. A direct import suits names used on many lines, as the types of `anti.collection`.

### Pitfalls

For a Java programmer:

- An import names a module and never a class. `import com.example.shapes.Square;` is no import form, and `import com.example.shapes.{Square};` is.
- Nothing is found at run time. A module missing at compile time is an error, and the program holds every module it reaches.

For a C programmer:

- An import pastes no text. Two modules may declare the same name, and a module sees what it imports alone, not what its imports import.
- A dev build calls every function of another module through a symbol, as C calls a function of another file. A release build inlines across modules.

For a C++ programmer:

- No namespace is opened. `using namespace` has no counterpart, and a direct import lists each name.
- An import does not compile its module. The library file must exist, and `anti build` writes it.

## Visibility across modules

### In short

Everything in a module is private until you write `pub`. A private function or field is usable in its own file and nowhere else. You can change it without a look at the rest of the program. `pub` is a promise to the other modules.

```anti
//! name: shop
import anti.io;

/// The cash of a shop, in cents.
pub class Till
{
	cents: int = 0,

	/// Put `amount` in. An amount below zero is ignored.
	pub fn pay(self, amount: int)
	{
		if amount > 0 {
			self.cents += amount;
		}
	}

	pub fn total(self) -> int
	{
		return self.cents;
	}
}

fn main() -> int
{
	let till = Till { };
	till.pay(250);
	till.pay(-100);
	io.println(f"{till.total()} cents");
	return 0;
}
```

```text output
250 cents
```

Another module can call `pay` and `total`. It cannot write `cents`, so no other file can put a negative amount in. `main` stands in the same file and could write it.

Start private, and add `pub` when another module needs the item. A function that a test calls can stay private, since [tests]({{% relref "19-tests" %}}) stand in the same file.

Cost: none. The compiler checks it, and nothing of it is in the program.

### What you know

Java has four levels: `public`, `protected`, the package level without a keyword, and `private`, and the virtual machine checks them again when it links. C has two: a name with external linkage that every object sees, and `static`, which keeps a name in its file. C++ adds `public`, `protected` and `private` for the members of a class, and `friend` to reach past them.

### The feature

Anti has two levels. An item of a module and a member of a class are `pub` or private.

| Marker | An item | A function of a class | A field of a class |
|---|---|---|---|
| `pub` | every module | everywhere, through the table | everywhere |
| none | the module | the module | the module |

A private member is visible in the whole module: in its class, in a class below it, and in every function of the module. A module that imports another reaches its `pub` items and members alone.

Three more rules complete the table.

- An `abstract fn` keeps the level it is written with, and stands in the table at either level. A class of another module that leaves a private one open cannot be inherited outside its module, since no class there can fill it.
- A `concrete fn` keeps the level of the function it replaces, and one written `pub` over a private function is refused. An `operator fn` is `pub`.
- A class of another module that inherits a class reaches its `pub` members alone.

The program below holds a private function, a private field that a function of the class reads, and a class below that writes the field.

```anti
//! name: visible
import anti.io;

pub class Counter
{
	pub count: int = 0,
	step: int = 1,

	pub fn add(self)
	{
		self.bump(self.step);
	}

	fn bump(self, by: int)
	{
		self.count += by;
	}

	pub fn probed(self) -> int
	{
		return self.count + self.step + 5;
	}
}

class Double inherits Counter
{
	pub fn twice(self)
	{
		self.step = 2;
		self.add();
	}
}

fn main() -> int
{
	let c = alloc Double { };
	c.add();
	c.twice();
	io.println(f"count {c.count}, probed {c.probed()}");
	delete(c);
	return 0;
}
```

```text output
count 3, probed 10
```

`protected` is refused.

```anti refused
//! error: `protected` is no level, an item or a member is `pub` or private to its module
class Square
{
	pub side: int = 0,
	protected cached: int = 0,
}
```

Across modules a private member of a class is reported with the module that declares it. A private function of a class of a library is reported as private, since the library file carries its name. A private item of a module is reported as missing. The module `com.example.shapes` below holds a private function and a class `Square` with the private function `secret`.

```text
src/com/example/use_private.anti:5:9: error: `shapes` has no public item `private_here`
src/com/example/use_secret.anti:5:9: error: `secret` is private to `com.example.shapes`
```

### How antic builds it

Visibility exists in the checker alone. A private function has the same symbol and the same linkage as a `pub` one: global and `hidden` in a dev object, `internal` in a release build. A function with `self` of a class has an entry in the table of the class at either level, and a call through a pointer to a class dispatches through it.

```llvm excerpt=visible target=linux-x86_64 mode=dev
  %v13 = getelementptr i8, ptr %v12, i64 40
...
define hidden void @visible.Counter.bump(ptr noundef nonnull dereferenceable(24) %p0, i64 noundef %p1)
...
ptr @visible.Counter.destroy, ptr @visible.Counter.add, ptr @visible.Counter.bump, ptr @visible.Counter.probed }>
```

- `add` calls `bump` through the entry at byte 40 of the table, which is 5 times 8.
- `bump` is `hidden`, as every function of the module is.
- The table of `Counter` ends with `add`, `bump` and `probed` after the three functions of `Object`. With the descriptor it has 7 entries.

The interface in the library file of a module carries its `pub` items and the functions with `self` of each class. A class below lays out the same table. A private one carries its level, and a private constant of a body its name alone, so a message names it as private. A generic carries every function of its body, private ones included, since a module that makes a copy compiles them. The IR of the file holds the body of every function, for the release build that compiles the whole program. The C header of `--lib` declares the exported items alone.

Where it lives: `sema_call.c` and `sema_expr.c` of `src/antic/` check a member, and `sema_declare_direct_names` of `src/antic/sema_declare.c` an item of a library. `carried_member` and `is_private_member` of `src/antic/antl_write.c` decide what the library file carries, and `src/antic/header.c` what the header declares.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| A check of visibility | none at run time | none |
| A call of a function with `self` of a class, through a pointer | two loads and an indirect call | a direct call where the whole-program pass devirtualises it |
| A table entry | one pointer, 8 bytes, per function with `self` of the class | the same |

A helper that no other module needs is private. One without `self`, or outside a class, costs no table entry and is never dispatched. An item or a member another module calls is `pub`.

### Pitfalls

For a Java programmer:

- No level is shared by a package. An item without a marker is private to its module, and a member without one as well.
- No `protected` exists. A class below in another module reaches the `pub` members of its base alone.

For a C programmer:

- A private function is no `static` function. Its symbol is global and `hidden` in a dev object, so two private functions of two modules never clash, and the linker sees both.
- No class reaches the C header, since `export` takes none. The fields of an exported struct are all in it, private ones included, and C code reads every one.

For a C++ programmer:

- No `friend` exists. Every function of the module of a class reaches its private members, and no function of another module does.
- A private function with `self` is virtual inside its module: a class of the module replaces it with `concrete fn`. A class of another module cannot.

## Library files

### In short

A library file is a compiled module, with the suffix `.antl`. It says what the module offers. It also holds the code, in the form between source and machine code. Another program can use the module with that file alone, without its source.

You seldom touch one, since `anti build` writes and finds them. By hand it takes two commands. `units.anti` holds the conversions of the section [anti.toml](#antitoml), and `trip.anti` imports them.

```sh
antic -I src -c src/com/example/units.anti
antic -I src src/com/example/trip.anti -o trip
./trip
```

```text
a pool of 25 m is 82.0 ft long
```

The first command writes `src/com/example/units.antl`. The second finds it below `src` and reads no source of `units`.

Send library files to people who write Anti. For people who write C, build a [library for C]({{% relref "17-c-interop#libraries-for-c" %}}).

Cost: one file per module for all six targets, under 1 KB for `units`. The program holds nothing of the file but the code it reaches.

### What you know

A C library ships a header, which every user compiles again, and an archive or a shared object of machine code for one target. A Java library ships class files of bytecode, which hold the interface and the code at once and run on every machine. A C++ library adds templates, whose bodies stand in the header, since each user compiles its own instances.

### The feature

A library file, `<module>.antl`, holds the public interface of one module, the checked tree of each of its generics and the IR of every function. It holds no machine code. `antic -c` writes it, beside the source or at the path of `-o`. Its package header then names the module and the version `0.0.0`, where `anti build` writes the name and the version of `anti.toml`. An import reads it, as "Modules and imports" describes, and `anti doc` writes the pages of a module from it.

| Option of `antic -c` | Effect |
|---|---|
| `--license <spdx>`, `--license-text <file>`, `--attribution <line>` | the licence fields of the header, which a notice reads |
| `--strip-docs` | leave the doc text out |

`anti build` writes the library file of every module of a project under `build/<target>/<mode>/lib/`, and a library project copies them into `dist/`. A dependency is a set of library files, whatever its source.

A library file serves every target. Its IR holds no size and no offset, only symbolic values that the back end lays out for the target it compiles for. `antic -c` writes the same bytes for every `--target`.

The interface in the file carries what another module may name, and what the checker of that module needs:

- every `pub` item, with its type as the source spells it;
- the parameter names of each function, its defaults and its `may fail` flag;
- the value of each constant, and the default of each field, a function it names included;
- each class with its `pub` constants and functions, and every function with `self`, private ones with their level. A private constant and a private function without `self` give their name alone;
- the checked tree of each generic function and type, with every function of its body;
- the imports, the `link` lines and the doc text of the module.

A file of another format version is refused when a module imports it.

```text
antic: `src/com/example/shapes.antl` was written by another version of antic
```

### How antic builds it

`antic -c` runs the front end and the lowering, and stops before the back end. What it writes is what the back end would have read: the IR of each function as lowering left it, before any optimization. The program below holds a struct whose layout differs between the targets, since `c.long` is 8 bytes on Linux and 4 on Windows.

```anti
//! name: sizes
import anti.c;

export struct Entry
{
	key: c.long,
	value: c.int,
}

export fn second(e: *Entry) -> int
{
	return e.value as int + size_of(Entry);
}
```

The IR of `second`, as the library file holds it:

```ir excerpt=sizes target=linux-x86_64 mode=release
export fn sizes.second(%0: ptr nonnull deref(size_of sizes.Entry)) -> i64 {
b0:
    %1 = ptradd inbounds %0, offset_of sizes.Entry.value
    %2 = load i32 %1 !type sizes.Entry.value
```

- `size_of sizes.Entry` and `offset_of sizes.Entry.value` are symbols and no numbers. The IR is the same for every target.
- The load reads an `i32`, the `c.int` field, at the offset the back end will give it.

The back end lays out `Entry` for its target and folds the symbols. On linux-x86_64 the field stands at 8 and the struct is 16 bytes:

```llvm excerpt=sizes target=linux-x86_64 mode=release
  %v1 = getelementptr inbounds nuw i8, ptr %p0, i64 8
  %v3 = load i32, ptr %v1, align 4
  %v5 = sext i32 %v3 to i64
  %v7 = add nsw i64 %v5, 16
```

On windows-x86_64 the same IR gives 4 and 8:

```llvm excerpt=sizes target=windows-x86_64 mode=release
  %v1 = getelementptr inbounds nuw i8, ptr %p0, i64 4
  %v3 = load i32, ptr %v1, align 4
  %v5 = sext i32 %v3 to i64
  %v7 = add nsw i64 %v5, 8
```

A dev build compiles the object of a module from its library file, for one target. A release build reads the IR of every library file the program reaches and compiles the whole program, as [chapter 2]({{% relref "02-how-antic-works" %}}) describes. Both lay out every type once per target, in the back end.

The file starts with the magic `ANTL` and the version as a 32-bit number. The length of the file and a checksum of its bytes follow, 64 bits each, so antic refuses a damaged file before it reads on. The package header, the module path, the imports, the frameworks and the doc text of the module come next. Then come the table of types, the items, the trees of the generics and the IR. Its bytes depend on the source and the options alone, so every host writes the same file.

Where it lives: `antl_write` of `src/antic/antl_write.c` writes the file, `src/antic/antl_read.c` and `src/antic/antl_read_ir.c` read it, and `src/antic/antl_tree.c` holds the trees of the generics. `src/antic/layout.c` lays out the types for a target.

### What it costs

| Cost | Count |
|---|---|
| Files per module | one for all six targets |
| Work of an import at compile time | one read of the file and of each file it imports. The checker reads the interface, and a release build adds the IR of every function to the program |
| A generic of the file | its checked tree, compiled again in each module that makes a copy |
| A dev object | compiled from the library file, and cached by its digest, as "anti build and its cache" below describes |
| Cost at run time | none. A program holds no library file |

A library file is the form in which Anti code reaches other Anti code. A project imports it, a repository serves it and a release build compiles from it. A library for C of [chapter 17]({{% relref "17-c-interop" %}}) is the form for C, compiled for one target. `--strip-docs` suits a file that ships to users who read the pages elsewhere. The pages that `anti doc` writes from such a file lose their text.

### Pitfalls

For a Java programmer:

- A library file is no bytecode that runs. It is compiled to machine code by the build of the program that imports it, for that program's target.
- Two versions of one module in one program do not exist. The resolver of "Dependencies and the lock file" picks one.

For a C programmer:

- No header is written by hand and none is compiled again. The interface comes from the source, and an import reads it in one pass.
- One file serves every target, so a `c.long` field has its offset per target in the back end, never in the file.

For a C++ programmer:

- A generic ships as its checked tree, as a template ships in a header, and each module compiles the copies it uses. No module takes a copy from the file of another.
- A file of another format version is refused. A compiler of another version cannot read it, and its source must be compiled again.

## anti.toml

### In short

The manifest says what a project is: its name, its version, its licence and the packages it uses. `anti` needs one to know that a directory is a project. A small one is enough for a long time, since every directory and target has a default.

```toml
[package]
name = "com.example.scores"
version = "1.0.0"
license = "MIT"
```

The name is also the path of the main module, so this project has its program in `src/com/example/scores.anti`. Start the name with something you own, such as your domain backwards.

Change the version when you deliver. Add `[dependencies]` when you use a package, and `[targets]` when you always build for more than one system.

Cost: each command reads the file once at its start. The name, the version, the licence and the attribution line go into the notice that the program carries, and nothing else does.

### The tables

The manifest is the file `anti.toml` in the root of a project. It is TOML: tables, strings, integers, booleans, arrays and inline tables. `anti new com.example.hello` writes the smallest one.

```toml
[package]
name = "com.example.hello"
version = "0.1.0"
```

The tool reads these tables.

| Table | Key | Value |
|---|---|---|
| `[package]` | `name` | the package name, a module path. It is the root of every module of the package |
| | `version` | the version, `major.minor.patch` |
| | `antic` | the lowest compiler version the project builds with |
| | `license` | the SPDX identifier of the licence |
| | `license_text` | the file that holds the licence text |
| | `attribution` | one line the notice of a program carries |
| `[layout]` | `src`, `test`, `build`, `dist` | the directories of the sources, of further sources that `anti fmt` and `anti check` read, of the build and of what a user runs. These names are the defaults |
| `[targets]` | `default` | the targets of `anti build` without `--target`. The host by default |
| | `all` | the targets of `anti build --target all`. All six by default |
| `[repositories]` | an alias | the URL prefix of a repository |
| `[dependencies]` | a package name, quoted | an inline table with `version`, `repo` or `path` |
| `[c]` | `sources` | the `.c` files of the project |
| | `compiler` | the C compiler that compiles them, a path or a name on the `PATH` |
| | `flags` | the flags it gets, one string each |
| | `objects` | compiled objects and archives that the link takes |
| `[c.<target>]` | `compiler`, `flags`, `objects` | the same for one target, each in place of that of `[c]` |

"C code of your own project" in [chapter 17]({{% relref "17-c-interop" %}}#c-code-of-your-own-project) shows a project with `[c]`.

A source file is one module. Its module path is its path under `src/` with dots for the slashes, so `src/com/example/hello.anti` is `com.example.hello`. The module with `fn main` is the program, and a project without one is a library project.

The manifest below is that of the library of this chapter.

```toml
[package]
name = "com.example.units"
version = "1.2.0"
license = "MIT"
```

Its one module is `src/com/example/units.anti`.

```anti
//! name: units
//! Conversions between metres and feet.

/// The feet in one metre.
pub const FEET_PER_METRE: f64 = 3.28084;

/// The length `metres` in feet.
///
/// ```anti
/// let f = units.feet(2.0);
/// ```
pub fn feet(metres: f64) -> f64
{
	return metres * FEET_PER_METRE;
}

/// The length `feet` in metres.
pub fn metres(feet: f64) -> f64
{
	return feet / FEET_PER_METRE;
}
```

`anti build` refuses a manifest it cannot follow, with one line.

| Manifest | Message |
|---|---|
| `antic = "9.0"` | `anti: ./anti.toml asks for antic 9.0 and this one is 0.2.0` |
| `default = ["amiga-68k"]` | `anti: anti.toml: [targets] names amiga-68k, which is no target of Anti` |
| `src = "source"`, with no such directory | `anti: ./source holds no .anti file, so this project has no module` |
| `"com.example.Units" = { path = "../units" }` | `anti: ./anti.toml: the dependency com.example.Units is no package name` |
| a path that holds a control byte | `anti: ./anti.toml: the path <path> of the dependency com.example.units holds a control byte`, with the path as written |
| `sources` in `[c]` without a `compiler` | ``anti: ./anti.toml: the sources of [c] need a `compiler`, as compiler = "clang"`` |
| `flag = ["-O2"]` in `[c]` | `anti: ./anti.toml: [c] has no flag key` |

A library project without the module whose path is the package name builds, with a warning: `anti: ./anti.toml: warning: the library project com.example.app has no module com.example.app`.

A key the tool does not know is not reported. `colour = "red"` under `[package]` builds as if it were not there. The table `[c]` is the exception, since a flag that never reaches the compiler would go unseen.

Where it lives: `src/anti/manifest.c` reads the manifest with the TOML parser of `src/anti/toml.c`.

## Dependencies and the lock file

### In short

A dependency is a package that your project uses. You name it in the manifest with a version, or with the directory where it stands. The tool finds it, checks it and compiles it with your program.

```toml
[repositories]
local = "file:///home/ann/repo"

[dependencies]
"com.example.units" = { version = "1.2.0", repo = "local" }
"com.example.shapes" = { path = "../shapes" }
```

A repository is a web address or a directory that serves packages. The first line takes 1.2.0 or a newer version below 2.0.0 from one. The second line takes the project beside yours, with every change you make in it.

The first build writes what it chose into `anti.lock`. Later builds take the same versions with the same bytes. Commit the file for a program, so that a colleague builds what you built. Remove it to choose again.

Use a path while you work on both projects. Use a version for a package that others maintain.

Cost: a fetch per file on the first build, and none after it while the lock file stands. When the tool has to choose again, it reads the index of a repository anew at most once per hour. The program holds the code it reaches, and its notice one line per package with its licence text.

### The forms of a dependency

A dependency is a package of library files, the form that "Library files" above describes. A project that depends on a package never sees its source.

`[dependencies]` maps a package name to an inline table of one of three shapes.

| Shape | Source |
|---|---|
| `{ version = "1.2.0", repo = "local" }` | the repository with that alias |
| `{ version = "1.2.0" }` | every repository of the manifest. One of them must hold a version that fits |
| `{ path = "../units" }` | a project on disk, which is built first, or a directory of library files |

A version constraint has three forms.

| Form | Meaning |
|---|---|
| `"1.2.0"` | 1.2.0 or newer, below 2.0.0 |
| `"=1.2.0"` | exactly 1.2.0 |
| `">=1.2.0"` | 1.2.0 or newer, with no upper bound |

### Path dependencies

The program of this chapter is `com.example.hello`. Its manifest names the library by its directory.

```toml
[package]
name = "com.example.hello"
version = "0.1.0"

[dependencies]
"com.example.units" = { path = "../units" }
```

Its source imports the module and calls it. `anti run` builds the library project first and prints `2 m is 6.56 ft`.

```sh
anti run
```

`anti build` writes `anti.lock` beside the manifest on its first run, and so do `anti check` and `anti doc`.

```toml
# Written by `anti build`. Commit it for an application.
version = 1

[[package]]
name = "com.example.units"
version = "1.2.0"
path = "../units"
modules = [
    { path = "com.example.units", sha256 = "64480d0fc1ee628f08e84917bb75af58bdb9863446e96e420d37d801707e04fe" },
]
```

The lock file names every package of the graph with its version, its source and the SHA-256 of each library file. A package whose version needs other packages names them in `needs`, as `needs = ["com.example.shapes"]`. A later build takes the locked versions and compares each digest before it compiles.

### Repositories

A repository is a URL prefix over static files, and no server code stands behind it. The URL starts with `https://` or `file://`. `http://` is taken for `127.0.0.1`, `localhost` and `[::1]` alone.

```text
<prefix>/<name>/index.toml
<prefix>/<name>/<version>/<module>.antl
```

`index.toml` lists every version of a package with the digest of each module and the dependencies of the version.

```toml
name = "com.example.units"
revision = 1

[[version]]
version = "1.2.0"
modules = [{ path = "com.example.units", sha256 = "64480d0fc1ee628f08e84917bb75af58bdb9863446e96e420d37d801707e04fe" }]
dependencies = []
```

A version with `yanked = true` keeps its entry. A lock file that names it still resolves, and a new resolution passes over it.

The program takes the library from a repository with this manifest.

```toml
[package]
name = "com.example.hello"
version = "0.1.0"

[repositories]
local = "file:///home/ann/repo"

[dependencies]
"com.example.units" = { version = "1.2.0", repo = "local" }
```

`anti build` then writes this lock file.

```toml
# Written by `anti build`. Commit it for an application.
version = 1

[[package]]
name = "com.example.units"
version = "1.2.0"
repo = "file:///home/ann/repo"
modules = [
    { path = "com.example.units", sha256 = "64480d0fc1ee628f08e84917bb75af58bdb9863446e96e420d37d801707e04fe" },
]
```

### Resolution and the cache

A build resolves in four steps.

1. It reads the manifest. When a lock file stands and every locked entry meets the manifest, it takes the lock file as it is. The dependencies of the manifest must also reach every locked package through `needs`.
2. Otherwise it reads the index of each dependency and walks the dependencies of the versions until the graph is closed. It picks the highest version that is not yanked and meets every constraint on the package, and writes `anti.lock`.
3. It fetches every library file that is not in the cache and compares its digest with the index.
4. It hands the sources of the project and every library file of the graph to the compiler.

Fetched files go to the cache of the user, which [chapter 1]({{% relref "01-getting-started" %}}) places: `~/.cache/anti` on macOS and Linux unless `XDG_CACHE_HOME` names another, and `%LOCALAPPDATA%\anti\cache` on Windows. After the build above it holds three files of the package, and `archive-digests.txt` with the digests of the archives that a link reads.

```text
index/<sha256 of the prefix>/com.example.units/index.toml
index/<sha256 of the prefix>/com.example.units/index.toml.checked
pkg/com.example.units/1.2.0/com.example.units.antl
```

The file `index.toml.checked` is the stamp of the last check. The tool reads an index from its repository again at most once per hour. A library file in the cache is never fetched again. An `https://` fetch runs the `curl` of the system. A redirect of the server is followed when it leads to `https://`, or to `http://` of the machine itself, and refused otherwise.

`anti build --offline` contacts no repository and fails when a file it needs is not in the cache.

| Situation | Message |
|---|---|
| `--offline`, a lock file and an empty cache | `anti: --offline and no cached com.example.units of com.example.units 1.2.0` |
| `--offline`, no lock file and an empty cache | `anti: --offline and no cached index of com.example.units from file:///home/ann/repo` |
| the fetched file differs from the index | `anti: com.example.units of com.example.units 1.2.0 has the digest 6108... and the index names 6448...` |
| `version = "2.0.0"`, and the repository has 1.2.0 | `anti: file:///home/ann/repo has no version of com.example.units that satisfies every constraint on it` |
| no `repo`, and no repository of the manifest has the package | `anti: no repository of the manifest has a version of com.example.units that satisfies every constraint on it` |
| `path = "../nowhere"` | `anti: ./../nowhere holds no library file of the package com.example.units` |
| `version = "=2.0.0"` beside a path that holds 1.2.0 | `anti: ./../../units/dist/macos-arm64/dev holds com.example.units 1.2.0, which no constraint on the package takes` |
| no `repo`, the first repository holds 1.1.0 alone and the second 1.2.0 | the second answers. A file missing there is named: `anti: file:///home/ann/second/com.example.units/1.2.0/com.example.units.antl: the repository holds no such file` |
| no `repo`, and two repositories hold a version that fits | `anti: file:///home/ann/repo and file:///home/ann/second both hold com.example.units, so the dependency names which one` |
| `local = "file:///C:/repo"` on macOS or Linux | `anti: file:///C:/repo/com.example.units/index.toml: a file:// URL names C:/repo/com.example.units/index.toml, which is a path of another system` |
| two path dependencies that name each other | `anti: the path dependencies form a cycle: com.example.app -> com.example.one -> com.example.app` |
| an `anti.lock` that is no TOML | `anti: ./anti.lock is no TOML that anti reads` |
| an `anti.lock` whose entries no longer answer the manifest | `anti: ./anti.lock no longer answers the manifest, so the build writes it again`, and the build goes on |

The two digests of the third row are shortened here. The tool prints all 64 digits of each. A cycle of path dependencies is refused at any depth, and the message names the two packages that close it.

Where it lives: `src/anti/deps.c` resolves the graph and writes the lock file, and `src/anti/repo.c` fetches into the cache.

## anti build and its cache

### In short

`anti build` turns a project into a program, and `anti run` starts it as well. Both remember what they compiled. The next build compiles only what changed, so building often is cheap.

```sh
anti run
anti build --release
./dist/macos-arm64/release/hello
```

`anti run` is for writing a program. It adds the memory checks, which report a block that the program loses or uses after its end. `anti build --release` makes the file that you deliver, and the program stands in `dist/`.

Never edit a file in `build/`. You may remove the directory at any time, and the next build writes it again.

Cost: a build with no change compiles and links nothing. A change of one module compiles that module and the modules that reach it through their imports. The module with `main` is compiled as well, and the program is linked once. A release build always compiles the whole program.

### Commands and options

`anti build` reads `anti.toml` of the current directory, resolves, fetches and compiles. It prints nothing when it succeeds. `anti run` does the same for the host, with the memory checks on in dev mode, and runs the program. The arguments after `--` go to the program as they stand, so `anti run -- --release notes.txt` runs a dev build whose `main` gets `--release` and `notes.txt` in `args`.

Under the memory checks the standard error of the program is a pipe, which `anti run` reads to name the frames of a report. A program that asks whether its standard error is a terminal gets no. `anti run --no-memory-checks` gives it the terminal. The standard input and the standard output are those of `anti run` in both.

| Option | Effect |
|---|---|
| `--release` | release mode. Dev mode is the default of the tool |
| `--target <t>`, `--target all` | build for that target, or for the list `all` of the manifest |
| `--cpu <level>` | the processor level, which [chapter 20]({{% relref "20-targets" %}}) lists |
| `--offline` | contact no repository |
| `--lib static`, `--lib shared` | write a library for C with its header, as [chapter 17]({{% relref "17-c-interop" %}}) describes |
| `--memory-checks` | build with the memory checks of [chapter 12]({{% relref "12-memory" %}}), which a dev build of `anti run` has without the option |
| `--no-memory-checks` | `anti run` and `anti test`: build without the memory checks |
| `--strip-docs` | leave the doc text out of the library files |
| `--lto full`, `--lto none` | the link time optimization of a release build |
| `--runtime <dir>` | the package to build with |
| `--llvm-ar <path>` | the llvm-ar that writes a static library, in place of the one of the package |

A wrong use of a command ends before anything builds, with one line and the exit status 2. An unknown option prints the usage in place of the line. A target or a processor level that does not exist ends with 1, as the first row does.

| Command line | Message |
|---|---|
| `anti build --target all --cpu v1` | `anti: v1 is no processor level of linux-arm64`, after a check of every target and before a build of any |
| `anti build --release --memory-checks` | `anti: a release build has no memory checks`, and the same for `anti run` and `anti test` |
| `anti run --memory-checks --no-memory-checks` | `anti: --memory-checks and --no-memory-checks exclude each other`, and the same for `anti test` |
| `anti run --target linux-x86_64` | `anti: run builds a program for this machine, so it takes no --target`, and the same for `--lib`, `--strip-docs` and `--llvm-ar` |
| `anti run` in a library project | ``anti: com.example.one is a library project, which has no `main` to run`` |

A build that finds a file where a directory belongs names it and ends with 1: `anti: ./dist is a file where a directory belongs`.

### A dev build

Dev mode compiles one module at a time. A dev build of `com.example.hello` writes these files.

```text
build/macos-arm64/dev/lib/com/example/hello.antl
build/macos-arm64/dev/lib/com/example/hello.antl.key
build/macos-arm64/dev/obj/anti/io.o
build/macos-arm64/dev/obj/anti/io.o.key
build/macos-arm64/dev/obj/com/example/units.o
build/macos-arm64/dev/obj/com/example/units.o.key
build/macos-arm64/dev/hello.o
build/macos-arm64/dev/hello
build/macos-arm64/dev/hello.key
build/macos-arm64/dev/hello.links
dist/macos-arm64/dev/hello
dist/macos-arm64/dev/NOTICE.txt
```

The build writes a library file per module of the project, and an object per module the program reaches. That covers the modules of the project, of the dependencies and of the standard library below them. The list leaves out the objects of the modules that `anti.io` imports. `hello.links` records which native libraries the link took, which the notice names. `anti run` and `anti test` have the memory checks, so their objects and programs stand in `build/macos-arm64/dev-memory-checks/`. The module with `main` is compiled from its source and linked in the same call.

Both kinds of dev build copy their program to the same path, `dist/macos-arm64/dev/hello`. After `anti run` that file has the memory checks, and after `anti build` it has none.

Every cached output has a key file beside it. Its first line names the input and the flags.

```text
64480d0fc1ee628f08e84917bb75af58bdb9863446e96e420d37d801707e04fe 0.2.0 macos-arm64 armv8.5 g
```

| Part | Contents |
|---|---|
| The digest | the SHA-256 of the input: the source for a library file, the library file for an object |
| `0.2.0` | the version of antic |
| `macos-arm64`, `armv8.5` | the target and the processor level |
| `g` or `no-g` | whether the output carries the lines of `-g`. A dev object does, a library file does not |
| `strict`, `memory-checks` | present when warnings are errors, and when the object carries the memory checks |

The lines after it hold what else reaches the output. They name the package with its version and its licence, with the digest of the licence file. The dependencies, the attribution lines and `strip-docs` follow. The next lines hold the digest of every library file the input reaches through its imports, and of every library file of the dependencies. A module whose import changed its interface is checked again, and its object follows a struct of the import that grew.

The key of a library file or an object ends with the line `output <SHA-256>`, the digest of that file itself. The key of a program holds such a line for each file of its link. Two builds may run at once over two versions of a source, and the older file could end up under the newer key. The digest shows it, and the next build writes the file again.

The object of a C source stands in `obj/c-files/`, as `soften-<16 digits>.o`, with its dep file and its key. The digits come from the path of the source, so two files `util.c` in two directories do not meet. The key names the source, the compiler, the flags, the value of `MACOSX_DEPLOYMENT_TARGET` for a macOS target and every header the compiler read, with their digests. A new header that an include would take before the old one changes the key as well.

A build compiles an output again when it is missing or its key differs from the one the build would write. It removes the key before the compile and writes it after, so a build that stops halfway leaves no key to trust.

Before it writes the key it looks at every input again. An edit while the build runs ends it with 1 and a message such as ``anti: `src/com/example/hello.anti` changed while the build read it, build again``. The next build compiles the module again.

The key of an object is over the library file and not over the source. A comment added at the end of a line writes the library file again with the same bytes, and the object stays. A comment on a line of its own moves the lines below it. The library file holds those positions for the checks, so its bytes and the object change.

After a change of `hello.anti` alone the build compiles that module and links again. After no change it compiles and links nothing, and copies the program to `dist/`.

### A release build

`anti build --release` compiles the whole program in one call of the compiler, as [chapter 2]({{% relref "02-how-antic-works" %}}) describes, and caches no object.

```text
build/macos-arm64/release/lib/com/example/hello.antl
build/macos-arm64/release/hello.o
build/macos-arm64/release/hello
build/macos-arm64/release/hello.key
build/macos-arm64/release/hello.links
build/macos-arm64/release/hello.debug
build/macos-arm64/release/hello.map
dist/macos-arm64/release/hello
dist/macos-arm64/release/hello-symbols.zip
dist/macos-arm64/release/NOTICE.txt
```

The program of `dist/` carries no debug information, so it names no file and no line. On macOS and Linux it keeps the table of its function names. `hello-symbols.zip` holds `hello.debug`, the same link with its debug sections kept, and `hello.map`, the map of the functions of the program. On macOS it also holds `hello.dwarf`, and on Windows `hello.pdb`, the tables of the lines. "anti symbols" below reads these files. On macOS the build also keeps `hello.debug.dSYM` and the object of the LTO link in `hello.lto/`.

The symbol table of a dev program for macOS names each of its objects by the absolute path of the file. The release program holds no such path.

### Targets and libraries

`--target <t>` writes `build/<t>/` and `dist/<t>/` beside those of the host, and the cache of each target is its own. A manifest with `default = ["macos-arm64", "linux-x86_64"]` makes a plain `anti build` write both.

```text
dist/linux-x86_64/dev/NOTICE.txt
dist/linux-x86_64/dev/hello
dist/macos-arm64/dev/NOTICE.txt
dist/macos-arm64/dev/hello
```

A library project has no `main`. Its build writes the library file of each module into `dist/`, which is what a path dependency and a repository take.

```text
build/macos-arm64/dev/lib/com/example/units.antl
build/macos-arm64/dev/lib/com/example/units.antl.key
dist/macos-arm64/dev/com/example/units.antl
```

A library file holds no machine code. One file serves all six targets, and the build of the program that uses it writes the object.

### What it costs

The counts are for the project `com.example.hello` with its path dependency `com.example.units`, on macos-arm64. The program reaches four modules of the standard library: `anti.io`, `anti.lang`, `anti.os` and `anti.text`. Each run of a tool is a process that `anti` starts. The front end and the passes of antic run inside `anti` itself.

| Build | Runs of the LLVM tools |
|---|---|
| The first dev build | `llc` once per module, 6 in all, and `lld` once |
| A dev build with no change | none |
| After a change of `hello.anti` | `llc` once and `lld` once |
| After a change of the public interface or the code of `units.anti` | `llc` 6 times and `lld` once, since the key of every object names the library files of the dependencies |
| The first `anti run` after `anti build` | the same as a first build, since the objects with memory checks stand in a directory of their own |
| A release build | `opt` once and `lld` once, with the LTO inside `lld`. `dsymutil` and `llvm-strip` once each for the symbols archive |
| A release build with no change | none |

A project with C code also starts its C compiler, once for each source that changed or whose header changed. A build with no change starts it not at all.

In a project of more modules, a module is compiled again when a library file that it reaches through its imports changed. An ordinary comment that moves no line leaves that file as it was, so nothing else follows.

| Cost | Count |
|---|---|
| Order of work | one module after the other |
| Directories | one per target and mode, and one more for the memory checks. Each holds its own objects of the standard library |
| Reading | every build reads each source and library file and computes its SHA-256, also when it compiles nothing. The digest of an archive of the package stays in the cache of the user |
| The program | nothing of the tool, the manifest or the keys, apart from the notice |

A dev build is the one for the day, since it compiles the least. `--lto none` leaves the runtime out of the optimization of a release build and links objects. `--target all` costs one whole build per target.

Where it lives: `src/anti/build.c` holds `anti build` and `anti run`, and `src/anti/project.c` holds `anti new`. `cache_key` of `src/anti/cache.c` makes the key. `src/anti/ccode.c` compiles the C code of a project. `src/anti/units.c` collects the modules and the link facts of a program.

## anti check

### In short

`anti check` answers one question: is this project fit to share? It runs the compiler up to the point where every mistake is known, and treats each warning as an error. Then it looks at the form of the sources. It writes no program.

```sh
anti check --targets all
```

```text
anti check: front end: 1 file, 6 targets, 0 warnings
anti check: formatting: 1 file
```

`--targets all` checks for the five other systems as well. It finds a line that is right on your machine and wrong on another. Run it before you commit. Run `anti test` for what the program does, since `anti check` starts nothing.

Cost: one pass of the front end per file and per target, on every run. No LLVM tool starts, so no machine code is made.

### Classes and options

`anti check` runs two classes of checks over the sources of a project and writes no program. It prints one line per class.

```sh
anti check
```

```text
anti check: front end: 1 file, 1 target, 0 warnings
anti check: formatting: 1 file
```

| Class | What it does |
|---|---|
| Front end | the lexer, the parser and the checker on every source, with every warning as an error |
| Formatting | compares each file with what `anti fmt` writes |

The classes run in this order. The first class that fails ends the run, and the exit status is 1. The run first builds the path dependencies of the project and fetches what a repository dependency lacks.

| Option | Effect |
|---|---|
| `--targets all` | run the front end once per target. The first line then reads `1 file, 6 targets` |
| `<file.anti>...` | check those files. A module of the project that one of them imports is compiled and not checked. Without a file, every source under the directories of `[layout]` |
| `--work <dir>` | the directory of the library files it writes, which the imports of the modules read. `check` in the build directory of `[layout]` without it, `build/check` in the example |

A run over a file that is not in the canonical form prints:

```text
src/com/example/units.anti:22:1: error: the line is not the one `anti fmt` writes
anti check: front end: 1 file, 1 target, 0 warnings
anti check: formatting: 1 file, 1 finding
```

An error of the front end ends the run at the first class. Here a function divides an `f64` by a `str`.

```text
src/com/example/units.anti:41:9: error: the operands of `/` have the types `f64` and `str`
anti check: front end: 1 file, 1 target, 0 warnings, 1 failed
```

### What it costs

| Cost | Count |
|---|---|
| The front end | once per file, and once more per file for each other target with `--targets all`. No run takes a result from an earlier one |
| The form | each file is read and formatted in memory once |
| Files written | one library file per module, below `build/check`. With a dependency also `anti.lock` and the build of a path dependency |
| Processes | none, apart from the fetch of a dependency |

A dev build runs the same front end and prints a warning without failing, and a release build refuses one. `anti check` finds the errors, the warnings and the form in one run, without a link.

Where it lives: `src/anti/check.c`. The front end is `antic --front-end --warnings-as-errors`, called through the driver.

## anti fmt

### In short

`anti fmt` gives every source of a project the same form, so nobody has to discuss where a brace goes. That form is called the canonical form. Write as you like and run it before you commit.

```sh
anti fmt
```

It prints the path of each file it changed, and nothing when all were in form. It moves blanks, line breaks and the names in an import list, and drops parentheses around a condition. What the program does stays the same.

Cost: one pass over each file. It compiles nothing and rewrites only the files that differ. Those files get a new digest, so the next build reads them again.

### The canonical form

`anti fmt` writes every source in the canonical form. It prints the path of each file it changed. `anti fmt --check` writes nothing, prints the files that differ and exits with 1 when one does.

The form has these rules:

- one tab per level of nesting
- the brace of an item body on a line of its own
- the brace of a statement block on the line of its statement
- no parentheses around a whole condition
- one statement per line
- a doc comment wrapped at 80 columns
- the names of a direct import in sorted order

A body that the author wrote on one line stays on it, with all its statements. So `fn sum() -> int { let a = 1; return a + 2; }` is in form. The line breaks of the author stand where no rule moves them. A source before `anti fmt`:

```anti
import anti.text.{equal, Builder};
import anti.io;

/// Whether `n` is small. The doc comment of this function is longer than eighty columns, so the formatter wraps it.
fn small(n: int) -> bool {
    if (n < 10) { return true; }
    let a = 1; let b = 2;
    return (a + b) > n;
}
```

The same source after it:

```anti
import anti.text.{Builder, equal};
import anti.io;

/// Whether `n` is small. The doc comment of this function is longer than eighty
/// columns, so the formatter wraps it.
fn small(n: int) -> bool
{
	if n < 10 { return true; }
	let a = 1;
	let b = 2;
	return (a + b) > n;
}
```

The formatter sorted the two names of the import list and left the order of the two import lines. It dropped the parentheses around the condition of `if` and kept those around `a + b`, which are no whole condition. The block `{ return true; }` stays on its line, since the author wrote it there.

`anti fmt` works on the tokens of a file and not on its syntax tree. It uses the lexer of the compiler, so it formats a file that does not parse. An ordinary comment stays where it stands between two tokens.

A second run changes nothing. `anti fmt` then prints no path, and `anti fmt --check` exits with 0.

### What it costs

| Cost | Count |
|---|---|
| Work | the lexer over each file, and one pass that writes the new text in memory |
| Files written | the ones whose form differs, each in place. `--check` writes none |
| Processes, library files | none |
| The program | the same instructions. A line that moves changes the line numbers of a trace and of the debug information |

`anti fmt --check` is for a script that must not change a source. `anti check` holds the same test beside the front end.

Where it lives: `src/anti/fmt.c`.

## anti doc

### In short

`anti doc` turns your doc comments into pages, so users of a package can read what it offers without its source. You write `///` above an item, and the tool adds the signature.

```anti
//! name: celsius
/// The temperature `c` in degrees Fahrenheit.
///
/// Water boils at `fahrenheit(100.0)`, which is 212.
pub fn fahrenheit(c: f64) -> f64
{
	return c * 9.0 / 5.0 + 32.0;
}
```

The page then has a heading `fahrenheit`, the signature and the two paragraphs. Only `pub` items get a place on it. Say what a caller must know, such as units, limits and what happens on a failure. The types stand in the signature already.

Cost: none in a program. Each run compiles every module of the project up to its library file, and starts no LLVM tool.

### Pages and options

`anti doc` writes one page per module and an index of them, from the doc comments. A `//!` comment at the top of a file documents the module, and a `///` comment documents the item that follows it.

```sh
anti doc -o docs
```

```text
doc: 1 module into docs
```

The command writes `docs/index.html` and `docs/com.example.units.html`. The page of the module:

```html
<!DOCTYPE html>
<meta charset="utf-8">
<title>com.example.units</title>
<main class="doc">
<h1>com.example.units</h1>
<p>Conversions between metres and feet.</p>
<section class="item" id="FEET_PER_METRE">
<h2>FEET_PER_METRE</h2>
<pre class="signature">pub const FEET_PER_METRE: f64 = 3.28084</pre>
<p>The feet in one metre.</p>
</section>
<section class="item" id="feet">
<h2>feet</h2>
<pre class="signature">pub fn feet(metres: f64) -&gt; f64</pre>
<p>The length <a href="#metres"><code>metres</code></a> in feet.</p>
<pre class="code">let f = units.feet(2.0);
</pre>
</section>
<section class="item" id="metres">
<h2>metres</h2>
<pre class="signature">pub fn metres(feet: f64) -&gt; f64</pre>
<p>The length <a href="#feet"><code>feet</code></a> in metres.</p>
</section>
</main>
```

The page is plain HTML with seven class names and no styling: `doc`, `index`, `item`, `signature`, `code`, `fields` and `members`. A site gives them a style of its own.

Three facts of the page follow from how the tool reads a module.

- A signature is written from the checked interface, with each type as the source spells it.
- A code span that names an item of the module becomes a link to it. The parameter `metres` of `feet` links to the function `metres`, since the tool matches the name alone.
- An `anti` block of a doc comment becomes a `pre` of class `code`.

| Option | Effect |
|---|---|
| `-o <dir>` | the directory of the pages, `doc` in the build directory of `[layout]` without it |
| `--markdown` | write Markdown, with each signature and each example as an `anti` block |
| `<file.anti>`, `<file.antl>` | document those modules alone. Without one, the modules of the project |

The pages come from the library files, which carry the public interface. `anti doc` compiles a source to its library file first, with the dependencies that `anti check` takes, so `anti doc units.antl` writes the same bytes as `anti doc` over the source, and a package without source has its documentation.

`anti build --strip-docs` leaves the doc text out of the library files, and a page from such a file holds the signatures alone.

A fence of a doc comment that nothing closes gives a warning, and the page is written:

```text
anti: one.anti: warning: the doc comment of `one` holds a fence that nothing closes
```

The Markdown page closes the open code block at the end of the comment, so the rest of the page stays text.

### What it costs

| Cost | Count |
|---|---|
| Work | the front end and the lowering once per source, on every run. A page of an `.antl` needs none |
| Files written | one page per module and the index. The library files stand below `build/doc-work` |
| Processes | none, apart from the fetch of a dependency |
| The library file | the text of every doc comment, which `--strip-docs` leaves out |
| The program | nothing |

Where it lives: `src/anti/doc.c`, and `src/antic/docpage.c` for the page of one module.

## anti license

### In short

A program that you deliver holds code of others, such as the runtime and the C library of a Linux program. Their licences ask you to say so. `anti` collects those texts for you: every build writes them to `NOTICE.txt` beside the program and into the program itself.

```sh
anti license --from dist/macos-arm64/dev/hello
```

The notice is that list of packages and licence texts. The command prints it from any program of Anti, also from one whose source you do not have. Give `NOTICE.txt` along with the program. Fill in `license` and `license_text` of your own [manifest](#antitoml), so that the notice of your users names you.

Cost: the bytes of the texts in the program, 788 for a small program on macOS. A Linux program names musl and mimalloc too, which makes it about 8 KB. The build id of a stack trace stands in the notice as well.

### Forms and output

`anti license` prints licence notices. A notice is one line per package, with its version and its licence, and then each licence text once.

| Form | What it prints |
|---|---|
| `anti license` | the licence of antic and anti and of every component of the package |
| `anti license --project` | the packages the project links, from `anti.lock` and the bundled modules it imports. It builds the project first |
| `anti license --project --notice` | writes that notice as `NOTICE.txt` in `dist/` and prints nothing |
| `anti license --from <binary>` | the notice a program or a shared library of Anti carries inside it |
| `anti license --from-archive <library>` | the licence fields of the package header in a static library of `--lib static` |

The first lines of the plain form:

```text
package antic 0.2.0 MIT
package anti 0.2.0 MIT
package anti.rt 0.2.0 0BSD
package apsl - APSL-2.0
package compiler-rt - Apache-2.0 WITH LLVM-exception
package glibc 2.35-0ubuntu3 LGPL-2.1-or-later
```

`anti license --project` in `com.example.hello` prints these lines first.

```text
package anti.rt 0.2.0 0BSD
package com.example.units 1.2.0 MIT
package anti 0.2.0 0BSD
package com.example.hello 0.1.0 
text for anti.rt anti
```

The text of the BSD Zero Clause License follows. `com.example.units` names MIT in its manifest and no `license_text`, so the notice holds its line and no text for it. `com.example.hello` names no licence, and its line ends after the version.

`anti build` writes the same notice as `NOTICE.txt` beside every program and every shared library. The program carries it as well, in the data `anti_licenses`, and `anti license --from dist/macos-arm64/dev/hello` prints the same lines from the binary alone.

```sh
anti license --from-archive libgeometry.a
```

```text
package geometry 0.0.0 
```

The archive is the library of [chapter 17]({{% relref "17-c-interop" %}}), built by antic without a package version, so its header names `0.0.0` and no licence.

### What it costs

| Cost | Count |
|---|---|
| The program | one line per package and each licence text once, in the read-only data |
| `--project` | a build of the project first, which is none when nothing changed |
| `--from`, `--from-archive` | one read of the file. Nothing is compiled or started |

No option leaves the notice out of a program.

Where it lives: `src/anti/licensing.c`, and `src/antic/notice.c` for the notice a build writes into a program.

## anti symbols

### In short

A program that fails at a user's machine can print a stack trace. A release program holds no file names and no lines, so the trace is a list of numbers. `anti build --release` puts what is missing in `hello-symbols.zip`, and `anti symbols` joins the two on your own machine.

```sh
anti symbols resolve trace.txt --symbols hello-symbols.zip
```

Keep the archive of every version that you deliver, and never deliver it. A trace of one build cannot be read with the archive of another. Each build has an id, and the tool compares them.

Cost: none in the program, which is why the lines stand in a file of their own. The archive of `hello` takes about 80 KB on macos-arm64.

### Forms and output

A release program carries no debug information, and the raw trace it prints is a list of addresses. `anti symbols` keeps the symbols archives of a deployment together and turns such a trace into names and lines. It has three forms.

| Form | What it does |
|---|---|
| `anti symbols inventory <dir> [--from <dir>] [--out <symbols.zip>]` | finds the binaries of a deployment and folds their archives into one |
| `anti symbols check <dir> [--symbols <symbols.zip>]...` | reports per binary whether its symbols are present, stale or missing |
| `anti symbols resolve <trace.txt> --symbols <symbols.zip>...` | prints a raw trace with the function and the line of each frame |

The first two commands find the programs in the directory `<dir>`. Every binary is known by its build id, the 64 hex digits its notice carries. An archive belongs to a binary when the two ids are equal.

The deployment of the example is one directory with two files: the program `tracer` and its archive `tracer-symbols.zip`.

```sh
anti symbols inventory . --out all.zip
```

```text
present ./tracer 34718ddb81a9babf1fb834873afead4b69879caa4366f7e16ed8458b99a382ed
wrote all.zip with 1 of 1 modules
```

`all.zip` holds the symbols of every binary under a directory named after its build id, and an index.

```toml
# The symbols archives of one deployment, by build id. Each entry stands
# under a directory named after its id.

[[module]]
module = 'tracer'
id = '34718ddb81a9babf1fb834873afead4b69879caa4366f7e16ed8458b99a382ed'
version = '1.2.0'
source = './tracer-symbols.zip'
```

`anti symbols check` prints the same `present` line and exits with 0. With the archive moved away it prints `missing` and exits with 1. `--symbols all.zip` gives it the inventory to read, and the binary is `present` again.

```text
missing ./tracer 34718ddb81a9babf1fb834873afead4b69879caa4366f7e16ed8458b99a382ed
```

The program prints the raw trace of `StackTrace.text()`. A `module` line names a binary with its build id and the address it was loaded at. A frame is an address, and the number of its module with the offset into it.

```text
module 0 34718ddb81a9babf1fb834873afead4b69879caa4366f7e16ed8458b99a382ed 0x000000010428c000 /home/ann/deploy/tracer
module 1 - 0x000000018a9d8000 /usr/lib/dyld
0x000000010428c714 0+0x714
0x0000000104291ee4 0+0x5ee4
0x000000018a9f84e4 1+0x204e4
```

```sh
anti symbols resolve trace.txt --symbols all.zip
```

```text
module 0 34718ddb81a9babf1fb834873afead4b69879caa4366f7e16ed8458b99a382ed 0x000000010428c000 /home/ann/deploy/tracer
module 1 - 0x000000018a9d8000 /usr/lib/dyld
0x000000010428c714 0+0x714 com.example.tracer.main com/example/tracer.anti:11
0x0000000104291ee4 0+0x5ee4 main
0x000000018a9f84e4 1+0x204e4
```

The first frame gains its function and its line from the debug link of the archive. The source calls `capture` in `inner`, three calls below `main`. The release build inlined those calls, so the frame is that of `main`, and the line is the one of the call of `capture`. The second frame is the `main` of the C runtime, which the map of the program names and no line covers. The third lies in `dyld`, whose build id no archive holds, and stays raw.

The trace is resolved by its offsets, so it may come from another machine and another run. The address a module was loaded at does not enter.

A shared library has no symbols archive written by `anti build`. `resolve` leaves a frame of a Windows program raw, since it reads no PDB.

### What it costs

| Cost | Count |
|---|---|
| The release build | the debug information of the one link, which `llvm-strip` then takes out of the program. On macOS `dsymutil` collects it first |
| The program | no byte for the archive. A stack trace prints the build id from the notice |
| `inventory`, `check` | the files of the directory are read to find the programs and their ids, and then their archives |
| `resolve` | one read of the trace and of each archive. Nothing is started |

A dev build needs no archive, since it carries its lines and `anti run` prints them in a report of the memory checks.

Where it lives: `src/anti/syms.c`, with `src/anti/symmap.c` for the map and `src/anti/zip.c` for the archives.
