---
title: "How antic works"
description: "The steps in which the compiler turns your source code into an executable, how you can look at the result of each step, and what is in the finished file."
summary: "The steps from source code to executable, explained with one small program. The intermediate forms of the program, the difference between dev and release builds, the runtime that is part of every program, the contents of an executable, and how to read and make the excerpts of this manual."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 20
tags: [compilers, programming-languages]
keywords: [compiler passes, intermediate representation, LLVM, link-time optimization, runtime archive, dump options, keep-llvm]
---

You can write programs without reading this chapter, so skip it the first time.

A compiler turns the text that you write into instructions for a processor. This chapter shows how the compiler `antic` does that. It also shows which parts of your source code end up in the program, and which do not.

The chapter is useful when you want to know how much work a line of code causes. The later chapters show what the compiler makes of each feature, and they use the same forms and words that are explained here.

First read "The compiler in plain words". Then read the four sections from "Walk-through program" to "Machine code", and look at what happens to the function `area`. You can look up the other sections when you need them.

| You want to | Section |
|---|---|
| know what a compiler does, and learn the words for it | [The compiler in plain words](#the-compiler-in-plain-words) |
| find a step in the source code of antic | [All steps from source to executable](#all-steps-from-source-to-executable) |
| write comments, or know which names you cannot use | [Source text](#source-text) |
| follow one function through every step | [Walk-through program](#walk-through-program) |
| read the IR, the form that antic uses internally | [The IR of antic](#the-ir-of-antic) |
| read the text that antic gives to LLVM | [The LLVM module](#the-llvm-module) |
| read the instructions of the processor | [Machine code](#machine-code) |
| know what is different in a release build | [Dev and release builds](#dev-and-release-builds) and [Whole-program compilation and LTO](#whole-program-compilation-and-lto) |
| know what a program contains besides your own code | [The runtime archive and the allocator](#the-runtime-archive-and-the-allocator) and [Contents of an executable](#contents-of-an-executable) |
| know where a variable is stored while the program runs | [Where a value is stored](#where-a-value-is-stored) |
| read an excerpt in a later chapter, or make one yourself | [Reading the excerpts](#reading-the-excerpts) and [Printing these forms for your own program](#printing-these-forms-for-your-own-program) |

## The compiler in plain words

A processor does not know names, types or an `if`. It only knows small instructions, such as "multiply these two registers" or "continue at that address". A register is one of the few places inside the processor that can store a number.

The compiler does not go from your text to these instructions in one step. It works in stages, and each stage makes the program a little simpler. The last column of this table shows what happens to the line `return w * h;` in a function that multiplies two numbers.

| Stage | What happens | What `return w * h;` has become |
|---|---|---|
| Read | The compiler splits the text into words and signs. It then puts them in a tree that shows which part belongs to which | a `return` with a multiplication below it |
| Check | The compiler looks up every name and determines the type of every expression. It reports mistakes in your program | a multiplication of two `int` values with an `int` as its result |
| Translate | The compiler turns the tree into a list of small steps. The list is the same for every type of computer | multiply, check for overflow, return |
| Shrink | The compiler removes steps that have no effect and functions that are never called | the same steps, if the function is called |
| Write machine code | The tools of LLVM turn the steps into instructions for one type of processor | `imulq`, a jump in case of overflow, `retq` |
| Link | The instructions are combined with the runtime into one file that the operating system can start | a part of the executable |

Two things in this table are useful to know when you write programs:

- Every message with a line and a column comes from the first two stages. At that moment the compiler has not made any code yet.
- A comment, a longer name or a type that you write out does not make your program slower. The later stages only see the list of steps.

You will find these words again in the sections "How the compiler implements it" of the other chapters:

| Word | Meaning |
|---|---|
| IR | Intermediate representation. This is the list of small steps, a form between your source code and the machine code |
| Block | A group of steps that are always done one after the other, from the first to the last. The last step is a jump to another block, a branch or a return. A branch is a jump that depends on a condition |
| Frame | The memory that a function uses during one call. It contains the local variables, and is free again when the function returns |
| Slot | The place of one local variable in the frame |
| Load, store | To load is to read a value from memory into a register. To store is to write it to memory |
| Inlining | Replacing a call by the code of the function that is called, so that there is no call any more |
| Runtime | The C functions that are part of every Anti program. They start the program, print messages of failed checks, write output and manage threads |
| Object | A file with the machine code of one part of a program, before the parts are linked |
| LTO | Link-time optimization. The program and the runtime are optimized together, as one piece of code |

## All steps from source to executable

The table above is a simplified one. This section has the complete list of steps, with the place of each step in the source code of the compiler. Such a step is also called a pass. You only need this section if you want to read or change the compiler itself.

antic is a program written in C11. It turns one Anti source file into an executable in thirteen steps. For the last steps it uses LLVM, a set of tools for making machine code that many compilers use. antic writes the program as text in the language of LLVM, which is called LLVM IR. It then runs the tools `opt`, `llc` and `lld`, which are in the package of Anti. antic is not linked with a library of LLVM, and does not use any tool that is installed on your computer.

The later chapters show the result of three of these steps: the IR of antic, the LLVM module and the machine code.

The table lists the steps in the order in which they run. In `src/antic/driver.c`, the function `compile` does the first steps, up to the checker. `back_end` and `llvm_back_end` do the steps that work with the IR. `run`, which is called by `driver_run`, starts the tools and the linker.

| Step | Reads | Writes | Source |
|---|---|---|---|
| Lexer | the bytes of the source file | tokens: the separate words and signs | `lexer_lex` in `src/antic/lexer.c` |
| Parser | the tokens | the syntax tree | `parser_parse` in `src/antic/parser.c` and the six `parser_*.c` files |
| Library loading | the `import` lines | the public declarations and the IR of each imported module | `driver_find_libraries` and `driver_load_libraries` in `src/antic/driver_search.c` |
| Checker | the tree and the declarations of the imported modules | the checked tree, with a type for every expression | `sema_check` in `src/antic/sema.c` and the `sema_*.c` files |
| Lowering, which translates the tree into steps | the checked tree | the IR of antic | `lower_module` in `src/antic/lower.c` and the `lower_*.c` files |
| Whole-program pass | the IR of all modules | direct calls, the types for `anti.json` and the tables that the runtime reads | `whole_program` in `src/antic/whole.c`, with `src/antic/whole_shapes.c` and `src/antic/whole_tables.c` |
| Dropped failures | the IR | the IR without the checks and assertions that this kind of build leaves out | `optimize_drop_failures` in `src/antic/optimize.c` |
| Optimizer of antic | the IR | a smaller IR, without functions that are never used | `optimize_program` and `optimize_module` in `src/antic/optimize.c` |
| Layout | the IR and the target | the IR with a number for every size and offset. An offset is the distance from the start of a value to one of its fields | `layout_init`, `layout_data` and `layout_resolve` in `src/antic/layout.c` |
| LLVM text | the IR | one LLVM module as text | `llvm_emit_module` in `src/antic/llvm_emit.c`, with `llvm_emit_function.c`, `llvm_emit_call.c`, `llvm_emit_facts.c` and `llvm_emit_nan.c` next to it, `src/antic/abi.c` and `src/antic/llvm_target.c` |
| `opt`, the optimizer of LLVM | the LLVM text | bitcode, the binary form of LLVM IR. This step only runs in release mode. The passes are `lto-pre-link<O3>` by default, and `default<O3>` in a build without LTO | `run_opt` and `run_lto` in `src/antic/llvm_run.c` |
| `llc`, which makes machine code | the text or the bitcode | the object file, or readable assembly with the option `-S`. In a build with LTO this step does not run, because `lld` makes the machine code | `llvm_run` in `src/antic/llvm_run.c` |
| Link | the object file and the runtime archive | the executable | `driver_link_program` in `src/antic/driver_link.c` and `src/antic/linker.c` |

Some details of these steps are not in the table.

The checker also does a safety check. A mistake that a safety check finds is an error in every build. A warning is different: a dev build prints it, and a release build treats it as an error. You can turn off a warning with `allow(name, "reason")`. There is one safety check:

| Name | Kind | What it finds | Source |
|---|---|---|---|
| `escaping-local` | safety check | a pointer or other reference to a local variable or parameter that would still exist after the variable is gone | `src/antic/sema_escape.c` |

It runs for each function after the body of the function is checked, at the end of `sema_check_function` in `src/antic/sema_stmt.c`. `src/antic/warnings.c` has one table with the names of all these checks. [Chapter 6]({{% relref "06-errors" %}}) explains how to use `allow`. Each check is described in the chapter about the feature that it checks.

A build with `--memory-checks` has one extra step after the layout, `memcheck_function` in `src/antic/memcheck.c`. [Chapter 12]({{% relref "12-memory" %}}) describes these checks.

The compiler only keeps the `tests` block of a file if you use the option `--tests`. Every other build removes the block directly after parsing, in `drop_test_blocks` of `src/antic/driver.c`.

A generic function or class works with more than one type. The checker makes a separate copy of it for each combination of types that the module uses. Then `sema_strip_generics` removes the generic version. The steps after the checker therefore only see normal functions and classes.

A library file, `<module>.antl`, contains the public declarations of a module and its IR. With `antic -c`, antic checks the module, translates it to IR, writes the library file and stops. The standard library also consists of library files, one for each module, in the directory `std/` of the runtime archive. For example, a program that imports `anti.io` reads `std/anti/io.antl`, and gets the IR of `anti.io` from it.

## Source text

### In short

A source file is a text file in UTF-8, the most common encoding for text. In names you can use the letters a to z and A to Z, digits and `_`. In texts and comments you can use letters of any language.

A comment that starts with `//` is a note for people who read the source code. A comment that starts with `///` is a doc comment. It describes the declaration below it, for the people who use that declaration.

```anti
//! name: parcel
//! The price of sending a parcel.
import anti.io;

/// The cents for a parcel of `grams`. A kilo that has begun counts whole.
pub fn postage(grams: int) -> int
{
	// 999 more grams push any started kilo over the edge.
	let kilos = (grams + 999) / 1000;
	return 350 + kilos * 120;
}

fn main() -> int
{
	io.println(f"café parcel: {postage(1200)} cents");
	return 0;
}
```

```text output
café parcel: 590 cents
```

The command `anti doc` makes a page with documentation. The text after `///` appears on that page, below the declaration of `postage`. Somebody who wants to use `postage` can read this page and does not have to look at the source code. The comment after `//` only exists in the source file.

Use a doc comment to tell what a caller must know. Use a normal comment to explain why a line is written the way it is.

Cost: comments cost nothing in the program, because they are not part of the machine code. A library file contains its doc comments, unless you use the option `--strip-docs`.

### Compared with Java, C and C++

Java reads source code as Unicode and accepts letters of any alphabet in a name. In C and C++, the compiler determines which encoding it expects and which letters a name can contain.

All three languages have `//` and `/* */` comments. In none of them can you put a `/* */` comment inside another one. Java has Javadoc, which makes documentation from `/** */` comments. For C and C++ you need a separate tool, such as Doxygen.

### All the rules

The compiler reads the source as UTF-8. Some editors write a byte order mark at the start of a file, which is a few invisible bytes. The compiler skips these bytes, and does not count them in the position that a message shows.

A name consists of ASCII letters, digits and `_`, and cannot start with a digit. ASCII letters are the letters a to z and A to Z, without accents. Other characters can only be used in literals and in comments. A literal is a value that you write in the source code, such as `"café"`.

Windows ends a line with two characters, CR and LF. Other systems use only LF. If a literal contains a line end of Windows, the compiler reads it as LF. The text in your program is therefore the same, no matter on which system you saved the file.

A NUL byte is a byte with the value 0. It is not allowed in a name, in the code or in the text of a `str` literal. It is allowed in a byte literal and in a comment.

A `//` comment continues to the end of the line. A `/* */` comment ends at the first `*/`, so you cannot put one inside another. Doc comments have forms of their own:

| On one line | As a block | What it describes |
|---|---|---|
| `///` | `/** */` | the next declaration |
| `//!` | `/*! */` | the module |

Doc comments are part of the documentation that `anti doc` writes. Three forms look like a doc comment, but are normal comments: `////`, `/**/` and a comment that starts with `/***`.

```anti
//! name: source
/*! The squares of the program. */

/// The area of a square of side `n`.
pub fn area(n: int) -> int { return n * n; }

/** The perimeter of a square of side `n`. */
pub fn perimeter(n: int) -> int { return 4 * n; }

// The side of the test square.
fn side() -> int { return 2; }

//// An ordinary comment.
```

These 41 words are keywords. They have a fixed meaning, so you cannot use them as a name: `abstract alloc as assert break catch class concrete const continue defer delete do else enum export extern fail false fn for if implements import in inherits interface let none pub return self size_of struct switch tests true try union while yield`.

For example, this does not compile, because `class` is a keyword:

```anti refused
//! error: expected identifier
let class = 1;
```

The names of types, such as `int`, are not keywords. They are normal names that are declared in the module `anti.lang`. Every module can use the names of `anti.lang` without importing it. You still cannot declare something with the name of a type. The types of C are in the module `anti.c`, so you write for example `c.int`.

```anti refused
//! error: `int` is a type name of `anti.lang`
let int = 1;
```

Some words are only keywords in one particular place. Everywhere else you can use them as a name. `packed`, `align`, `by`, `own`, `keep`, `operator`, `allow`, `super` and `worker` are such words. Others are `fatal` after `catch`, `may fail` after the parameters and result of a function, `never` after `->`, and `link framework` at the top level of a module. The section "Reserved words" in `docs/anti-syntax-overview.md` lists all of them, with the place where they are a keyword.

Two mistakes have a message of their own. If you write `null`, as in C, the message tells you to write `none`. If you use a letter outside ASCII in a name, the message shows you where it is.

```anti refused
//! error: `null` is no word of Anti, write `none`
let p: ?*int = null;
```

```anti refused
//! error: a character outside ASCII stands in a literal or a comment alone
let größe = 1;
```

### How the compiler implements it

Only the first step of the compiler, the lexer, reads the text of the source file. It goes through the bytes once, from the first to the last, and makes a list of tokens for the parser. A token is one word or one sign.

Normal comments, spaces and empty lines do not become tokens, so the parser never sees them. A doc comment becomes one token of the kind `doc`. The parser connects it to the declaration after it. For `//!` and `/*! */` it connects the comment to the module. No comment is included in the IR, in the LLVM module or in the program.

If you want to describe a field or a function of a class, put the doc comment inside the class:

```anti
//! name: notes
pub class Square
{
	/// The side, in metres.
	pub side: int = 1,

	/// The area, in square metres.
	pub fn area(self) -> int
	{
		// The product of the two sides.
		return self.side * self.side;
	}
}
```

The option `--dump-tokens` prints the tokens. This is a part of the result for the program above. Each line shows the line number and the column, the kind of token and its text. A line with `...` means that some lines are left out.

```tokens excerpt=notes target=linux-x86_64 mode=release
5:2   doc      /// The side, in metres.
6:2   keyword  pub
6:6   ident    side
...
8:2   doc      /// The area, in square metres.
9:2   keyword  pub
9:6   keyword  fn
9:9   ident    area
...
10:2  symbol   {
12:3  keyword  return
```

- The doc comment of `side` is one token of the kind `doc`, which contains the whole comment. The same is true for the doc comment of `area`.
- `pub` and `fn` are keywords. `side` and `area` are names, which are called `ident` here, short for identifier.
- The normal comment `// The product of the two sides.` is on line 11. It did not become a token. For that reason the `{` of line 10 is followed directly by the `return` of line 12.

The library file of a module contains the text of the `///` and `//!` comments, and `anti doc` reads it from there to write its pages. `antic -c --strip-docs` writes a library file without these texts.

In the source of the compiler: `lexer_lex`, `skip_trivia`, `doc_marker` and `word_kind` in `src/antic/lexer.c`. `parser_doc_before` in `src/antic/parser.c` connects a doc comment to its declaration, and `put_doc` in `src/antic/antl_write.c` writes the text into the library file.

### What it costs

| What | Dev | Release |
|---|---|---|
| Comments and doc comments in the program | no bytes and no instructions | the same |
| Memory while the program runs | none. A comment is not a value, so there is nothing to measure with `size_of` | none |
| Memory reserved on the heap, calls to the runtime, atomic operations, locks, checks | none | none |
| Size of the library file | it contains the text of every `///` and `//!` comment. The file of `com.example.units` in [chapter 18]({{% relref "18-the-tool#library-files" %}}) is 903 bytes, or 739 bytes with `--strip-docs` | the same |
| Time to compile | the lexer reads the bytes once | the same |

No kind of comment costs anything in the program, so choose the kind by who has to read it:

- Use `///` and `//!` for people who use your library. The text appears on the pages of `anti doc`, and is part of the library file that you distribute.
- Use `//` and `/* */` for people who read your source code. The text does not appear on any page.

### What to watch out for

For a Java programmer:

- A name can only contain ASCII letters, digits and `_`. You cannot use the name `größe`. You can use such letters in literals and comments.
- `/** */` describes the next declaration, as in Java, and `///` does the same. `//!` describes the module. There are no tags such as `@param`.
- Anti has no `null`. An empty pointer has the value `none`.

For a C programmer:

- There is no preprocessor. `#define X 1` gives the error `` unexpected character `#` ``. Use `const` for a constant.
- A `str` literal cannot contain a NUL byte, or a `\xHH` with a value above `\x7F`. A byte literal can contain both.
- If a literal contains a line end of Windows, CR LF, it is read as LF. A file that was saved on Windows therefore gives the same text.

For a C++ programmer:

- Words such as `by` and `own` are only keywords in the place where they have a meaning. You can for example call a variable `own`.
- In a raw text, `r"..."`, a backslash is a normal character. In `#"..."#` you can use quotes inside the text.

## Walk-through program

The next sections follow one small program through all steps of the compiler. Look for the function `area` in each excerpt. It does one multiplication, and you see what this multiplication becomes.

When you run the program without arguments, it prints one line. `args` then contains only the name of the program, so `args.len` is 1, and 1 times 7 is 7.

```anti
//! name: walk
import anti.io;

fn area(w: int, h: int) -> int
{
	return w * h;
}

fn main(args: []str) -> int
{
	if area(args.len, 7) == 7 {
		io.println("one argument");
	}
	return 0;
}
```

```text output
one argument
```

### Tokens

The command `antic --dump-tokens walk.anti` prints the tokens and stops. Each line of the output is one token. It shows the line and the column, the kind of token and the text. These are the first six tokens of line 4, where `area` is declared:

```tokens excerpt=walk target=linux-x86_64 mode=release
4:1   keyword  fn
4:4   ident    area
4:8   symbol   (
4:9   ident    w
4:10  symbol   :
4:12  ident    int
```

`int` is shown as `ident`, because the names of types are normal names. A later step, the checker, finds out what `int` is. A `//` comment does not appear in this list. A `///` comment appears as one token of the kind `doc`.

### Syntax tree

The parser turns the list of tokens into a tree. The option `--dump-ast` prints this tree, with one part of the program on each line. The parts that belong to a line are indented below it. This is `area`:

```ast excerpt=walk target=linux-x86_64 mode=release
function area
  param w
    type int
  param h
    type int
  result
    type int
  block
    return_stmt
      multiplicative *
        ident w
        ident h
```

Read it from the top. The function `area` has two parameters `w` and `h`, a result and a block. The block contains a `return`, and the `return` contains a multiplication of `w` and `h`.

At this moment the compiler only knows the names. It does not know yet that `ident w` is the parameter `w`.

### Checked tree

The checker looks up the names and determines the types. The option `--dump-types` prints the same tree after this step. The second column shows the type of every declaration and every expression.

```types excerpt=walk target=linux-x86_64 mode=release
function area              fn(int, int) -> int
  param w                  int
    type int
  param h                  int
    type int
  result
    type int
  block
    return_stmt
      multiplicative *     int
        ident w            int
        ident h            int
```

Every expression now has exactly one type. If you leave out the type of a variable, the checker determines it here. The later steps never choose a type.

## The IR of antic

The IR is the program as a list of small steps. Each line does one thing: it multiplies, loads, stores, compares, calls a function or jumps to another place. If you want to know how much work a feature causes, look at this list and count the lines that load, store and call.

Two kinds of names appear in the IR. `%0` and `%1` are values, and `b0` and `b1` are blocks.

Most steps use one or two values and produce one new value. Every value has a type:

- `i8`, `i16`, `i32` and `i64` are whole numbers of 8 to 64 bits. A `bool` is an `i8` and a `char` is an `i32`. An `int` is an `i64` on all six targets.
- `f32` and `f64` are floating point numbers.
- `ptr` is a pointer.

The type does not say if a number can be negative. The operation does. For example, `sdiv` divides signed numbers and `udiv` divides unsigned numbers.

If you know other compilers: this is typed three-address code in basic blocks. It is not in SSA form, in which each value is assigned only once. A temporary value such as `%2` can be assigned more than once.

The option `--dump-ir` prints the IR directly after it was made. This is `area`, and the start of `main`:

```ir excerpt=walk target=linux-x86_64 mode=release
fn walk.area(%0: i64, %1: i64) -> i64 {
b0:
    %2 = mulov nsw i64 %0, %1
    branchov %2, b1, b2
b1:
    %3 = addr @walk.0
    call void @anti_rt_check_failed(%3, 27, 1, %0, %1)
    unreachable
b2:
    ret i64 %2
}
fn walk.main(%0: agg []str) -> i64 {
b0:
    %5 = slot str
    %9 = slot anti.lang.Format
    %1 = ptradd inbounds %0, offset_of []str.len
    %2 = load i64 %1 !type i64
    %3 = call i64 @walk.area(%2, 7)
    %4 = eq i8 %3, 7
    branch %4, b1, b2
```

A function has the name of its module and its own name, so `area` is `walk.area`. On Linux the function has this same name in the object file. On macOS the object file adds a `_` before it. On Windows the LLVM module uses the name `_A4walk_area`.

The function `area` has three blocks:

- `b0` multiplies the two parameters `%0` and `%1`. `mulov` also remembers if the result was too large or too small for an `i64`. This is called an overflow. `branchov` uses this information: it jumps to `b1` if there was an overflow, and to `b2` if not.
- `b1` runs only after an overflow. It calls `anti_rt_check_failed` of `src/rt/check.c`, which prints a message and stops the program. The arguments are a text, its length of 27 bytes, the kind of check and the two numbers. The text is stored as `walk.0`. It consists of a description of the check, a zero byte and the place in the source: the file, the line and the column. `unreachable` says that the program never continues after this call.
- `b2` returns the result.

This check is in the IR of every build. The same is true for the checks of an index and of a division, and for an `assert`. A later step, after the whole-program pass, removes the checks that a release build does not have. For `walk`, the IR of a dev build and of a release build are exactly the same at this moment.

In general there are three things that are different in the IR of a dev build:

- A class has a table with the addresses of its functions. Before a dev build uses such a table for a call, it checks the pointer to the table. `lower_load_table` in `src/antic/lower_expr.c` adds this check.
- Before `with` takes a lock, a dev build tells the runtime the name of the lock and the line. `lower_lock_place` in `src/antic/lower_check.c` adds this.
- In the table of a class, the place of an abstract function contains a function that reports the mistake. This is `anti_rt_abstract_check_failed` in a dev build and `anti_rt_abstract_called` in a release build. `src/antic/lower_desc.c` writes this table.

Now look at `main`. Its parameter `%0` has the type `agg []str`. `agg` is short for aggregate, a value that consists of more than one part. Such a value is passed as a pointer in the IR. A `[]str` consists of a pointer and a length, like the struct `{ ptr: ptr, len: i64 }`. To read `args.len`, the program needs two steps. `ptradd` calculates the address of the field `len`, and `load` reads the value.

The IR does not contain the offset of the field as a number, but as the name `offset_of []str.len`. The IR contains no sizes, offsets or alignments at all, because they can be different for each target. An alignment is a number that the address of a value must be a multiple of. Since these numbers are left out, the IR of a module is the same for every target, and one library file works for all six. Right before antic writes the LLVM text, `src/antic/layout.c` calculates the numbers for the target and fills them in.

The two lines with `slot` reserve memory in the frame of `main`. This memory is for the text that `main` passes to `io.println`. `%5` is the `str`. `%9` is a `Format`, because the parameter of `println` has the type `anti.lang.Format`. A `Format` describes a text that will be written later. It contains the address of a function that writes the text, and a pointer to the data for that function.

Block `b1` fills these two slots and makes the call:

```ir excerpt=walk target=linux-x86_64 mode=release
b1:
    %6 = addr @walk.1
    store ptr %6, %5
    %7 = ptradd %5, offset_of str.len
    store i64 12, %7
    %8 = addr @anti.lang.Format.held
    store ptr %8, %9
    %10 = ptradd %9, offset_of anti.lang.Format.context
    store ptr %5, %10
    call void @anti.io.println(%9)
    jump b2
```

- The first `store` writes the address of the text into the `str`, and the second writes its length, 12.
- The third `store` writes the address of the function `Format.held` into the `Format`. `Format.held` is a function that writes a `str`. The fourth writes the address of the `str`.
- `call` calls `io.println` with the address of the `Format`.

A `str` consists of a pointer and a length, and has no zero byte at the end as in C. A `Format` consists of two pointers. In the IR both are passed as the address of a slot. The LLVM text passes them in the way that C uses on the target for a struct of this size. On five targets, the two parts are passed in two registers. On windows-x86_64 the program makes a copy and passes its address. C does this there for every struct whose size is not 1, 2, 4 or 8 bytes.

The option `--dump-opt` prints the IR after the whole-program pass and the optimizer of antic. This optimizer does the following:

- It calculates expressions with constants in advance.
- It removes copies that are not needed.
- It replaces short groups of steps by better ones.
- It removes steps whose result is not used.
- It removes every function and every global value that `main` does not use, directly or through other functions.

For `walk`, these functions are left: `walk.area`, `walk.main`, `anti.io.println`, the class `anti.io.Line` in which `println` collects the text of a line, and the functions of `anti.lang` that write a text into it. The functions `anti.io.print`, `anti.io.eprint`, `anti.io.eprintln` and `anti.io.exit` are gone, because this program does not use them.

```opt excerpt=walk target=linux-x86_64 mode=release
fn walk.area(%0: i64, %1: i64) -> i64 {
b0:
    %2 = mulov nsw i64 %0, %1
    branchov %2, b1, b2
```

The output of `--dump-opt` contains the checks in both kinds of build, because this option skips the step that removes them. The LLVM text is the first output in which you see that a release build has no checks.

## The LLVM module

LLVM is a set of tools that many compilers use. It reads a program in its own language, LLVM IR, optimizes it and makes machine code. antic writes your program in this language. A program in this form is called a module, but it has nothing to do with the modules of Anti.

Read the LLVM text if you want to know which checks a build contains, or what the optimizer removed.

antic writes one file with LLVM text each time it runs. The function `llvm_emit_module` translates the IR of antic into it. Each temporary value of the IR gets its own place in memory, made with `alloca` in the first block of the function. When the value is assigned, the program stores it there. When the value is used, the program loads it. In a release build, the passes `sroa` and `mem2reg` of `opt` change this into the SSA form that LLVM needs to optimize well. The blocks keep the names that they have in the IR, such as `b1`.

This is `area` in a dev build, as `llc` receives it:

```llvm excerpt=walk target=linux-x86_64 mode=dev
define hidden noundef i64 @walk.area(i64 noundef %p0, i64 noundef %p1) #0 {
b0:
  %t0 = alloca i64, align 8
...
  %v0 = load i64, ptr %t0, align 8
  %v1 = load i64, ptr %t1, align 8
  %v2 = call { i64, i1 } @llvm.smul.with.overflow.i64(i64 %v0, i64 %v1)
  %v3 = mul nsw i64 %v0, %v1
  %v4 = extractvalue { i64, i1 } %v2, 1
  store i64 %v3, ptr %t2, align 8
  br i1 %v4, label %b1, label %b2, !prof !3
...
  call void (ptr, i64, i32, i64, i64) @anti_rt_check_failed(ptr %v5, i64 27, i32 1, i64 %v6, i64 %v7)
  unreachable
...
b2:
  %v8 = load i64, ptr %t2, align 8
  ret i64 %v8
}
```

This is what the lines do:

- `define hidden` makes `area` visible to the linker, because in a dev build another object file may call it. `hidden` means that a shared library does not offer the function to other programs.
- `noundef` promises LLVM that the parameters and the result always have a defined value.
- `%t0 = alloca` reserves the slot of a temporary value. The parameters `%p0` and `%p1` are stored in `%t0` and `%t1`. `%v0` and `%v1` are the values that are loaded from there.
- `llvm.smul.with.overflow.i64` is the `mulov` of the IR. It returns the product and one bit that says if there was an overflow.
- `mul nsw` calculates the product again, as the value of the expression. `nsw` promises that there is no overflow. This is true, because the program does not use the value after an overflow. `llc` combines both lines into one multiplication.
- `extractvalue ... 1` reads the overflow bit. `br` jumps to `b1` if the bit is set, and to `b2` if not. `!prof !3` says that the jump to `b1` almost never happens, so `llc` puts that code after the `return`.
- `anti_rt_check_failed` stops the program and never returns. For that reason `unreachable` comes after the call.
- `b2` loads the product and returns it.

In a release build, the module contains the whole program, and `opt` has already optimized it. This is `main`, as `llc` receives it. The module contains no `area` and no `anti.io.println` any more, because `opt` has inlined both.

```llvm excerpt=walk target=linux-x86_64 mode=release
define internal noundef i64 @walk.main(i64 %p0.0, i64 %p0.1) #0 {
b0:
  %s1.i = alloca [272 x i8], align 8
  %v8 = icmp eq i64 %p0.1, 1
...
  store i32 1, ptr %s1.i, align 8
...
  store i64 13, ptr %v3.i, align 8, !tbaa !3
  call void @anti_rt_write(i32 1, ptr nonnull %v6.i, i64 13)
...
  br label %b2
...
  ret i64 0
}
```

- `define internal` hides `main` from the linker. In a release build every function is internal, unless you declare it with `export fn`. `opt` then knows that no other code can call the function, so it may inline or remove it.
- `%p0.0` and `%p0.1` are the pointer and the length of `args`. The rules for calls on Linux, the System V convention, pass a struct of 16 bytes in two registers. `abi_classify` in `src/antic/abi.c` splits the parameter in two.
- `icmp eq i64 %p0.1, 1` is all that is left of the condition `area(args.len, 7) == 7`. A release build has no overflow check, so the product is a normal `mul`, which wraps when it becomes too large. `opt` inlined `area`, and then replaced `len * 7 == 7` by `len == 1`, which gives the same answer.
- `%s1.i` is the `Line` of `io.println`, now in the frame of `main`. It contains the number 1, which stands for the standard output, the number of bytes, and space for 256 bytes. `opt` already knew the text, so the program stores the 13 bytes of the line as constants. The thirteenth byte is the end of the line. No heap memory is reserved.
- `call void @anti_rt_write` writes the whole line at once. This is a function in `src/rt/io.c`.

The runtime starts your program through the name `anti.rt.main`, which is a second name for the `main` of your program. This `main` is marked with `noinline` and is listed in `llvm.compiler.used`. It therefore stays a separate function, and you can recognize it in a stack trace.

The type of processor is part of the attributes of each function, for example `"target-cpu"="x86-64-v3"`. antic does not pass it to `opt` and `llc` on the command line, so the text of the module determines everything about the code.

## Machine code

Machine code is what the processor runs. In the excerpts below, each line is one instruction. This form gives the best answer to the question how much work a line of code causes. Every line is work. After a `call`, or a jump back to an earlier line, more work follows.

Words that start with `%`, such as `%rdi`, are registers of a processor of the type x86_64. On arm64, registers have names such as `x0`.

`llc` makes an object file from the LLVM module. The excerpts of the kind `asm` in this manual show the output of `llvm-objdump -d` for that file. This is `area` in a dev build for linux-x86_64:

```asm excerpt=walk target=linux-x86_64 mode=dev
<walk.area>:
pushq %rbp
movq %rsp, %rbp
subq $0x20, %rsp
movq %rdi, -0x18(%rbp)
movq %rsi, -0x10(%rbp)
imulq %rsi, %rdi
movq %rdi, -0x8(%rbp)
jo 0x24 <walk.area+0x24>
movq -0x8(%rbp), %rax
addq $0x20, %rsp
popq %rbp
retq
```

From top to bottom:

- `pushq %rbp` and `movq %rsp, %rbp` make the frame record. It connects the frame to the frame of the caller, so that a stack trace can follow the calls. On Linux and macOS, every function that calls another function has one. The attribute `"frame-pointer"="non-leaf"` asks for this.
- `subq $0x20, %rsp` reserves 32 bytes on the stack for the four slots. The stack is the memory in which the frames are stored.
- The two parameters `w` and `h` arrive in the registers `rdi` and `rsi`. The next two `movq` lines store them in their slots.
- `imulq` multiplies. If there is an overflow, the processor sets a flag, a bit that later instructions can test.
- The next `movq` stores the product in its slot. `jo` means "jump if overflow". It jumps to the code at `0x24`, which reports the mistake.
- Without an overflow, the program loads the product into `rax`, the register for the result. It then frees the frame and returns with `retq`.

A dev build runs `llc` with `-O1`, and does not run `opt` before it. For that reason the temporary values stay in memory, and no function is inlined.

On x86_64 the overflow check of a multiplication costs one instruction, `jo`. A processor of the type arm64 has no overflow flag for a multiplication. There the multiplication and its check take four instructions together:

```asm excerpt=walk target=linux-arm64 mode=dev
smulh x8, x0, x1
...
mul x9, x0, x1
cmp x8, x9, asr #63
...
b.ne 0x34 <walk.area+0x34>
```

`mul` calculates the lower 64 bits of the product, and `smulh` the upper 64 bits. If the product fits in 64 bits, all upper bits are equal to the sign bit of the lower half. `cmp x8, x9, asr #63` compares them, and `b.ne` jumps if they are different.

This is `main` in a release build for linux-x86_64:

```asm excerpt=walk target=linux-x86_64 mode=release
<walk.main>:
cmpq $0x1, %rsi
jne 0xa5 <walk.main+0xa5>
pushq %rbp
movq %rsp, %rbp
subq $0x110, %rsp
...
movl $0x1, -0x110(%rbp)
...
leaq -0x100(%rbp), %rsi
...
movl $0xd, %edx
movl $0x1, %edi
...
callq 0x9d <walk.main+0x9d>
addq $0x110, %rsp
popq %rbp
xorl %eax, %eax
retq
```

- `cmpq $0x1, %rsi` compares the length of `args` with 1. If it is not equal, `jne` jumps over all the code that prints.
- `subq $0x110, %rsp` reserves the frame, which contains the `Line`. This happens only if the program is going to print.
- The lines that are left out set the `Line` to zero and store the text in it.
- The call needs three values. `edi` contains 1, for the standard output. `rsi` contains the address of the text, and `edx` its length.
- `callq` calls `anti_rt_write`. The excerpt shows another address, because the linker has not filled in the right one yet. `llvm-objdump -d` does not show which function belongs in such a place.
- `xorl %eax, %eax` sets the result to 0. This is the `return 0`.

## Dev and release builds

antic can build a program in two ways. A dev build keeps all checks. It compiles each module separately, so after a change it only has to compile the modules that changed. A release build removes the checks. It compiles all modules together, so that the optimizer can see every call.

`antic` makes a release build, unless you use `--dev`. `anti build` makes a dev build, unless you use `--release`.

| | Dev | Release |
|---|---|---|
| What is compiled together | one module for each object file, and the object files are linked | the whole program in one LLVM module |
| Checks of a dev build | kept | removed |
| `assert` | kept | removed |
| Visibility of a function to the linker | `hidden`. On Windows it is global, because the object files of Windows, COFF, have no hidden names | `internal` |
| `opt` | does not run | `lto-pre-link<O3>` by default, `default<O3>` without LTO. The inline threshold, which limits the size of functions that are inlined, is 225 in both |
| `llc` | `-O1` | `-O2`. With LTO it does not run |
| LTO with the runtime | none | full. With `--lto none` there is none |
| Warnings | are printed | are errors |

The most common checks of a dev build are the overflow check of `+`, `-` and `*`, and the check of an index. A division, a shift and a conversion to a smaller type each have a check too. The later chapters describe the others.

The kind of build of your program also counts for the libraries that it uses. A library file contains all checks. If you make a release build of your program, the checks in the libraries are removed as well.

Without a check, the result of a wrong calculation is still defined. A signed `+`, `-` or `*` that overflows wraps, so it continues at the other end of the range. A division by zero gives 0. A shift by too many bits uses the remainder after dividing the number of bits by the width of the type. [Chapter 3]({{% relref "03-values" %}}) shows examples.

In the source of the compiler: `back_end` in `src/antic/driver.c` decides which checks and assertions are kept.

## Whole-program compilation and LTO

Many compilers read one file at a time. Such a compiler must assume that another file may call a function or add a class. In a release build, antic reads the whole program at once. It can then see all calls. It can replace a call by the code of the function, and remove a function that is never called. The disadvantage is that every release build compiles the whole program again.

antic starts with the module that you name on the command line. It adds the IR of every library file that the module imports, and of the modules that those import. The whole-program pass and the optimizer of antic then see every function and every class.

The whole-program pass does three things:

- A call through the table of a class normally looks up the function while the program runs. If only one function is possible, the pass replaces this by a direct call. See [chapter 9]({{% relref "09-classes" %}}).
- It makes the list of types that `json.read` can create. See [chapter 24]({{% relref "24-json" %}}).
- Sometimes two copies of a generic function have exactly the same code. The pass keeps only one of them. See [chapter 10]({{% relref "10-generics" %}}).

In a dev build, this pass only runs for the module that contains `main`, when that module is linked.

A release build also uses full LTO, link-time optimization. LLVM then optimizes your program and the runtime together:

1. `opt` runs the passes `lto-pre-link<O3>` and writes the object file as bitcode instead of machine code.
2. `lld` reads this bitcode and the runtime. The package of Anti also contains the runtime as bitcode, in `lib/<target>/<level>/bitcode/full/`.
3. LLVM optimizes both as one module, with `--lto-O3`. It can now even inline a function of the runtime, such as `anti_rt_write`, into your program.

You can turn off LTO in a release build with `--lto none`. antic then runs `opt` with `default<O3>` and writes `<output>.bc`. It runs `llc -O2` on that file and links the object files.

Some builds cannot use LTO:

- With `--dev`, `-S`, `-c`, `--lib` or `--linker platform`, antic does not accept the option `--lto full`. These builds link object files, or they do not link at all. They do accept `--lto none`, which changes nothing for them.
- A build with `--memory-checks` links object files, unless you add `--lto full`. On macOS it does not accept `--lto full`.

In the source of the compiler: `lto_mode` and `lto_usable` in `src/antic/driver.c` contain these rules.

In every build, the linker removes functions and data that the program never uses. The option for this is `--gc-sections`, `-dead_strip` or `/OPT:REF`, depending on the target. The linker can only remove whole sections of an object file. For that reason `llc` puts each function and each piece of data in its own section on Linux and Windows, whose object files have the formats ELF and COFF.

## The runtime archive and the allocator

Every Anti program contains C functions that you did not write. They start the program, print the message of a failed check and run the threads. Together they are called the runtime. A program also needs an allocator, the part of the C library that finds free heap memory when you use `alloc`. This section explains where both come from.

You do not need it to write programs. Read it if you want to know which C library and allocator your program uses, or what the files in the package are for. If you only want to know about the allocator, go to the list that starts with Linux.

antic reads the runtime from a directory that is called the runtime archive. When you install the package of Anti, this is the package itself, with `antic` and `anti` in its `bin/` directory. If you build Anti from its source code, the build makes the same directories in `build/host/runtime/`.

| Path | What it contains |
|---|---|
| `bin/` | `opt`, `llc`, `lld`, `ld.lld`, `ld64.lld`, `lld-link`, `llvm-ar`, `llvm-objcopy`, `llvm-objdump`, `llvm-profdata`, `llvm-readobj`, `llvm-strip`, `dsymutil` and `llvm-version` |
| `std/` | the standard library. Each module has one `.antl` file, and one object file for dev builds for each target, such as `anti/io.linux-arm64.o` |
| `lib/<target>/<level>/` | the runtime as object files in `libanti_rt.a`, and as bitcode in `bitcode/full/`. On the two Linux targets also the allocator, `libmimalloc.a`. Where the memory checks can run, there are two more files, described below the table. On Windows the names end in `.lib` and `.obj` |
| `lib/<target>/` | the C libraries PCRE2, SQLite, Mbed TLS, miniaudio and raylib, and the C code that connects `anti.regex` to PCRE2. On macOS and windows-x86_64 also the runtime of AddressSanitizer, the tool behind `--memory-checks` |
| `lib/<target>-glibc/` | for the two Linux targets, the runtime for glibc, the C library of most Linux systems. Also the runtime of AddressSanitizer and `libunwind.a` |
| `sysroot/<target>/` | the C library and the system libraries that the linker needs |
| `include/` | the header files of the C libraries |
| `licenses/` | the licence of each part |

The memory checks can run with the levels of macOS and windows-x86_64 and with the two `-glibc` directories. These have two extra files. `anti_rt_object_checks.o` is the part of the runtime that reads objects, compiled with the memory checks. `libanti_rt_checks.a` contains the parts that read text, JSON and the text that you search in.

antic looks for the archive in two places. First it looks in the directory above its own `bin/`. Then it looks in the data directory of your user account. With the option `--runtime <dir>` you can name another directory. `user_runtime_archive` in `src/antic/userdirs.c` contains this rule.

`libanti_rt.a` is the runtime itself. It is written in C, in the directory `src/rt/`. It contains the function where the program starts, the functions that report failed checks, the functions for output and the thread pool. The names of its functions start with `anti_rt_`. There is a separate runtime for each target and each processor level. If you build a program with `--cpu v1`, it also gets a runtime that was compiled for `v1`.

Which C library and allocator a program uses depends on the target:

- **Linux**: the C library is musl and the allocator is mimalloc. Both become part of the executable, which is called static linking. `libmimalloc.a` comes before `libc.a` on the command line of the linker. Your program, the runtime and musl itself therefore all use `malloc`, `free`, `calloc`, `realloc` and `aligned_alloc` of mimalloc. `link_command` in `src/antic/linker.c` writes this command line.
- **Linux, with graphics or sound**: a program that imports `anti.graphics`, `anti.audio` or `anti.raylib` uses glibc 2.35 and its allocator. It does not matter if your own module imports them or another module does. glibc does not become part of the executable, but is loaded when the program starts. A build with `--memory-checks` does the same.
- **macOS**: the allocator of `libSystem`.
- **Windows**: the allocator of `ucrtbase.dll`.

On every target, `alloc T { }` calls `malloc`, and `delete` calls `free`. `alloc [n]T` calls `anti_rt_alloc_aligned` in `src/rt/mem.c`, which chooses one of three functions:

- If the type has an alignment above 16 because of `align(N)`, it calls the function of the system for aligned memory.
- Otherwise, if the default value of an element consists only of zero bytes, it calls `calloc`, which returns memory filled with zeros.
- In all other cases it calls `malloc`.

[Chapter 12]({{% relref "12-memory" %}}) describes both forms of `alloc`.

## Contents of an executable

For Linux, a small program is a file of about 200 KB. Most of this is not your own code. A Linux program contains its own C library, so it does not need the one of the computer on which it runs. This section shows what is in such a file.

Every executable contains the code of your program, the parts of the runtime that it uses, and a text with licences. An executable for Linux also contains the C library and the allocator. This table shows the size of the program `walk` for linux-x86_64, with the default processor level `v3`:

| Build | Command | File size in bytes |
|---|---|---|
| Release, with full LTO | `antic --target linux-x86_64 -o walk walk.anti` | 204,984 |
| Release, without LTO | `antic --target linux-x86_64 --lto none -o walk walk.anti` | 210,136 |
| Dev | `antic --dev --target linux-x86_64 -o walk walk.anti` | 238,600 |

These sizes were measured with antic 0.3.0.

The dev build uses the object files of `anti.io` and `anti.lang` from the directory `std/` of the package. If you name an object file for such a module on the command line, antic uses yours instead. The package only contains object files for the default processor level of each target, without the memory checks. If you want a lower level, or want to use `--memory-checks`, you have to make these object files yourself. In a project, `anti` does this for you. When one is missing, antic prints the command that makes it.

You can see the parts of the file with `llvm-objdump -h` and `llvm-objdump -t`. These are the parts of the release build:

| Part | Bytes | What it contains |
|---|---|---|
| `.text` | 135,966 | all machine code. Only 175 bytes of it are `walk.main` |
| `.rodata` | 18,171 | constants. 8,259 bytes of it are `anti_licenses`, the text with licences |
| `.eh_frame` | 7,648 | tables that describe the frames of the functions, for following the calls on the stack |
| `.data.rel.ro` and `.data` | 10,920 | data with a start value |
| `.bss` | 59,344 | data that starts as zero. It takes no space in the file |
| `.symtab` and `.strtab` | 24,244 | the names of functions and data, with their addresses |

The rest of `.text` is the runtime, together with musl and mimalloc.

When the program starts, `main` in `src/rt/start.c` runs first. It does the following:

1. `anti_rt_streams_binary` makes sure that the standard input and output do not change any bytes. This matters on Windows.
2. `anti_rt_cpu_check` checks that the processor has the level for which the runtime was built. If the processor is too old, the program stops with a message.
3. `anti_rt_init` prepares the runtime.
4. The arguments of the command line are put into a `[]str`. Arguments that start with `--anti.` are options for the runtime and are removed from the list. [Chapter 15]({{% relref "15-runtime-options" %}}) describes them.
5. The environment variables are put into a second `[]str`.
6. `anti.rt.main` runs, which is the `main` of your program. The number that it returns becomes the exit status.

The text with licences names the licence of the runtime and of each library in the program. A program with musl also contains the licences of musl and mimalloc. You can print the text with `anti license --from <binary>`.

## Where a value is stored

While a program runs, a value can be stored in four places:

- A register of the processor. This is the fastest place.
- The frame of a function, on the stack.
- The constants of the program. They are part of the executable and cannot be changed.
- The heap. This is the most expensive place, because the program has to call the allocator to reserve memory there.

If you know the place of a value, you know most of what it costs. The sections "How the compiler implements it" in the later chapters therefore always tell you this. These are the general rules:

- **Local variable**: it has a slot in the frame, which is an `alloca` in the LLVM text. A dev build keeps the variable in memory. Every use is then a load and every assignment a store, as you saw in `area`. In a release build, `opt` moves the variable into a register, unless other code can have its address.
- **Struct, `str`, slice or tuple**: a value with more than one part has a slot too. The IR passes it to a function as the address of this slot. The LLVM text passes it in the way that C uses on the target. `abi_classify` in `src/antic/abi.c` determines this for every function. An Anti function and a C function with the same parameters therefore receive their arguments in the same way.
- **Text in your source code**: a text such as `"one argument"` is a constant. In the IR it has a name such as `walk.1`, and in the executable it is in the part `.rodata`. When you use the text, it is not copied.
- **Heap memory**: it is always reserved by a call. This can be `alloc`, a function of a collection or a text builder, or a function of the runtime. For each feature, the chapters tell you when this happens.
- **Function of the runtime**: it has a name that starts with `anti_rt_` and is written in C in `src/rt/`. A dev build calls it. In a release build, full LTO may inline it.

## Reading the excerpts

An excerpt is a part of the output of antic, for the example above it. A line with `...` means that lines were left out. This is all you need to know to read the excerpts.

You can skip the rest of this section, unless you want to write or change an example of this manual. It explains how the examples are checked, and what the words mean that follow the three backquotes in the source of a page.

The test `guide_examples` checks every example. It runs `tests/runners/run_document_examples.cmake` for each page. The words at the start of a block tell the test what to do with it.

A block that contains a `main` is a program. The test makes a release build of it and runs it. The block `text output` below it must contain exactly what the program prints. If the output is different on Windows, there is a second block, `text output windows`, which is used on a Windows computer. A program with the mark `built` opens a window or uses the sound device, so the test only builds it. A module with the mark `tested` is run with `anti test`. The first line of a program, `//! name:`, gives it a name. The excerpts below it use this name.

```anti
//! name: hello
import anti.io;

fn twice(x: int) -> int
{
	return x * 2;
}

fn main() -> int
{
	io.println("hello");
	return twice(21) - 42;
}
```

```text output
hello
```

A block without a `main` is only checked for errors, and not built. If it contains statements, the test puts them inside a function.

A block with the word `refused` must not compile. The line `//! error:` contains a part of the first error message that antic prints.

```anti refused
//! error: expected `int`, found `str`
let x: int = "a";
```

The first line of an excerpt names the program, the target and the kind of build. The test compares the excerpt with the output of antic. These are the rules:

- The lines of the excerpt must be in the output, in the same order.
- A line of the excerpt may be a part of a line of the output. The end of a long line can therefore be left out.
- Two lines without `...` between them must also be next to each other in the output. A line with `...` stands for any number of lines.
- Two or more spaces count as one.
- Some numbers may be different. These are the names that LLVM makes, such as `%12`, the labels of the assembler, such as `.LBB0_3`, and the line number of a token.
- The names that antic itself gives to values and blocks, such as `%v2`, `%t0`, `%p0` and `b1`, must be the same.

| Kind of excerpt | What it shows |
|---|---|
| `tokens`, `ast`, `types`, `ir`, `opt` | the output of `antic --dump-<name>` |
| `llvm` in dev mode | the LLVM text that antic writes and `llc` reads |
| `llvm` in release mode | the module after `opt` with `default<O3>`, which `llc` reads. A build with `-S` does not use LTO, so its passes are the same as with `--lto none` |
| `asm` | the output of `llvm-objdump -d` for the object file |

The release excerpts are made with the option `-S`, which does not link the program. They show the program before LTO. In the final program, LTO may still have inlined parts of the runtime.

Here are three excerpts of the program `hello` above. In a dev build, `twice` has its overflow check. The number 2 is an argument of `llvm.smul.with.overflow.i64`:

```llvm excerpt=hello target=linux-x86_64 mode=dev
define hidden noundef i64 @hello.twice(i64 noundef %p0) #0 {
...
  %v1 = call { i64, i1 } @llvm.smul.with.overflow.i64(i64 %v0, i64 2)
  %v2 = mul nsw i64 %v0, 2
  %v3 = extractvalue { i64, i1 } %v1, 1
  store i64 %v2, ptr %t1, align 8
  br i1 %v3, label %b1, label %b2, !prof !3
...
  unreachable
...
  ret i64 %v6
}
```

In a release build, `opt` has inlined `twice` into `main` and calculated `twice(21) - 42` in advance. `main` returns the constant 0, and the function `twice` no longer exists.

```llvm excerpt=hello target=linux-x86_64 mode=release
define internal noundef i64 @hello.main() #0 {
...
  %s1.i = alloca [272 x i8], align 8
...
  store i64 6, ptr %v3.i, align 8, !tbaa !3
  call void @anti_rt_write(i32 1, ptr nonnull %v6.i, i64 6)
...
  ret i64 0
}
```

A release excerpt can only show a function if `main` uses it and `opt` did not inline all calls of it. Where a later chapter must show a function in a release build, the example declares it with `export fn`. `opt` then keeps the function, with its own name. How it does that depends on the program:

- If a Linux program is linked statically with musl and contains no C object files, the function is `internal` and is listed in `llvm.used`. This prevents a conflict with names such as `read` and `write`, which the C library and mimalloc also have.
- In every other build, the function is `dso_local` with the default visibility.

This is the end of `main` in machine code. `xorl %eax, %eax` sets the result to 0, and the lines after it free the frame and return.

```asm excerpt=hello target=linux-x86_64 mode=release
<hello.main>:
...
xorl %eax, %eax
addq $0x110, %rsp
popq %rbp
retq
```

## Printing these forms for your own program

You can print all these forms for your own programs. Do this when you have a question about cost that this manual does not answer. Start with `antic --dump-ir file.anti`, because this is the shortest form that still shows everything.

Each of these options prints one form and then stops. You can combine them with `--dev` and `--target <name>`.

| Option | What it prints |
|---|---|
| `--dump-tokens` | the tokens, one on each line |
| `--dump-ast` | the syntax tree |
| `--dump-types` | the checked tree with its types |
| `--dump-ir` | the first IR, before the whole-program pass |
| `--dump-opt` | the IR after the whole-program pass and the optimizer of antic. It still contains the checks |
| `--dump-llvm` | the LLVM text that antic writes, before `opt` |

antic normally deletes the files that it gives to the LLVM tools. With `--keep-llvm` it keeps them. In this table, `<output>` is the path that you write after `-o`.

| Build | Files that are kept |
|---|---|
| Dev | `<output>.ll`, the text that `llc` reads |
| Release with `-S` or `--lto none` | `<output>.ll`, the text before `opt`, and `<output>.bc`, the module after `opt` |
| Release with LTO | only `<output>.ll`. The object file `<output>.o` is the bitcode after `lto-pre-link<O3>` |

With the commands below you can make the excerpts of the kinds `llvm` and `asm` yourself, for a file `walk.anti`. You find the tools `opt` and `llvm-objdump` in the directory `bin/` of the runtime archive.

```sh
antic --dev --target linux-x86_64 -S --keep-llvm -o walk.s walk.anti
cat walk.s.ll

antic --target linux-x86_64 -S --keep-llvm -o walk.s walk.anti
opt -S -o - walk.s.bc

antic --target linux-x86_64 --lto none -o walk walk.anti
llvm-objdump -d walk.o
```

- The first group of commands makes a dev build and prints its LLVM text, `walk.s.ll`.
- The second group makes a release build. `walk.s.bc` is the module as bitcode, and `opt -S` prints it as text without changing it.
- The third group makes an executable and leaves the object file `walk.o` next to it. `llvm-objdump -d` prints its machine code.

Your output can differ from an excerpt in this manual, for two reasons.

A release build often inlines a small function and then removes it. Some excerpts still show a function that takes a class. For these excerpts, the test changes the functions of the example into hidden names in the LLVM text before `opt` runs. It changes nothing else.

The line numbers can also be different. The test removes the `//!` lines of an example and moves the imports to the front. If the example does not import `anti.lang`, the test adds `import anti.lang;`. This import does not change the meaning of the example. The line numbers in an excerpt count the lines of the result.

In the source of the compiler: `compile`, `back_end`, `llvm_back_end` and `run` in `src/antic/driver.c` contain the order of the steps. `src/antic/ir_print.c` prints the IR. `src/antic/llvm_emit.c` and the four files `llvm_emit_*.c` write the LLVM text. `src/antic/llvm_run.c` runs the tools, and `src/rt/start.c` starts a program.
