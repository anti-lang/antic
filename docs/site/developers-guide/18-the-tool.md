---
title: "The tool"
description: "How to split a program into modules, and how to build, check, format, document and deliver a project with the tool anti."
summary: "How modules, imports and library files work, and how you use the tool `anti` for a project: the manifest `anti.toml`, packages of others and the lock file, `anti build` and its cache, `anti check`, `anti fmt`, `anti doc`, `anti license` and `anti symbols`."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 180
tags: [compilers, programming-languages]
keywords: [modules, imports, visibility, library files, build tool, manifest, lock file, dependency resolution, build cache, formatter, documentation generator, licence notice, symbols]
---

When a program grows, you split it into more than one file, and you use code that others have written. You also have to build the program, check it and deliver it to its users. This chapter describes how to do all of this.

The first three sections are about the language. They explain what a module is, what one module can see of another, and what file the compiler makes of a module. The other sections are about `anti`, the tool that you use to work on a project.

Each section starts with a part called "In short". It says what the feature is for, shows an example and tells you the cost. Read those parts first. The other parts contain all the rules, options and messages.

| You want to | Read this section |
|---|---|
| use code from another file, or choose names for your own files | [Modules and imports](#modules-and-imports) |
| hide a function or a field from other files | [Visibility across modules](#visibility-across-modules) |
| know what a compiled module is | [Library files](#library-files) |
| set the name, the version and the directories of your package | [anti.toml](#antitoml) |
| use a package that somebody else wrote | [Dependencies and the lock file](#dependencies-and-the-lock-file) |
| build and run a project, and know what is compiled again | [anti build and its cache](#anti-build-and-its-cache) |
| check a project before you share it | [anti check](#anti-check) |
| give all source files the same layout | [anti fmt](#anti-fmt) |
| make documentation from your comments | [anti doc](#anti-doc) |
| list the licences of the code in a program | [anti license](#anti-license) |
| read a stack trace from a program that a user runs | [anti symbols](#anti-symbols) |

Three facts are true for the whole chapter:

- One source file is one module. A module uses another module through its library file, which is the compiled form of that module.
- `anti` reads the file `anti.toml` in the current directory. It is called the manifest, and it describes the project.
- `anti` contains the compiler antic. It does not start a separate `antic` process.

Three topics are in other chapters. [Chapter 1]({{% relref "01-getting-started" %}}) describes `anti new` and your first `anti build` and `anti run`. [Chapter 17]({{% relref "17-c-interop" %}}) describes `anti bind`, and [chapter 19]({{% relref "19-tests" %}}) describes `anti test`.

## Modules and imports

### In short

Every source file is a module. The name of the module follows from the place of the file on the disk. To use another module, you write `import` with its name. You then write the last part of that name before each thing you use from it, as in `io.println`.

There are two more ways to write an import. With `as` you give the module another name in your file, which is called an alias. With `{ }` after the module you import single names, which you can then use without a prefix.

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

The import names `List`, so the program uses it without a prefix. The module `anti.text` has the alias `t`, so `t.trim` is the function `trim` of `anti.text`. `anti.io` is imported in the plain form, and its function is called `io.println`. Prefer the plain form. It shows at every use where a name comes from.

Your own files work in the same way. In the project `com.example.cafe`, the file `src/com/example/prices.anti` contains a price.

```anti
//! name: prices
/// The price of `cups` cups of tea, in cents.
pub fn tea(cups: int) -> int
{
	return cups * CUP;
}

const CUP: int = 180;
```

The program in `src/com/example/cafe.anti` imports the module and calls the function.

```text
import anti.io;
import com.example.prices;

fn main() -> int
{
	io.println(f"three cups: {prices.tea(3)} cents");
	return 0;
}
```

`anti run` prints `three cups: 540 cents`. The function `tea` is marked `pub`, so the program can call it. The constant `CUP` is not, so the compiler gives an error if you write `prices.CUP` in another file.

Move a part of a file to a new file when that part has its own purpose, such as reading a file format. Two modules cannot import each other. If both need the same code, put that code in a third module.

Cost: nothing when the program runs. A release build may copy the code of a small function into its caller, which is called inlining and saves the call. A dev build never does this for a function of another module.

### Compared with Java, C and C++

In Java, a source file names its package, and the directories follow the packages. `import` names a class, and the class loader looks for it on the class path while the program runs. In C, `#include` copies the text of a header into your file, and the linker connects the compiled files by the names of their functions. C++ adds namespaces to keep names apart. It also has modules since C++20, where the public part of a module is compiled to a binary file that other files read.

### All the rules

One source file is one module. The name of a module is called its module path. It is the path of the file below a search root, with dots in place of the slashes and without `.anti`. A search root is a directory where the compiler looks for modules. For example, if the root is `src`, the file `src/com/example/shapes.anti` is the module `com.example.shapes`.

antic first turns the paths of the file and of the root into full paths without `..` in them. So `./src/com/example/../example/shapes.anti` is the same module. If a file is not below any root, its module path is only the name of the file, here `shapes`. `anti build` uses the source directory from the table `[layout]` of the manifest as the root.

There are four rules for the parts of a module path:

- Each part must be an identifier in lowercase letters. For any other file name, `anti build` gives an error such as `` `bad-name` in ./src/com/example/bad-name.anti is not a lowercase identifier ``.
- No part can be a keyword of the language. For the file `src/app/defer.anti`, antic gives the error `` antic: `defer` in src/app/defer.anti is a keyword ``. The line `import app.defer;` is a syntax error.
- Paths that start with `anti.` are only for the standard library. If your library has such a path, you get the error `the module path ... is reserved for the language's own libraries`.
- A library should have a path of more than one part. A path with one part is meant for the files of a program, so a library with one gets the warning `single-segment-path`. If you publish a library, start its path with a name that belongs to you, such as `com.example`.

An `import` line makes a module available in the file. There are three forms.

| Form | What you can write in the file |
|---|---|
| `import com.example.shapes;` | `shapes.Square`, with the last part of the path |
| `import com.example.shapes as sh;` | `sh.Square`, only with the alias |
| `import com.example.shapes.{Square, CORNERS};` | `Square` and `CORNERS` without a prefix, and also `shapes.Square` |

The third form is called a direct import. These rules apply to imports:

- The `import` lines must come first in a file, before everything else. Only an `allow` for the whole file can be between them.
- You can import a module only once in a file. A second import is an error, also with an alias or with a list of names.
- The names in a direct import must be `pub` items of the module. If such a name is the same as another name in the file, you get an error that shows both. `anti fmt` sorts the names in the list.
- In your code, you write only the last part of a module path, or its alias. You cannot write a full path such as `com.example.shapes.Square` in a type or an expression.
- If a file does not import a module, it cannot use that module or its types.
- Two modules cannot import each other. `anti build` then shows the circle of imports: `anti: the imports form a cycle: com.example.a -> com.example.b -> com.example.a`.

The next program uses an alias and a direct import with modules of the standard library.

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

`out.println` uses the alias of `anti.io`. `Builder` and `equal` come from the direct import, so they need no prefix. The program also uses `text.format` and `text.from_c`, because a direct import makes the module itself available too.

The compiler gives an error for each of the following mistakes.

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

The last example shows why the program above calls `text.format`. An `f"..."` is not a `str`, so a function cannot return it as one. `text.format` makes a `str` from it.

An import reads the library file of the module and never its source code. A library file has the ending `.antl`. antic looks for `com/example/shapes.antl` below each root that you give with `-I`, in that order. It looks last in the directory `std/` of the runtime archive, the part of the Anti package that contains the standard library. Then it reads the imports of each file that it found, until it has the files of all modules that the program needs.

The command `antic -c` writes the library file. The imported module must therefore be compiled before the module that imports it. In a project you do not have to think about this, because `anti build` compiles the modules in the right order. If you use antic directly, you do it like this:

```sh
antic -I src -c src/com/example/shapes.anti
antic -I src src/com/example/prog.anti -o prog
```

You can also name a library file on the command line. It cannot contain the same module that the command compiles. In that case you get an error: `` antic: com/example/lib.antl holds module `com.example.lib`, which this command compiles ``.

### How the compiler implements it

The linker connects the parts of a program by symbols, the names of functions in the compiled code. In Anti, the symbol of a function consists of its module path and its name, such as `anti.text.equal`. Two modules can therefore have a function with the same name. A C program cannot call such a function by accident, because a name in C cannot contain a dot.

An alias or a direct import changes only what you write in the file. The symbol stays the same: `equal` in the program above calls `anti.text.equal`, and with an alias `t` so would `t.equal`.

No code runs because of an import. The compiler only reads which functions and types the other module offers.

A dev build compiles each module into its own object file, which is a file with machine code. The next lines are from the dev build of the program above. They are LLVM IR, a language between source code and machine code. antic writes it, and LLVM makes the machine code from it.

```llvm excerpt=imports target=linux-x86_64 mode=dev
define hidden noundef zeroext range(i8 0, 2) i8 @imports.same(i64 %p0.0, i64 %p0.1, i64 %p1.0, i64 %p1.1)
...
  %v10 = call range(i8 0, 2) i8 (i64, i64, i64, i64) @anti.text.equal(i64 %v3, i64 %v5, i64 %v7, i64 %v9)
...
declare noundef zeroext range(i8 0, 2) i8 @anti.text.equal(i64, i64, i64, i64)
```

- `same` has the symbol `imports.same`, because its module is `imports`. The word `hidden` means that the other object files of the program can use the function, but nothing outside the program can.
- The line with `call` calls `anti.text.equal` directly. A `str` consists of a pointer and a length, so the two texts are passed as four numbers. [Chapter 5]({{% relref "05-functions" %}}) describes this.
- The `declare` line is everything that the object file knows about `anti.text.equal`. The code of that function is in the object file of `anti.text`. For this reason, a dev build cannot inline a function of another module.

A release build works in another way. It reads the IR of every module from the library files and compiles the whole program as one unit. Every function is then `internal`, which means that it is known only inside this unit. The optimizer `opt`, a tool of LLVM, can inline functions of any module:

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

- `same_c` checks each C string for `none` and calls the runtime for it. The runtime is the C code that is part of every Anti program. The function `from_c` of `anti.text` is no longer visible, because its code was inlined.
- The comparison of the two lengths (`icmp eq i64`) and the call of `bcmp`, which compares the bytes, are the code of `anti.text.equal`. It was inlined into `same`, and `same` was inlined into `same_c`. The label `imports.same.exit` marks the place where the code of `same` ends.

In the source of the compiler: `modpath_of_source` and `modpath_reserved` in `src/antic/modpath.c` make the module path, and `module_name` in `src/antic/driver.c` checks it. `search_roots` and `driver_find_libraries` in `src/antic/driver_search.c` find the library files. `sema_declare_import` and `sema_declare_direct_names` in `src/antic/sema_declare.c` add the imported names. `src/anti/units.c` puts the modules of a project in order and reports a circle of imports.

### What it costs

| What | Dev build | Release build |
|---|---|---|
| An import when the program runs | nothing: no code, no data and no work at the start | the same |
| A call of a function in another module | one direct call. The code is in another object file and is never inlined | one call, or none if `opt` inlines the function |
| The symbol of a function | global and `hidden` | `internal` |
| An import when you compile | one library file is read, and each file that it imports | the same, and the IR of every function in the file becomes part of the program |
| A copy of a generic from another module | compiled in each module that uses it. The linker keeps one copy, as [chapter 10]({{% relref "10-generics" %}}) describes | compiled once |

The three forms of an import produce the same code, so choose the one that is easiest to read:

- The plain import shows the module at every use. This helps the reader of a long file.
- An alias helps when two modules have the same last part in their paths.
- A direct import is good for names that you use on many lines, such as the types of `anti.collection`.

### What to watch out for

If you know Java:

- An import names a module and never a class. `import com.example.shapes.Square;` does not work. Write `import com.example.shapes.{Square};`.
- Nothing is loaded by name while the program runs. If a module is missing, the compiler gives an error. The finished program contains every module that it uses.

If you know C:

- An import does not copy text into your file. Two modules can declare the same name. A module sees only what it imports itself, and not what those modules import.
- In a dev build, a function of another module is called through its symbol, as in C for a function in another file. A release build can inline across modules.

If you know C++:

- There is nothing like `using namespace`. A direct import lists each name.
- An import does not compile the imported module. Its library file must already exist. `anti build` writes it for you.

## Visibility across modules

### In short

Everything in a module is private until you write `pub` before it. A private function or field can be used only in its own file. You can therefore change it without checking the rest of the program. Something that is `pub` can be used by other modules, so a change may break them.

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

Another module can call `pay` and `total`. It cannot change `cents`, because that field is private. No other file can therefore set a wrong amount. The second payment is below zero, so `pay` ignores it, and the total stays 250. The function `main` is in the same file, so it could change `cents` directly.

Make everything private at first. Add `pub` when another module needs it. A function that you want to test can stay private, because [tests]({{% relref "19-tests" %}}) are in the same file.

Cost: none. The compiler checks the rules, and nothing of this is in the finished program.

### Compared with Java, C and C++

Java has four levels: `public`, `protected`, `private`, and the package level, for which you write no keyword. The virtual machine checks them again when it loads the code. C has two levels. A name is visible in every file, unless you write `static`, which limits it to its own file. C++ has `public`, `protected` and `private` for the members of a class, and `friend` for exceptions.

### All the rules

Anti has two levels: `pub` and private. They apply to the items of a module, such as functions and types, and to the members of a class.

| You write | An item can be used in | A function of a class can be used | A field of a class can be used |
|---|---|---|---|
| `pub` | every module | everywhere, and it is called through the function table of the class | everywhere |
| nothing | its own module | in its own module | in its own module |

The function table is a list with the addresses of the functions of a class. The program uses it to find the right function for an object when a class inherits from another.

A private member can be used everywhere in its own module. This includes the class itself, a class that inherits from it, and every other function of the module. If you import a module, you can use only its `pub` items and members.

There are three more rules, all about classes that inherit:

- An `abstract fn`, a function without a body that an inheriting class must write, can be `pub` or private. It has a place in the function table in both cases. Suppose a class has a private `abstract fn` that nobody has written yet. A class in another module then cannot inherit from it, because it cannot write that function.
- A `concrete fn`, which replaces a function of the base class, has the same level as the function it replaces. If that function is private, you cannot write `pub` on the new one. An `operator fn` is always `pub`.
- A class in another module that inherits from your class can use only the `pub` members.

The next program has a private function `bump` and a private field `step`. The class `Double` inherits from `Counter` and changes `step`.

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

`c.add()` adds 1. `c.twice()` sets `step` to 2 and adds that, so `count` is 3. `probed` returns 3 + 2 + 5, which is 10. `Double` can change `step` because it is in the same module as `Counter`.

Anti does not have the level `protected`.

```anti refused
//! error: `protected` is no level, an item or a member is `pub` or private to its module
class Square
{
	pub side: int = 0,
	protected cached: int = 0,
}
```

When you use something private from another module, the message depends on what it is. For a private function of a class, the message says that it is private and names the module, because the library file contains the name of the function. For a private item of a module, the message says that there is no such public item. In the next example, the module `com.example.shapes` contains a private function `private_here`, and a class `Square` with a private function `secret`.

```text
src/com/example/use_private.anti:5:9: error: `shapes` has no public item `private_here`
src/com/example/use_secret.anti:5:9: error: `secret` is private to `com.example.shapes`
```

### How the compiler implements it

Only the compiler knows about visibility. In the compiled code, a private function looks the same as a `pub` one. In an object file of a dev build, both are global and `hidden`, and in a release build both are `internal`.

A class has a function table: a list with the addresses of its functions that have a `self` parameter. Private functions are in it as well. When you call such a function through a pointer to a class, the program reads the address from the table. This is called dispatch.

```llvm excerpt=visible target=linux-x86_64 mode=dev
  %v13 = getelementptr i8, ptr %v12, i64 40
...
define hidden void @visible.Counter.bump(ptr noundef nonnull dereferenceable(24) %p0, i64 noundef %p1)
...
ptr @visible.Counter.destroy, ptr @visible.Counter.add, ptr @visible.Counter.bump, ptr @visible.Counter.probed }>
```

- `add` calls `bump` through the table. The entry is at byte 40. Each entry has 8 bytes, so this is the sixth entry when you count from the start of the table.
- `bump` is marked `hidden`, like every function of the module.
- The last line is the end of the table of `Counter`. It contains `add`, `bump` and `probed`, after the three functions that every class gets from `Object`. The first entry of the table is the descriptor, which describes the class. That makes 7 entries.

The library file of a module contains the information that other modules need:

- It lists the `pub` items, and all functions of a class that have a `self` parameter, also the private ones. An inheriting class in another module needs these to build a table with the same order.
- For a private function with `self` it also stores that it is private. For a private constant in a class it stores only the name. The compiler can then say in a message that the name is private.
- For a generic, it contains every function, including the private ones. A module that uses the generic makes its own copy and compiles these functions.
- It contains the IR of every function, because a release build compiles the whole program from it.

The C header that `--lib` writes contains only the exported items.

In the source of the compiler: `sema_call.c` and `sema_expr.c` in `src/antic/` check the use of a member. `sema_declare_direct_names` in `src/antic/sema_declare.c` checks an item of a library. `carried_member` and `is_private_member` in `src/antic/antl_write.c` decide what the library file contains, and `src/antic/header.c` decides what the C header contains.

### What it costs

| What | Dev build | Release build |
|---|---|---|
| Checking the visibility | nothing when the program runs | nothing |
| Calling a function with `self` of a class through a pointer | two reads from memory and a call through an address | a direct call, if the compiler sees that only one function is possible |
| An entry in the function table | one pointer of 8 bytes for each function with `self` of the class | the same |

Make a helper function private if no other module needs it. If you also leave out `self`, or write it outside the class, it has no entry in the table and is always called directly. Write `pub` only for what another module uses.

### What to watch out for

If you know Java:

- There is no level for a package. Without `pub`, an item or a member is private to its module, which is one file.
- There is no `protected`. A class in another module that inherits from yours can use only the `pub` members.

If you know C:

- A private function is not the same as a `static` function. In an object file of a dev build its symbol is global and `hidden`, so the linker sees it. Two private functions in two modules never clash, because the symbol contains the module.
- Classes are not in the C header, because you cannot `export` a class. An exported struct is there with all its fields, also the private ones, and C code can read all of them.

If you know C++:

- There is no `friend`. Every function in the module of a class can use its private members. No function in another module can.
- A private function with `self` is virtual inside its module. Another class in the same module can replace it with `concrete fn`. A class in another module cannot.

## Library files

### In short

A library file is a compiled module. Its name ends in `.antl`. It describes what the module offers and contains its code, in a form between source code and machine code. A program needs only the library file to use the module. It does not need the source code.

In a project you seldom see these files, because `anti build` writes and finds them. Without a project, you need two commands. In this example, `units.anti` converts metres to feet, and you find its code in the section [anti.toml](#antitoml). The program `trip.anti` imports it.

```sh
antic -I src -c src/com/example/units.anti
antic -I src src/com/example/trip.anti -o trip
./trip
```

```text
a pool of 25 m is 82.0 ft long
```

The first command writes `src/com/example/units.antl`. The second command finds it below `src`. It does not read the source code of `units`.

If you want to share code with people who write Anti, give them library files. For people who write C, build a [library for C]({{% relref "17-c-interop#libraries-for-c" %}}).

Cost: one file for each module, which works for all six targets. The file for `units` is smaller than 1 KB. The finished program contains only the code from the file that it uses.

### Compared with Java, C and C++

A C library consists of a header, which every user compiles again, and a file with machine code for one target. A Java library consists of class files with bytecode. They contain both the description and the code, and they run on every computer. A C++ library can also contain templates. Their code is in the header, because each user compiles a separate copy for each type.

### All the rules

The library file `<module>.antl` contains three things about one module: what it offers to other modules, its generics, and the IR of every function. The generics are stored as checked syntax trees, which is the source code after the compiler has parsed and checked it. The file contains no machine code.

There are two ways to make one:

- `antic -c` writes it next to the source file, or to the path that you give with `-o`. The file starts with a package header, which names the package. Here it contains the name of the module and the version `0.0.0`.
- `anti build` writes the name and the version from `anti.toml` into this header.

An import reads the library file, as "Modules and imports" describes. `anti doc` also uses it to write the documentation of the module.

| Option of `antic -c` | What it does |
|---|---|
| `--license <spdx>`, `--license-text <file>`, `--attribution <line>` | stores the licence in the header. The licence notice of a program is made from it |
| `--strip-docs` | leaves out the text of the doc comments |

`anti build` writes the library file of every module of a project into `build/<target>/<mode>/lib/`. For a library project, it also copies them into `dist/`. When your project uses a package of somebody else, it always uses library files, wherever the package comes from.

One library file works for every target. The IR in it contains no sizes and no positions of fields, because these can differ between targets. It contains names for them, and the compiler fills in the numbers when it builds a program for one target. `antic -c` therefore writes the same bytes for every `--target`.

The file contains everything that another module can use, and what the compiler needs to check that module:

- every `pub` item, with its type as you wrote it in the source code
- for each function, the names of its parameters, their default values, and whether it is marked `may fail`
- the value of each constant, and the default value of each field. If that default is a function, the file contains the function's name
- each class with its `pub` constants and functions, and every function with `self`. For private ones it also stores that they are private. For a private constant and for a private function without `self`, it contains only the name
- the checked syntax tree of each generic function and type, including all its functions
- the imports, the `link` lines and the doc comments of the module

If a library file was written in the format of another version of antic, you get an error when a module imports it.

```text
antic: `src/com/example/shapes.antl` was written by another version of antic
```

### How the compiler implements it

`antic -c` reads and checks the source code, translates it to IR, and then stops. The library file contains this IR before any optimization. The rest of the compiler continues from there when it builds a program.

The next program shows why the IR contains no sizes. The struct `Entry` has a different layout on some targets, because a `c.long` has 8 bytes on Linux and 4 on Windows.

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

This is the IR of `second` in the library file. It is antic's own IR, and not yet that of LLVM:

```ir excerpt=sizes target=linux-x86_64 mode=release
export fn sizes.second(%0: ptr nonnull deref(size_of sizes.Entry)) -> i64 {
b0:
    %1 = ptradd inbounds %0, offset_of sizes.Entry.value
    %2 = load i32 %1 !type sizes.Entry.value
```

- `size_of sizes.Entry` and `offset_of sizes.Entry.value` are names and not numbers. The offset is the position of a field in the struct, counted in bytes. The IR is the same for every target.
- The last line reads the field `value`. It is a `c.int`, which is an `i32` in the IR. The position to read from is filled in later.

When the compiler builds for a target, it calculates the layout of `Entry` and replaces the names by numbers. On linux-x86_64 the field is at byte 8, and the struct has 16 bytes:

```llvm excerpt=sizes target=linux-x86_64 mode=release
  %v1 = getelementptr inbounds nuw i8, ptr %p0, i64 8
  %v3 = load i32, ptr %v1, align 4
  %v5 = sext i32 %v3 to i64
  %v7 = add nsw i64 %v5, 16
```

On windows-x86_64, the same IR gives the numbers 4 and 8:

```llvm excerpt=sizes target=windows-x86_64 mode=release
  %v1 = getelementptr inbounds nuw i8, ptr %p0, i64 4
  %v3 = load i32, ptr %v1, align 4
  %v5 = sext i32 %v3 to i64
  %v7 = add nsw i64 %v5, 8
```

A dev build makes the object file of a module from its library file, for one target. A release build reads the IR from all library files that the program needs and compiles the whole program, as [chapter 2]({{% relref "02-how-antic-works" %}}) describes. In both cases, the layout of each type is calculated once per target, in the last part of the compiler.

The file has this structure. It starts with the four letters `ANTL` and the version of the format, which has 32 bits. Then come the length of the file and a checksum, with 64 bits each. antic calculates the checksum from the bytes of the file, so it notices a damaged file before it reads further. After that come these parts:

1. the package header, the module path, the imports, the frameworks and the doc comment of the module
2. the table of types
3. the items
4. the syntax trees of the generics
5. the IR

The bytes depend only on the source code and the options. You therefore get the same file on every computer.

In the source of the compiler: `antl_write` in `src/antic/antl_write.c` writes the file. `src/antic/antl_read.c` and `src/antic/antl_read_ir.c` read it, and `src/antic/antl_tree.c` handles the trees of the generics. `src/antic/layout.c` calculates the layout of the types for a target.

### What it costs

| What | Cost |
|---|---|
| Files for each module | one for all six targets |
| Work for an import when you compile | the file is read once, and so is each file that it imports. The checker needs only the description of the module. A release build also adds the IR of every function to the program |
| A generic in the file | its syntax tree is compiled again in each module that makes a copy |
| An object file of a dev build | compiled from the library file and kept in the cache. "anti build and its cache" below describes this |
| When the program runs | nothing. A program contains no library file |

A library file is for sharing Anti code with other Anti code. A project imports it, a repository offers it for download, and a release build compiles from it. To share code with C, make a library for C, which [chapter 17]({{% relref "17-c-interop" %}}) describes. That library is compiled for one target.

Use `--strip-docs` for a file whose users read the documentation somewhere else. If you run `anti doc` on such a file, the pages contain no text from the comments.

### What to watch out for

If you know Java:

- A library file is not bytecode that a virtual machine runs. When you build a program that imports it, the code is compiled to machine code for the target of that program.
- A program never contains two versions of the same module. The tool chooses one, as "Dependencies and the lock file" describes.

If you know C:

- You do not write a header, and no header is compiled again and again. The description comes from the source code, and an import reads it once.
- One file works for every target. The position of a `c.long` field is therefore not in the file. The compiler calculates it for each target.

If you know C++:

- A generic is stored as a checked syntax tree, much like a template in a header. Each module compiles the copies that it uses. It never takes a compiled copy from the file of another module.
- A compiler cannot read a library file in the format of another version. You must compile the source code again.

## anti.toml

### In short

The file `anti.toml` is the manifest of a project. It contains the name of the project, its version, its licence and the packages that it uses. `anti` needs the manifest to know that a directory is a project. A short one is enough for most projects, because the directories and the target have default values.

```toml
[package]
name = "com.example.scores"
version = "1.0.0"
license = "MIT"
```

Use the name also as the module path of the main module. The program of this project is then in `src/com/example/scores.anti`. Start the name with something that belongs to you, such as the name of your website backwards.

Change the version when you deliver a new one. Add the table `[dependencies]` when you use a package of somebody else. Add `[targets]` when you always build for more than one system.

Cost: each command of `anti` reads the file once when it starts. The name, the version, the licence and the attribution lines go into the licence notice inside your program. Nothing else from the manifest does.

### The tables

The manifest is the file `anti.toml` in the main directory of a project. It is written in TOML, a format for configuration files with tables, strings, integers, booleans and arrays. An inline table is a table on one line, between `{` and `}`. The command `anti new com.example.hello` writes the smallest manifest:

```toml
[package]
name = "com.example.hello"
version = "0.1.0"
```

The tool reads these tables.

| Table | Name | Value |
|---|---|---|
| `[package]` | `name` | the name of the package, written as a module path. The main module normally has the same path. The other modules can have any path |
| | `program` | the file name of the program. If you leave it out, this is the last part of `name`. A library project has no program, so it cannot have this entry |
| | `version` | the version, normally three numbers such as `1.2.0`. One or two numbers are also accepted |
| | `antic` | the lowest version of the compiler that can build the project |
| | `license` | the short name of the licence from the SPDX list, such as `MIT` |
| | `license_text` | the file that contains the text of the licence |
| | `attribution` | an array of strings. Each one is a line for the licence notice of a program |
| `[layout]` | `src`, `test`, `build`, `dist` | four directories: for the source files, for more source files that `anti fmt` and `anti check` read, for the files of the build, and for the finished program. Without this table, the directories have these four names |
| `[targets]` | `default` | the targets that `anti build` uses without `--target`. If you leave it out, that is the system you work on |
| | `all` | the targets of `anti build --target all`. If you leave it out, these are all six |
| `[repositories]` | a short name that you choose, called the alias | the address of a repository, a place to get packages from |
| `[dependencies]` | the name of a package, in quotes | an inline table with `version`, `repo` or `path` |
| `[c]` | `sources` | the `.c` files of the project |
| | `compiler` | the C compiler for these files, as a path or as a name on the `PATH` |
| | `flags` | the flags for that compiler, each as a separate string |
| | `objects` | compiled object files and archives to link with the program |
| `[c.<target>]` | `compiler`, `flags`, `objects` | the same for one target. Each one replaces the entry with the same name in `[c]` |

The section "C code of your own project" in [chapter 17]({{% relref "17-c-interop" %}}#c-code-in-your-own-project) shows a project with a `[c]` table.

Each source file is one module. Its module path is its path below `src/`, with dots in place of the slashes, so `src/com/example/hello.anti` is `com.example.hello`. The module that contains `fn main` is the program. A project without `main` is a library project.

The rest of this chapter uses a library project with this manifest:

```toml
[package]
name = "com.example.units"
version = "1.2.0"
license = "MIT"
```

It has one module, `src/com/example/units.anti`.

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

If `anti build` finds a mistake in the manifest, it stops and prints one line.

| In the manifest | Message |
|---|---|
| `antic = "9.0"` | `anti: ./anti.toml asks for antic 9.0 and this one is 0.3.0` |
| `default = ["amiga-68k"]` | `anti: anti.toml: [targets] names amiga-68k, which is no target of Anti` |
| `src = "source"`, but there is no such directory | `anti: ./source holds no .anti file, so this project has no module` |
| `"com.example.Units" = { path = "../units" }` | `anti: ./anti.toml: the dependency com.example.Units is no package name` |
| a path that contains a control byte, such as a tab | `anti: ./anti.toml: the path <path> of the dependency com.example.units holds a control byte`, with the path as you wrote it |
| `sources` in `[c]`, but no `compiler` | ``anti: ./anti.toml: the sources of [c] need a `compiler`, as compiler = "clang"`` |
| `flag = ["-O2"]` in `[c]` | `anti: ./anti.toml: [c] has no flag key` |
| `attribution = "Based on work by Ann"`, which is a string and no array | `anti: ./anti.toml: [package] attribution needs an array of strings` |

In a library project, there should be a module with the same path as the name of the package. If there is none, the project still builds, but you get a warning: `anti: ./anti.toml: warning: the library project com.example.app has no module com.example.app`.

If you write a name that the tool does not know, you get no message. For example, `colour = "red"` under `[package]` is ignored. So check the spelling if an entry has no effect. There are two exceptions, where a wrong name gives an error:

- the table `[c]`, because otherwise you would not notice that a flag never reaches the compiler
- the inline table of a dependency, where only `version`, `repo` and `path` are allowed

In the source of the tool: `src/anti/manifest.c` reads the manifest, and uses the TOML parser in `src/anti/toml.c`.

## Dependencies and the lock file

### In short

A dependency is a package that your project uses. You write its name in the manifest, together with a version or with the directory where it is. The tool then gets the package, checks it and compiles it together with your program.

```toml
[repositories]
local = "file:///home/ann/repo"

[dependencies]
"com.example.units" = { version = "1.2.0", repo = "local" }
"com.example.shapes" = { path = "../shapes" }
```

The table `[repositories]` gives the short name `local` to a repository. A repository is a web address or a directory from which the tool can get packages.

The table `[dependencies]` contains two packages. `com.example.units` comes from the repository. The tool takes version 1.2.0 or a newer one, but not 2.0.0 or higher. `com.example.shapes` comes from a directory next to your project. If you change something there, your next build uses the change.

The first build writes the versions that it chose into the file `anti.lock`. Later builds use exactly the same versions and files. If your project is a program, commit `anti.lock`, so that everybody in your team builds the same thing. If you want the tool to choose again, delete the file.

Use a path while you are working on both projects. Use a version for a package that somebody else maintains.

Cost: the first build downloads each file once. Later builds download nothing while the lock file exists. A repository has an index, a list of its packages and versions. When the tool has to choose again, it downloads each index at most once per hour. Your program contains the code that it uses from the package. Its licence notice contains one line for each package, with the text of the licence.

### Ways to name a dependency

A package consists of library files, which "Library files" above describes. A project never sees the source code of a package that it uses.

Each entry in `[dependencies]` consists of the name of a package and an inline table. The table has one of three forms.

| Form | Where the package comes from |
|---|---|
| `{ version = "1.2.0", repo = "local" }` | the repository with that alias |
| `{ version = "1.2.0" }` | one of the repositories in the manifest. The tool looks in all of them, and one must have a version that fits |
| `{ path = "../units" }` | a project on your disk, which is built first, or a directory with library files |

You can write the version in three ways.

| You write | Versions that fit |
|---|---|
| `"1.2.0"` | 1.2.0 or newer, but lower than 2.0.0 |
| `"=1.2.0"` | only 1.2.0 |
| `">=1.2.0"` | 1.2.0 or newer, without an upper limit |

### Path dependencies

The program in this chapter is `com.example.hello`. Its manifest gives the directory of the library.

```toml
[package]
name = "com.example.hello"
version = "0.1.0"

[dependencies]
"com.example.units" = { path = "../units" }
```

The source code imports the module and calls its function. `anti run` builds the library project first and then the program. The program prints `2 m is 6.56 ft`.

```sh
anti run
```

The first `anti build` writes the file `anti.lock` next to the manifest. `anti check` and `anti doc` do this too.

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

The lock file lists every package that the project needs, also those that another package needs. For each one it contains the version, the place it comes from, and the SHA-256 digest of each library file. A digest is a short code that is calculated from the bytes of a file, so a changed file has another digest. If a package needs other packages, they are listed under `needs`, such as `needs = ["com.example.shapes"]`. A later build uses the versions in the lock file. It compares every digest before it compiles.

### Repositories

A repository is a directory of ordinary files, reached through an address. It needs no special software on the server. The address starts with `https://` or `file://`. You can use `http://` only for your own computer: `127.0.0.1`, `localhost` and `[::1]`.

The files have these places below the address of the repository:

```text
<prefix>/<name>/index.toml
<prefix>/<name>/<version>/<module>.antl
```

`index.toml` lists every version of a package. For each version it contains the digest of each module and the packages that the version needs.

```toml
name = "com.example.units"
revision = 1

[[version]]
version = "1.2.0"
modules = [{ path = "com.example.units", sha256 = "64480d0fc1ee628f08e84917bb75af58bdb9863446e96e420d37d801707e04fe" }]
dependencies = []
```

The owner of a package can mark a version with `yanked = true`, for example because it has a serious bug. The version stays in the index. A project that already has it in its lock file can still use it, but it is no longer chosen for others.

To get the library from a repository, the manifest of the program looks like this.

```toml
[package]
name = "com.example.hello"
version = "0.1.0"

[repositories]
local = "file:///home/ann/repo"

[dependencies]
"com.example.units" = { version = "1.2.0", repo = "local" }
```

`anti build` then writes this lock file. It contains `repo` in place of `path`.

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

### How the tool chooses versions

The tool has to choose a version for each package. This is called resolution. A build does it in four steps.

1. It reads the manifest and the lock file. If the lock file still fits the manifest, the build uses it unchanged. For this, every version in the lock file must be one that the manifest allows. Every package in it must also still be needed, by the manifest or through the `needs` of another package.
2. If there is no lock file, or it does not fit, the build reads the index of each dependency. It then also looks at the packages that those packages need, until it has found all of them. For each package, it chooses the highest version that fits all requirements and is not yanked. It writes the result to `anti.lock`.
3. It downloads every library file that is not yet in the cache, and compares its digest with the one in the index.
4. It passes the source files of the project and all these library files to the compiler.

The cache is a directory for downloaded files. All your projects share it. On macOS and Linux it is `~/.cache/anti`, unless the variable `XDG_CACHE_HOME` gives another place. On Windows it is `%LOCALAPPDATA%\anti\cache`. [Chapter 1]({{% relref "01-getting-started" %}}) describes this too. After the build above, the cache contains three files for the package. It also contains `archive-digests.txt`, with the digests of the archives that the linker reads.

```text
index/<sha256 of the prefix>/com.example.units/index.toml
index/<sha256 of the prefix>/com.example.units/index.toml.checked
pkg/com.example.units/1.2.0/com.example.units.antl
```

The file `index.toml.checked` records when the tool last checked the index. The tool reads an index from its repository at most once per hour. A library file that is in the cache is never downloaded again.

For an `https://` address, the tool runs the program `curl` of your system. The server can send the tool to another address. The tool accepts this only if the new address starts with `https://`, or with `http://` on your own computer.

With `anti build --offline`, the tool does not contact any repository. If it needs a file that is not in the cache, the build fails.

| Situation | Message |
|---|---|
| `--offline`, with a lock file but an empty cache | `anti: --offline and no cached com.example.units of com.example.units 1.2.0` |
| `--offline`, without a lock file and with an empty cache | `anti: --offline and no cached index of com.example.units from file:///home/ann/repo` |
| the downloaded file has another digest than the index says | `anti: com.example.units of com.example.units 1.2.0 has the digest 6108... and the index names 6448...` |
| you ask for `version = "2.0.0"`, but the repository has only 1.2.0 | `anti: file:///home/ann/repo has no version of com.example.units that satisfies every constraint on it` |
| there is no `repo`, and none of the repositories has the package | `anti: no repository of the manifest has a version of com.example.units that satisfies every constraint on it` |
| `path = "../nowhere"`, where there is no package | `anti: ./../nowhere holds no library file of the package com.example.units` |
| one place asks for `version = "=2.0.0"`, and another gives a path that contains 1.2.0 | `anti: ./../../units/dist/macos-arm64/dev holds com.example.units 1.2.0, which no constraint on the package takes` |
| there is no `repo`, the first repository has only 1.1.0 and the second has 1.2.0 | no error, because the tool uses the second. If a file is missing there, the message names it: `anti: file:///home/ann/second/com.example.units/1.2.0/com.example.units.antl: the repository holds no such file` |
| there is no `repo`, and two repositories have a version that fits | `anti: file:///home/ann/repo and file:///home/ann/second both hold com.example.units, so the dependency names which one` |
| `local = "file:///C:/repo"` on macOS or Linux | `anti: file:///C:/repo/com.example.units/index.toml: a file:// URL names C:/repo/com.example.units/index.toml, which is a path of another system` |
| two path dependencies that need each other | `anti: the path dependencies form a cycle: com.example.app -> com.example.one -> com.example.app` |
| `anti.lock` is not valid TOML | `anti: ./anti.lock is no TOML that anti reads` |
| `anti.lock` no longer fits the manifest | `anti: ./anti.lock no longer answers the manifest, so the build writes it again`, and the build continues |

In the third row, the two digests are shortened. The tool prints all 64 digits of each. A circle of path dependencies is also found when it goes through more packages. The message then names the two packages that close the circle.

In the source of the tool: `src/anti/deps.c` chooses the versions and writes the lock file, and `src/anti/repo.c` downloads files into the cache.

## anti build and its cache

### In short

`anti build` makes a program from your project. `anti run` does the same and then starts the program. Both keep the files that they compiled. The next build compiles only what has changed, so you can build often without waiting long.

```sh
anti run
anti build --release
./dist/macos-arm64/release/hello
```

Use `anti run` while you write a program. It adds the memory checks. They tell you when the program forgets to free a block of memory, or uses one after it was freed. Use `anti build --release` to make the program that you give to others. You find it in the directory `dist/`.

Do not change files in the directory `build/`. You can delete the directory at any time, and the next build makes it again.

Cost: if nothing changed, a build compiles and links nothing. If you change one module, the build compiles that module, the modules that import it directly or through others, and the module with `main`. It then links the program once. A release build always compiles the whole program.

### Commands and options

`anti build` reads `anti.toml` in the current directory, chooses and downloads the packages, and compiles the project. If everything succeeds, it prints nothing.

`anti run` builds the project for your own computer and runs the program. In a dev build it turns on the memory checks. Everything after `--` is passed to your program unchanged. For example, `anti run -- --release notes.txt` runs a dev build, and `main` gets `--release` and `notes.txt` in `args`.

With the memory checks on, `anti run` reads the error output of your program, so that it can add function names to a report. Your program is then connected to a pipe and not to the terminal. If the program asks whether its error output is a terminal, the answer is no. Use `anti run --no-memory-checks` if the program needs the terminal there. The normal input and output are not changed in either case.

| Option | What it does |
|---|---|
| `--release` | makes a release build. Without it, the tool makes a dev build |
| `--target <t>`, `--target all` | builds for that target, or for all targets in the list `all` of the manifest |
| `--cpu <level>` | chooses the processor level, which says how new the processor must be. [Chapter 20]({{% relref "20-targets" %}}) lists the levels |
| `--offline` | contacts no repository |
| `--lib static`, `--lib shared` | makes a library for C with its header, as [chapter 17]({{% relref "17-c-interop" %}}) describes |
| `--memory-checks` | turns on the memory checks of [chapter 12]({{% relref "12-memory" %}}). A dev build of `anti run` has them without this option |
| `--no-memory-checks` | for `anti run` and `anti test`: turns the memory checks off |
| `--strip-docs` | leaves the text of the doc comments out of the library files |
| `--lto full`, `--lto none` | chooses the link time optimization of a release build. With `full`, the linker optimizes the program and the runtime together. With `none`, it does not |
| `--runtime <dir>` | the Anti package to build with |
| `--llvm-ar <path>` | another `llvm-ar`, the tool that writes a static library, than the one in the package |

If you use a command in a wrong way, it stops before it builds anything. It prints one line and ends with exit status 2. For an unknown option it prints a description of the command in place of that line. If a target or a processor level does not exist, the exit status is 1, as in the first row of the next table.

| Command | Message |
|---|---|
| `anti build --target all --cpu v1` | `anti: v1 is no processor level of linux-arm64`. The tool checks all targets before it builds the first one |
| `anti build --release --memory-checks` | `anti: a release build has no memory checks`. The same goes for `anti run` and `anti test` |
| `anti run --memory-checks --no-memory-checks` | `anti: --memory-checks and --no-memory-checks exclude each other`. The same goes for `anti test` |
| `anti run --target linux-x86_64` | `anti: run builds a program for this machine, so it takes no --target`. The same goes for `--lib`, `--strip-docs` and `--llvm-ar` |
| `anti run` in a library project | ``anti: com.example.one is a library project, which has no `main` to run`` |

A build needs directories such as `dist`. If there is a file with that name, the build ends with exit status 1 and the message `anti: ./dist is a file where a directory belongs`.

### A dev build

A dev build compiles one module at a time. For `com.example.hello`, it writes these files.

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

- A file `.antl` is a library file. The build writes one for each module of the project.
- A file `.o` is an object file with machine code. The build writes one for each module that the program uses. These are the modules of the project, of the dependencies and of the standard library. The list above leaves out the object files of the modules that `anti.io` imports.
- A file `.key` belongs to the cache and is explained below.
- `hello.links` lists the native libraries that were linked. The licence notice needs this list.

The module with `main` is a small exception. It is compiled from its source file and linked in one step.

`anti run` and `anti test` use the memory checks, so they need other object files. These are in `build/macos-arm64/dev-memory-checks/`. But both kinds of dev build copy their program to the same place, `dist/macos-arm64/dev/hello`. After `anti run` the program there has the memory checks. After `anti build` it has none.

The rest of this part explains how the tool decides what to compile again. You do not need it to use `anti build`. It is useful if a build compiles more than you expect, or if you want to know why you can trust an old file in `build/`.

Next to every file in the cache there is a key file. It describes what the file was made from. The tool compares it with what it would use now. If the two are the same, the file is still good. If not, the tool makes the file again.

The first line of a key file looks like this.

```text
64480d0fc1ee628f08e84917bb75af58bdb9863446e96e420d37d801707e04fe 0.3.0 macos-arm64 armv8.5 g
```

| Part | Meaning |
|---|---|
| the long number | the SHA-256 digest of the input. For a library file the input is the source file, and for an object file it is the library file |
| `0.3.0` | the version of antic |
| `macos-arm64`, `armv8.5` | the target and the processor level |
| `g` or `no-g` | whether the file contains the line numbers for a debugger, as with the option `-g`. An object file of a dev build does, and a library file does not |
| `strict`, `memory-checks` | only there when warnings count as errors, and when the object file has the memory checks |

The next lines contain everything else that can change the result:

- the name of the package, its version, its licence and the digest of the licence file
- the dependencies, the attribution lines and `strip-docs`
- the digest of every library file that the input imports, directly or through others
- the digest of every library file of the dependencies

If an imported module changes what it offers, the key is different, so the module that imports it is checked again. If a struct in the imported module becomes larger, the object file is made again too.

The key of a library file or an object file ends with the line `output <SHA-256>`. This is the digest of the file that was made. The key of a program has such a line for each file that was linked.

This line protects you when two builds run at the same time, with two versions of a source file. The older result could then be stored with the newer key. The digest in the key does not fit that file, so the next build makes it again.

If the project has C files, their object files are in `obj/c-files/`, with names such as `soften-<16 digits>.o`. The digits are calculated from the path of the source file, so two files with the name `util.c` in two directories do not clash. Next to each object file are its key and its dep file, the list of headers that the C compiler writes. The key contains:

- the source file and every header that the compiler read, with their digests
- the compiler and its flags
- for a macOS target, the value of `MACOSX_DEPLOYMENT_TARGET`

The key also changes when you add a header that an `#include` would now find before the old one.

A build makes a file again if it is missing, or if its key is not the one that the build would write now. It deletes the key before it compiles, and writes the new key afterwards. If a build stops halfway, there is no key, so the next build does not trust the unfinished file.

Before it writes the key, the build looks at every input once more. If you changed a file during the build, it ends with exit status 1 and a message. For example: ``anti: `src/com/example/hello.anti` changed while the build read it, build again``. The next build then compiles the module again.

The key of an object file depends on the library file and not on the source file. Suppose you add a comment at the end of a line. The library file is written again with the same bytes, so the object file stays as it is. A comment on a line of its own moves the lines below it. The library file contains those line numbers, because the checks of a dev build report them. In this case the library file and the object file both change.

If you change only `hello.anti`, the build compiles that module and links again. If you change nothing, it compiles and links nothing, and only copies the program to `dist/`.

### A release build

`anti build --release` compiles the whole program in one step, as [chapter 2]({{% relref "02-how-antic-works" %}}) describes. It keeps no object files in the cache.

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

The program in `dist/` contains no debug information, so it does not know the names of source files or line numbers. On macOS and Linux it does contain a table with the names of its functions.

The missing information is in `hello-symbols.zip`. The section "anti symbols" below uses these files:

- `hello.debug` is the same program with its debug information.
- `hello.map` lists where each function is in the program.
- On macOS there is also `hello.dwarf`, and on Windows `hello.pdb`. They contain the line numbers.

On macOS, the build also keeps `hello.debug.dSYM`, and in `hello.lto/` the object file from link time optimization.

A dev program for macOS contains the full path of each of its object files on your disk. The release program contains no such path.

### Targets and libraries

`--target <t>` writes into `build/<t>/` and `dist/<t>/`, next to the directories for your own system. Each target has its own cache. If the manifest contains `default = ["macos-arm64", "linux-x86_64"]`, a plain `anti build` builds for both.

```text
dist/linux-x86_64/dev/NOTICE.txt
dist/linux-x86_64/dev/hello
dist/macos-arm64/dev/NOTICE.txt
dist/macos-arm64/dev/hello
```

A library project has no `main`. Its build copies the library file of each module into `dist/`. A path dependency uses these files, and you can put them into a repository.

```text
build/macos-arm64/dev/lib/com/example/units.antl
build/macos-arm64/dev/lib/com/example/units.antl.key
dist/macos-arm64/dev/com/example/units.antl
```

A library file contains no machine code. One file works for all six targets. The object file is made when somebody builds a program that uses the library.

### What it costs

The next table is about the project `com.example.hello` with its path dependency `com.example.units`, on macos-arm64. The program uses four modules of the standard library: `anti.io`, `anti.lang`, `anti.os` and `anti.text`. The table counts how often `anti` starts a tool of LLVM. `llc` makes machine code, `opt` optimizes, and `lld` is the linker. antic itself is part of `anti`, so it does not count as a separate program.

| Build | Tools that are started |
|---|---|
| The first dev build | `llc` once for each module, 6 times in all, and `lld` once |
| A dev build after no change | none |
| After a change in `hello.anti` | `llc` once and `lld` once |
| After a change in what `units.anti` offers or in its code | `llc` 6 times and `lld` once. The key of every object file contains the library files of the dependencies, so all of them are made again |
| The first `anti run` after `anti build` | the same as a first build, because the object files with memory checks are in a separate directory |
| A release build | `opt` once and `lld` once, which also does the link time optimization. For the symbols archive, `dsymutil` and `llvm-strip` once each |
| A release build after no change | none |

If the project has C code, the C compiler also runs once for each source file that changed or that includes a changed header. After no change it does not run.

In a project with more modules, a module is compiled again when a library file changed that it imports, directly or through others. A comment that moves no line does not change the library file, so no other module is compiled.

| What | Cost |
|---|---|
| Order | the modules are compiled one after the other |
| Directories | one for each target and each kind of build, and one more for the memory checks. Each contains its own object files of the standard library |
| Reading | every build reads each source file and library file and calculates its SHA-256 digest, also when it compiles nothing. For an archive of the Anti package, the digest is kept in your cache directory |
| The program | contains nothing from the tool, the manifest or the keys, except the licence notice |

A dev build is best for daily work, because it compiles the least. With `--lto none`, a release build does not optimize the runtime together with your code, and links object files. `--target all` costs one complete build for each target.

In the source of the tool: `src/anti/build.c` contains `anti build` and `anti run`, and `src/anti/project.c` contains `anti new`. `cache_key` in `src/anti/cache.c` makes the key. `src/anti/ccode.c` compiles the C code of a project. `src/anti/units.c` collects the modules of a program and what must be linked.

## anti check

### In short

`anti check` tells you whether a project is ready to share. It runs the compiler up to the point where all mistakes are found, and it treats every warning as an error. Then it checks the layout of the source files. It does not make a program.

```sh
anti check --targets all
```

```text
anti check: front end: 1 file, 6 targets, 0 warnings
anti check: formatting: 1 file
```

With `--targets all`, it checks the project for all six targets. This finds code that is right on your computer but wrong on another system. Run `anti check` before you commit. It does not run your code, so use `anti test` to find out whether the program does the right thing.

Cost: every run reads and checks each file once for each target. No tool of LLVM is started, so no machine code is made.

### Checks and options

`anti check` does two kinds of checks on the source files of a project, and prints one line for each. It does not make a program.

```sh
anti check
```

```text
anti check: front end: 1 file, 1 target, 0 warnings
anti check: formatting: 1 file
```

| Check | What it does |
|---|---|
| `front end` | reads and checks every source file as the compiler does, with every warning as an error. The front end is the first part of the compiler, which reads the source code and checks the types |
| `formatting` | compares each file with what `anti fmt` would write |

The checks run in this order. If one finds a mistake, the command stops there and ends with exit status 1. Before the checks, the command builds the path dependencies of the project, and downloads packages from a repository if they are not in the cache.

| Option | What it does |
|---|---|
| `--targets all` | runs the front end once for each target. The first line then says `1 file, 6 targets` |
| `<file.anti>...` | checks only those files. If one of them imports another module of the project, that module is compiled but not checked. Without a file name, the command checks every source file in the directories of `[layout]` |
| `--work <dir>` | the directory for the library files that the command writes and that the imports read. Without it, this is `check` in the build directory of `[layout]`, so `build/check` in the example |

If the layout of a file is not the one that `anti fmt` writes, the command prints:

```text
src/com/example/units.anti:22:1: error: the line is not the one `anti fmt` writes
anti check: front end: 1 file, 1 target, 0 warnings
anti check: formatting: 1 file, 1 finding
```

The two numbers after the file name are the line and the column.

If the front end finds an error, the second check does not run. In the next example, a function divides an `f64` by a `str`.

```text
src/com/example/units.anti:41:9: error: the operands of `/` have the types `f64` and `str`
anti check: front end: 1 file, 1 target, 0 warnings, 1 failed
```

### What it costs

| What | Cost |
|---|---|
| The front end | runs once for each file. With `--targets all` it runs once more for each other target. A run never uses the result of an earlier one |
| The layout | each file is read once and formatted in memory |
| Files that it writes | one library file for each module, in `build/check`. If the project has dependencies, also `anti.lock` and the build of a path dependency |
| Programs that it starts | none, except to download a dependency |

You could also find mistakes with a build. A dev build runs the same front end, but it only prints a warning and continues. A release build does not accept a warning. `anti check` finds errors, warnings and wrong layout in one run, and does not link a program.

In the source of the tool: `src/anti/check.c`. The front end is the same as `antic --front-end --warnings-as-errors`, which the tool calls directly.

## anti fmt

### In short

`anti fmt` gives all source files of a project the same layout. A team then does not have to discuss where a brace goes. This layout is called the canonical form. You can write your code as you like, and run the command before you commit.

```sh
anti fmt
```

It prints the path of each file that it changed. If all files already have the right layout, it prints nothing. It changes spaces and line breaks, sorts the names in an import list, and removes parentheses around a condition. The program still does the same.

Cost: each file is read once. Nothing is compiled, and only files with a different layout are written. The digest of such a file changes, so the next build checks it again.

### The layout rules

`anti fmt` changes every source file to the canonical form and prints the path of each file that it changed. `anti fmt --check` does not change any file. It prints the files that have another layout, and ends with exit status 1 if there is one.

These are the rules:

- Each level of nesting is indented with one tab.
- The opening brace of a function, a type or another item is on a line of its own.
- The opening brace of a block, such as that of an `if`, is on the same line as the statement.
- There are no parentheses around a whole condition.
- Each statement is on a line of its own.
- The lines of a doc comment have at most 80 columns.
- The names in a direct import are sorted.

There is an exception for short code. If you write a body on one line, it stays on one line, with all its statements. So `fn sum() -> int { let a = 1; return a + 2; }` is not changed. Where no rule says otherwise, your line breaks stay where they are.

This is a source file before `anti fmt`:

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

This is the same file afterwards:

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

- The two names in the import list are sorted. The two `import` lines are still in the same order.
- The parentheses around the condition of the `if` are gone. Those around `a + b` are still there, because they are only a part of the expression.
- The block `{ return true; }` is still on one line, because it was written that way.

`anti fmt` uses the first step of the compiler, which splits the text into words and signs, called tokens. It does not need the later steps, so it can also format a file with syntax errors. An ordinary comment stays between the same two tokens.

If you run the command twice, the second run changes nothing. `anti fmt` then prints no path, and `anti fmt --check` ends with exit status 0.

### What it costs

| What | Cost |
|---|---|
| Work | each file is split into tokens, and the new text is made in memory in one pass |
| Files that it writes | only files whose layout is different. They are overwritten. `--check` writes none |
| Programs that it starts, library files | none |
| Your program | has the same instructions. If a line moves, the line numbers in a stack trace and in the debug information change |

Use `anti fmt --check` in a script that must not change your files. `anti check` contains the same check, together with that of the front end.

In the source of the tool: `src/anti/fmt.c`.

## anti doc

### In short

`anti doc` makes documentation from the comments in your source code. People who use your package can then read what it offers, without its source code. You write a comment with `///` above a function or another item. The tool adds the signature.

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

The page for the module `celsius` has a heading `fahrenheit`, the signature of the function, and the two paragraphs of the comment. Only `pub` items are on the page.

In the comment, write what a caller needs to know, such as units, limits and what happens when the function fails. You do not have to describe the types, because the signature shows them.

Cost: nothing in your program. Each run of `anti doc` compiles every module of the project to a library file. It starts no tool of LLVM.

### Pages and options

`anti doc` writes one page for each module, and an index page with links to them. A comment that starts with `//!` at the top of a file describes the module. A comment that starts with `///` describes the item below it.

```sh
anti doc -o docs
```

```text
doc: 1 module into docs
```

The command writes `docs/index.html` and `docs/com.example.units.html`. This is the page of the module:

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

The page is plain HTML without any styling. It uses seven class names, so that you can add your own style: `doc`, `index`, `item`, `signature`, `code`, `fields` and `members`.

The tool makes the page from the checked module. This explains three details:

- The signature shows each type as you wrote it in the source code.
- If a word between backquotes is the name of an item in the module, it becomes a link to that item. The tool only compares the names, so the link can be wrong. In the comment of the function `feet`, `metres` means the parameter, but the link goes to the function `metres`.
- A code block marked `anti` in a doc comment becomes a `pre` element with the class `code`.

| Option | What it does |
|---|---|
| `-o <dir>` | the directory for the pages. Without it, this is `doc` in the build directory of `[layout]` |
| `--markdown` | writes Markdown in place of HTML. Each signature and each example is a code block marked `anti` |
| `<file.anti>`, `<file.antl>` | makes pages only for those modules. Without a file name, it does all modules of the project |

The tool makes the pages from the library files, because these describe everything that a module offers. If you give it a source file, it compiles that file to a library file first. For this it uses the same dependencies as `anti check`. `anti doc units.antl` therefore writes the same bytes as `anti doc` for the source file. You can also make the documentation of a package if you do not have its source code.

If a library file was made with `anti build --strip-docs`, it contains no text from the doc comments. A page made from it shows only the signatures.

A code block in a doc comment must have an end line. If it is missing, you get a warning, and the page is still written:

```text
anti: one.anti: warning: the doc comment of `one` holds a fence that nothing closes
```

In a Markdown page, the tool ends the code block at the end of the comment. The rest of the page is therefore still ordinary text.

### What it costs

| What | Cost |
|---|---|
| Work | every run reads and checks each source file and translates it to IR. For a page from an `.antl` file this is not needed |
| Files that it writes | one page for each module and the index. The library files are in `build/doc-work` |
| Programs that it starts | none, except to download a dependency |
| The library file | contains the text of every doc comment, unless you use `--strip-docs` |
| Your program | contains nothing of this |

In the source of the tool: `src/anti/doc.c`, and `src/antic/docpage.c` for the page of one module.

## anti license

### In short

A program that you give to others also contains code that you did not write, such as the runtime of Anti. A Linux program also contains a C library. Many licences require that you include their text. `anti` collects these texts for you. Every build writes them into the file `NOTICE.txt` next to the program, and also into the program itself.

```sh
anti license --from dist/macos-arm64/dev/hello
```

This list of packages and licence texts is called the notice. The command above prints it from any program made with Anti, even if you do not have the source code. When you give your program to others, include `NOTICE.txt`. If you publish a package, fill in `license` and `license_text` in its [manifest](#antitoml). The notice of every program that uses your package then contains your licence.

Cost: the program contains the bytes of these texts. That is 788 bytes for a small program on macOS. In a small program for Linux it is about 8 KB. Such a program also contains the licences of musl, its C library, and of mimalloc, which reserves its memory. The notice also contains the build id, which identifies the build. Stack traces use it.

### Commands and output

`anti license` prints licence notices. A notice starts with one line for each package, with its version and its licence. After that comes the text of each licence, once.

| Command | What it prints |
|---|---|
| `anti license` | the licence of antic, of anti, and of everything else in the Anti package |
| `anti license --project` | the packages in your program. The tool finds them in `anti.lock` and in the imports of modules that come with Anti. It builds the project first |
| `anti license --project --notice` | nothing. It writes that notice to `NOTICE.txt` in `dist/` |
| `anti license --from <binary>` | the notice inside a program or a shared library made with Anti |
| `anti license --from-archive <library>` | the licence in the package header of a static library made with `--lib static` |

These are the first lines that `anti license` prints:

```text
package antic 0.3.0 MIT
package anti 0.3.0 MIT
package anti.rt 0.3.0 0BSD
package apsl - APSL-2.0
package compiler-rt - Apache-2.0 WITH LLVM-exception
package glibc 2.35-0ubuntu3 LGPL-2.1-or-later
```

For `com.example.hello`, the output of `anti license --project` starts with these lines.

```text
package anti.rt 0.3.0 0BSD
package com.example.units 1.2.0 MIT
package anti 0.3.0 0BSD
package com.example.hello 0.1.0 
text for anti.rt anti
```

After the last line comes the text of the BSD Zero Clause License, which `anti.rt` and `anti` share. The manifest of `com.example.units` contains `license` but no `license_text`, so the notice has a line for the package and no text. The manifest of `com.example.hello` contains no licence, so its line ends after the version.

`anti build` writes the same notice to `NOTICE.txt` next to every program and every shared library. The program also contains it, as data with the name `anti_licenses`. `anti license --from dist/macos-arm64/dev/hello` reads it from the program and prints the same lines.

```sh
anti license --from-archive libgeometry.a
```

```text
package geometry 0.0.0 
```

This archive is the library from [chapter 17]({{% relref "17-c-interop" %}}). It was built with antic directly, without a version for the package. The header therefore contains the version `0.0.0` and no licence.

### What it costs

| What | Cost |
|---|---|
| Your program | contains one line for each package and the text of each licence once, in the part of its data that cannot be changed |
| `--project` | builds the project first. If nothing changed, that compiles nothing |
| `--from`, `--from-archive` | reads the file once. Nothing is compiled or started |

There is no option to leave the notice out of a program.

In the source of the tool: `src/anti/licensing.c`, and `src/antic/notice.c` for the notice that a build writes into a program.

## anti symbols

### In short

When a program fails on the computer of a user, it can print a stack trace, which shows the functions that were running. A release program does not contain the names of source files or line numbers. Its trace is therefore only a list of numbers. `anti build --release` stores the missing information in the file `hello-symbols.zip`. With `anti symbols` you combine the trace and this archive on your own computer.

```sh
anti symbols resolve trace.txt --symbols hello-symbols.zip
```

Keep the archive of every version that you give to users, but do not give the archive to them. An archive only works for traces of the same build. Every build has its own id, and the tool compares the ids.

Cost: nothing in the program, because the line numbers are in a separate file. The archive of `hello` has about 62 KB on macos-arm64.

### Commands and output

A release program contains no debug information, so the trace that it prints is a list of addresses. This is called a raw trace. `anti symbols` does two things. It keeps the symbols archives of all the programs that you deliver together in one file. It also turns a raw trace into names and line numbers. There are three commands.

| Command | What it does |
|---|---|
| `anti symbols inventory <dir> [--from <dir>] [--out <symbols.zip>]` | finds the programs in a directory and combines their archives into one |
| `anti symbols check <dir> [--symbols <symbols.zip>]...` | tells you for each program whether its symbols are present, missing, or stale, which means that they are from another build |
| `anti symbols resolve <trace.txt> --symbols <symbols.zip>...` | prints a raw trace with the function and the line of each address |

The first two commands look for programs in the directory `<dir>`. They recognize each one by its build id. This is a code of 64 hexadecimal digits in its notice. An archive belongs to a program if both have the same id.

The example uses a directory with two files: the program `tracer` and its archive `tracer-symbols.zip`.

```sh
anti symbols inventory . --out all.zip
```

```text
present ./tracer 34718ddb81a9babf1fb834873afead4b69879caa4366f7e16ed8458b99a382ed
wrote all.zip with 1 of 1 modules
```

The file `all.zip` contains the symbols of every program. Each one has its own directory in the archive, with the build id as its name. There is also an index.

```toml
# The symbols archives of one deployment, by build id. Each entry stands
# under a directory named after its id.

[[module]]
module = 'tracer'
id = '34718ddb81a9babf1fb834873afead4b69879caa4366f7e16ed8458b99a382ed'
version = '1.2.0'
source = './tracer-symbols.zip'
```

`anti symbols check` prints the same `present` line and ends with exit status 0. If you move the archive to another place, it prints `missing` and ends with exit status 1. You can then add `--symbols all.zip`. The command looks in that archive too, and the program is `present` again.

```text
missing ./tracer 34718ddb81a9babf1fb834873afead4b69879caa4366f7e16ed8458b99a382ed
```

The program prints a raw trace, which it gets from `StackTrace.text()`. A line that starts with `module` describes one program or library: its build id and the address where it was loaded. Each of the other lines describes one frame, which is one function call that had not finished. It contains the address, then the number of the module, and after the `+` the distance from the start of that module.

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

- The first frame now shows the function and the line. The tool found them in the debug information of the archive. In the source code, `capture` is called in the function `inner`, three calls below `main`. The release build copied the code of these functions into `main`. So the frame shows `main`, with the line where `capture` is called.
- The second frame is the `main` of the C runtime, which starts your program. It is listed in the map of the program, but there is no line number for it.
- The third frame is in `dyld`, a part of macOS. No archive has its build id, so the line does not change.

The tool uses only the distance from the start of a module, and not the address where the module was loaded. The trace can therefore come from another computer and another run.

There are two limits. `anti build` does not write a symbols archive for a shared library. For a Windows program, `resolve` does not change the frames, because it cannot read a PDB file.

### What it costs

| What | Cost |
|---|---|
| The release build | makes the debug information when it links, and `llvm-strip` then removes it from the program. On macOS, `dsymutil` collects it first |
| Your program | contains nothing for the archive. A stack trace prints the build id that is in the notice |
| `inventory`, `check` | read the files in the directory to find the programs and their ids, and then read their archives |
| `resolve` | reads the trace and each archive once. It starts no other program |

A dev build needs no archive, because it contains its own line numbers. `anti run` prints them in the reports of the memory checks.

In the source of the tool: `src/anti/syms.c`, with `src/anti/symmap.c` for the map and `src/anti/zip.c` for the archives.
