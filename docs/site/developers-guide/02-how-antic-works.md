---
title: "How antic works"
description: "The passes of antic from source to executable, its IR and the LLVM module, dev and release builds, LTO, the runtime archive and how to read the excerpts."
summary: "The passes from source to executable, the IR of antic and the LLVM module, dev and release builds, whole-program compilation and the LTO of the runtime, the runtime archive and the allocator, what an executable holds beside the program, and how to read and make the excerpts of this guide."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 20
tags: [compilers, programming-languages]
keywords: [compiler passes, intermediate representation, LLVM, link-time optimization, runtime archive, dump options, keep-llvm]
---

Skip this chapter on a first reading, since you can write programs without it. A compiler turns the text you write into instructions that a processor runs. This chapter shows how antic does that, what it keeps of your program and what it drops. It pays off when you want to know what a line costs, since the later chapters show their features in the forms described here.

Read "The compiler in plain words" first, and then the walk-through program with your eye on the function `area`. The other sections are reference.

| You want to | Section |
|---|---|
| know what a compiler does, and the words for it | [The compiler in plain words](#the-compiler-in-plain-words) |
| find a step in the source of antic | [Passes from source to executable](#passes-from-source-to-executable) |
| write comments, or know which names are reserved | [Source text](#source-text) |
| follow one function through every step | [Walk-through program](#walk-through-program) |
| read the IR of antic | [The IR of antic](#the-ir-of-antic) |
| read the text that LLVM gets | [The LLVM module](#the-llvm-module) |
| read the instructions of the processor | [Machine code](#machine-code) |
| know what a release build does more, and less | [Dev and release builds](#dev-and-release-builds) and [Whole-program compilation and LTO](#whole-program-compilation-and-lto) |
| know what stands in a program beside your code | [The runtime archive and the allocator](#the-runtime-archive-and-the-allocator) and [Contents of an executable](#contents-of-an-executable) |
| know where a variable is while the program runs | [Where a value lives](#where-a-value-lives) |
| read an excerpt of a later chapter, or make one | [Reading the excerpts](#reading-the-excerpts) and [Making your own](#making-your-own) |

## The compiler in plain words

A processor knows no names, no types and no `if`. It knows instructions such as "multiply these two registers" and "go on at that address". A register is one of the few places inside the processor that hold a number. antic goes from your text to those instructions in small steps, and each step makes one thing simpler.

| Stage | What happens | What `return w * h;` is after it |
|---|---|---|
| Read | the text is cut into words and signs, and those become a tree | a `return` with a multiplication below it |
| Check | every name gets its meaning and every expression its type. A mistake in the program is reported here | a multiplication of two `int` that gives an `int` |
| Translate | the tree becomes a list of small steps, the same list for every machine | multiply, test for overflow, return |
| Shrink | steps that do nothing and functions that nobody calls go away | the same, if somebody calls the function |
| Write machine code | the tools of LLVM turn the steps into instructions of one processor | `imulq`, a jump for the overflow, `retq` |
| Link | the instructions are joined with the runtime into one file that the system can start | a part of the executable |

Two facts follow for a programmer. Every message with a line and a column comes from the first two stages, before any code is made. A comment, a type you write out or a longer name adds no instruction, since the last stages see only the steps.

These words come back in the sections on how a feature is built.

| Word | Meaning |
|---|---|
| IR | intermediate representation: the list of small steps between your source and the machine code |
| Block | a run of steps with one entry at its top. It ends with a jump, a branch or a return |
| Frame | the memory of one call of a function. It holds the locals and is gone when the function returns |
| Slot | the place of one local in the frame |
| Load, store | read a value from memory into a register, and write it back |
| Inlining | writing the body of a function in the place of a call to it, so the call is gone |
| Runtime | the C functions that every program of Anti carries: the start, the messages of a failed check, output and threads |
| Object | a file with the machine code of one part of a program, before the link |
| LTO | link-time optimization: the program and the runtime are improved together, as one piece |

## Passes from source to executable

The table of the stages is short on purpose, and this section holds the exact list. antic is a C11 program that turns one Anti source file into an executable in thirteen steps. It writes LLVM IR as text and runs `opt`, `llc` and `lld` of its own package on it. It links no LLVM library and calls no tool of the host. The later chapters show what a feature becomes in three of those steps: the IR of antic, the LLVM module and the machine code.

The function `compile` of `src/antic/driver.c` runs the front end, `back_end` and `llvm_back_end` run the passes over the IR, and `run`, which `driver_run` calls, runs the tools and the link. The table lists the steps in the order they run.

| Step | Reads | Writes | Source |
|---|---|---|---|
| Lexer | the source bytes | tokens | `lexer_lex` in `src/antic/lexer.c` |
| Parser | tokens | the syntax tree | `parser_parse` in `src/antic/parser.c` and the six `parser_*.c` files |
| Library loading | the `import` lines | the interface and the IR of each imported module | `driver_find_libraries` and `driver_load_libraries` in `src/antic/driver_search.c` |
| Checker | the tree and the interfaces | the checked tree, with a type on every expression | `sema_check` in `src/antic/sema.c` and the `sema_*.c` files |
| Lowering | the checked tree | the IR of antic | `lower_module` in `src/antic/lower.c` and the `lower_*.c` files |
| Whole-program pass | the IR of every module | direct calls, the types of `anti.json` and the tables the runtime reads | `whole_program` in `src/antic/whole.c`, with `src/antic/whole_shapes.c` and `src/antic/whole_tables.c` |
| Dropped failures | the IR | the IR without the checks and the assertions the mode leaves out | `optimize_drop_failures` in `src/antic/optimize.c` |
| Optimizer of antic | the IR | a smaller IR, without the functions nothing reaches | `optimize_program` and `optimize_module` in `src/antic/optimize.c` |
| Layout | the IR and the target | the IR with every size and offset as a number | `layout_init`, `layout_data` and `layout_resolve` in `src/antic/layout.c` |
| LLVM text | the IR | one LLVM module as text | `llvm_emit_module` in `src/antic/llvm_emit.c`, with `llvm_emit_function.c`, `llvm_emit_call.c`, `llvm_emit_facts.c` and `llvm_emit_nan.c` beside it, `src/antic/abi.c` and `src/antic/llvm_target.c` |
| `opt` | the LLVM text | bitcode, in release mode alone. The passes are `lto-pre-link<O3>` by default, and `default<O3>` in a build without LTO | `run_opt` and `run_lto` in `src/antic/llvm_run.c` |
| `llc` | the text or the bitcode | the object, or the assembly under `-S`. It does not run in a build with LTO, where `lld` makes the code | `llvm_run` in `src/antic/llvm_run.c` |
| Link | the object and the runtime archive | the executable | `driver_link_program` in `src/antic/driver_link.c` and `src/antic/linker.c` |

The checker runs the safety check `escaping-local` as well. A safety check refuses the program in every build. A warning is printed in dev mode, refused in a release build and silenced by `allow(name, "reason")`. `escaping-local` walks each function once its body is checked, at the end of `sema_check_function` of `src/antic/sema_stmt.c`.

| Name | Kind | Finds | Source |
|---|---|---|---|
| `escaping-local` | safety check | a reference to a local or a parameter that would outlive it | `src/antic/sema_escape.c` |

`src/antic/warnings.c` holds the one table of the names. [Chapter 6]({{% relref "06-errors" %}}) describes the clauses, and each chapter the check of its feature.

A build with `--memory-checks` adds one step after the layout, `memcheck_function` of `src/antic/memcheck.c`. [Chapter 12]({{% relref "12-memory" %}}) describes it.

The parser keeps the `tests` block of a file under `--tests` alone. Every other build drops it right after parsing, in `drop_test_blocks` of `src/antic/driver.c`.

The checker makes one compiled copy of each generic for each set of type arguments the module uses. The function `sema_strip_generics` then removes the generics, so lowering and every later step see no type parameter.

A library file, `<module>.antl`, holds the public interface of a module and its IR. `antic -c` checks the module, lowers it to IR, writes the file and stops. The standard library stands in `std/` of the runtime archive as library files, one per module. A program that imports `anti.io` reads `std/anti/io.antl` and gets the IR of `anti.io` with it.

## Source text

### In short

A source file is text in UTF-8. Names use the letters a to z and A to Z, digits and `_`. A text and a comment may hold any letter. `//` starts a note for the reader of the source. `///` starts a doc comment, which describes the item below it for the people who use that item.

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

`anti doc` puts the `///` text on a page of documentation, below the signature. A user of `postage` then needs no look at its source. The `//` note stays in the source. Write a doc comment for what a caller must know, and a note for why a line is the way it is.

Cost: none in the program. No comment reaches the code. A library file carries its doc comments, unless `--strip-docs` leaves them out.

### What you know

Java reads its source as Unicode and takes letters of any script in a name. C and C++ take the bytes in the encoding the compiler assumes, and a compiler decides which letters a name may hold. All three have `//` and `/* */` comments, and in none of them does a block comment nest. Java reads documentation from `/** */` comments with Javadoc, and C and C++ leave it to a tool such as Doxygen.

### The feature

The lexer reads the source as UTF-8 and skips a byte order mark at its start. The positions of a message count from the byte after it. Identifiers are ASCII letters, digits and `_`, and a name may not start with a digit. UTF-8 stands in literals and comments alone. A CR LF line end inside the text of a literal reads as LF. A file saved on Windows then gives the same `str` as on Linux. A NUL byte is refused in a name, in the code and in the text of a `str` literal. It may stand in a byte literal and in a comment.

Comments are `//` to the end of the line and `/* */`. A block comment does not nest, so the first `*/` ends it. Two markers make a comment a doc comment, which is a token of its own and reaches the documentation that `anti doc` writes.

| Line form | Block form | Documents |
|---|---|---|
| `///` | `/** */` | the next item |
| `//!` | `/*! */` | the module |

`////`, `/**/` and a comment that opens with `/***` stay ordinary comments.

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

The keywords are reserved everywhere: `abstract alloc as assert break catch class concrete const continue defer delete do else enum export extern fail false fn for if implements import in inherits interface let none pub return self size_of struct switch tests true try union while yield`. They are 41 words, and none of them can name anything of yours.

```anti refused
//! error: expected identifier
let class = 1;
```

The names of the types are no keywords. They are identifiers that `anti.lang` declares, and every module sees the names of `anti.lang` without an import. A declaration that reuses a type name is refused. The C types stand in the module `anti.c`, as `c.int`.

```anti refused
//! error: `int` is a type name of `anti.lang`
let int = 1;
```

A contextual word is a keyword in one place and a name everywhere else. `packed`, `align`, `by`, `own`, `keep`, `operator`, `allow`, `super` and `worker` are such words. So are `fatal` after `catch`, `may fail` after a signature, `never` after `->`, and `link framework` at module level. "Reserved words" of `docs/anti-syntax-overview.md` lists every one with its place.

The spelling `null` of C is refused with a message that names `none`, and a letter outside ASCII in a name is refused where it stands.

```anti refused
//! error: `null` is no word of Anti, write `none`
let p: ?*int = null;
```

```anti refused
//! error: a character outside ASCII stands in a literal or a comment alone
let größe = 1;
```

### How antic builds it

The source text exists before the parser alone. The lexer reads the bytes of the file once, from the first to the last, and gives the parser a list of tokens. An ordinary comment and the blanks between tokens become no token. A doc comment becomes one token of the kind `doc`, which the parser attaches to the item after it, or to the module for `//!` and `/*! */`. Nothing of a comment reaches the IR, the LLVM module or the program.

A doc comment of a field or a function of a class stands inside the class, as in the block below.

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

`--dump-tokens` of it shows each kind.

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

- The doc comment of `side` is one token of the kind `doc` that holds the whole comment, and so is the one of `area`.
- `pub` and `fn` are keywords, and `side`, `area` and `int` are names.
- The ordinary comment of line 11 gives no token, so the `{` of the body and the `return` of line 12 stand on two adjacent lines of the dump.

The text of a `///` and a `//!` comment travels in the library file of the module, which `anti doc` reads to write its pages. `antic -c --strip-docs` writes the library file without the doc text.

Where it lives: `lexer_lex`, `skip_trivia`, `doc_marker` and `word_kind` of `src/antic/lexer.c`. `parser_doc_before` of `src/antic/parser.c` attaches a doc comment to its item, and `put_doc` of `src/antic/antl_write.c` writes the doc text into the library file.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| A comment, a doc comment | no byte of the program and no instruction | the same |
| Bytes at run time | none: the source text makes no value, so no `size_of` applies | none |
| Heap allocations, calls into the runtime, atomic operations, locks, checks | none | none |
| The library file | the text of every `///` and `//!` comment. The file of `com.example.units` of [chapter 18]({{% relref "18-the-tool#library-files" %}}) is 889 bytes, and 737 with `--strip-docs` | the same |
| Compile time | one pass of the lexer over the bytes | the same |

The comment forms differ in who reads them, not in what they cost the program.

- `///` and `//!` document an item and a module for the users of a library. Their text reaches the pages of `anti doc` and the library file that ships.
- `//` and `/* */` are notes for the reader of the source and reach no page.

### Pitfalls

For a Java programmer:

- A name holds ASCII letters, digits and `_` alone. `größe` is refused, and a letter outside ASCII stands in a literal or a comment.
- `/** */` documents the next item as `///` does, and `//!` the module, with no tag such as `@param`.
- `null` is no word of Anti. The value of an empty pointer is `none`.

For a C programmer:

- No preprocessor exists. `#define X 1` is refused with `` unexpected character `#` ``, and a constant is a `const`.
- A `str` literal holds no NUL and no `\xHH` above `\x7F`. A byte literal holds both.
- A CR LF line end inside a literal reads as LF, so a file saved on Windows gives the same text.

For a C++ programmer:

- The contextual words, as `by` and `own`, are names wherever their construct does not stand. A variable may be called `own`.
- A raw text is `r"..."` with every backslash kept, and `#"..."#` holds quotes.

## Walk-through program

One small program shows the steps better than a description of them. Look for `area` in each excerpt: it is one multiplication, and you see what becomes of it.

The program below goes through every step in the sections that follow. It prints one line when it runs with no argument, since the list of arguments then holds the name of the program alone.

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

`antic --dump-tokens walk.anti` prints one token per line and stops. A token is one word or one sign of the source. A line of the dump holds the line and the column, the kind and the text. These are the first six tokens of line 4, the header of `area`.

```tokens excerpt=walk target=linux-x86_64 mode=release
4:1   keyword  fn
4:4   ident    area
4:8   symbol   (
4:9   ident    w
4:10  symbol   :
4:12  ident    int
```

`int` is an identifier, as every type name is, and the checker finds its declaration. A `//` comment produces no token, and a `///` doc comment is one token of the kind `doc`.

### Syntax tree

`--dump-ast` prints the tree the parser built, one node per line, with the children of a node indented under it. This is `area`.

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

The tree carries names and no meaning yet. `ident w` is a name, and nothing says that it is the parameter.

### Checked tree

`--dump-types` prints the same tree after the checker, with the type of every declaration and expression in a second column.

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

Every expression now has exactly one type. Inference ends in the checker, and no later step chooses a type.

## The IR of antic

The IR is the program as a list of small steps. A line does one thing: it multiplies, loads, stores, compares, calls or jumps. `%0` and `%1` name values, and `b0`, `b1` the blocks. To see what a feature costs, count the lines that load, store and call.

The IR is typed three-address code in basic blocks. Most steps take one or two values and give one, and each value has a type. Its scalar types are `i8`, `i16`, `i32`, `i64`, `f32`, `f64` and `ptr`. A `bool` is an `i8`, a `char` is an `i32`, and signedness stands in the operation, as in `sdiv` and `udiv`. The IR is not in SSA form, in which each value is assigned once: a temporary such as `%2` may be assigned more than once.

`--dump-ir` prints the IR after lowering. This is `area` and the start of `main`.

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

A function is named by its module and its name, `walk.area`. That name is also its symbol on Linux. On macOS the object file puts a `_` before it, and the LLVM module for Windows spells it `_A4walk_area`. `int` is `i64` on all six targets.

`mulov` multiplies and records whether the signed product left the range of `i64`. `branchov` reads that record and goes to `b1` on overflow. Block `b1` is the failure arm of an overflow check. It calls `anti_rt_check_failed` of `src/rt/check.c` with a text, its length of 27 bytes, the kind of the check and the two operands. The text is the global `walk.0`. It holds the check, a zero byte and the place, which is the file, the line and the column.

Lowering writes that check in every mode, and the same holds for a bounds check, a division check and an assertion. The dev and the release IR of `walk` after lowering are the same text. The step after the whole-program pass removes the failure arms the mode leaves out. Three parts of dev mode stand in the dev IR alone. The first is the test of the table pointer before a call through the table of a class, which `lower_load_table` of `src/antic/lower_expr.c` writes. The second hands the name and the line of a lock to the runtime right before `with` takes it, by `lower_lock_place` of `src/antic/lower_check.c`. The third is the entry of an abstract function in a table, which `src/antic/lower_desc.c` writes. It calls `anti_rt_abstract_check_failed` in dev and `anti_rt_abstract_called` in release.

The parameter of `main` is `agg []str`, an aggregate that travels as a pointer in the IR. A `[]str` is the struct `{ ptr: ptr, len: i64 }`. `args.len` is a `ptradd` to the field and a `load`.

The offset of the field is the symbol `offset_of []str.len` and no number. The IR holds no size, no offset and no alignment. That keeps the IR of a module equal for every target, so one library file serves all six. `src/antic/layout.c` lays every aggregate out for the target. It replaces each symbol with its number right before the LLVM text is written.

`%5 = slot str` and `%9 = slot anti.lang.Format` reserve memory in the frame for the text that `main` passes to `io.println`. The parameter of `println` has the type `anti.lang.Format`, a text that is written later: the address of a function that writes it and a pointer to what that function reads. Lowering builds the `str` in block `b1` with two stores, the pointer and the length 12. It then builds the `Format` with two more, the function `Format.held`, which writes a `str`, and the address of the `str`.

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

A `str` is two words, a pointer and a length, with no terminating NUL, and a `Format` is two pointers. The IR passes each by the address of a slot. The LLVM text passes it as the convention of the target passes a struct of two words. That is two registers on five targets. windows-x86_64 passes the address of a copy, as its convention does for every struct whose size is not 1, 2, 4 or 8 bytes.

`--dump-opt` prints the IR after the whole-program pass and the optimizer of antic. That optimizer folds constants, propagates copies, applies peephole rules and removes dead code. It then removes every function and global that `main` does not reach. For `walk` the dump holds `walk.area`, `walk.main`, `anti.io.println`, the class `anti.io.Line` that `println` collects its line in, and the functions of `anti.lang` that write a text into it. `anti.io.print`, `anti.io.eprint`, `anti.io.eprintln` and `anti.io.exit` are gone.

```opt excerpt=walk target=linux-x86_64 mode=release
fn walk.area(%0: i64, %1: i64) -> i64 {
b0:
    %2 = mulov nsw i64 %0, %1
    branchov %2, b1, b2
```

`--dump-opt` shows the checks in both modes: it runs the whole-program pass and the optimizer without the step that drops them. The LLVM text is the first output where the two modes differ.

## The LLVM module

LLVM is a set of tools that many compilers share. It takes a program in a text form of its own, improves it and writes machine code. antic hands it the program in that form. You need to read it for two questions: which checks a build keeps, and what the optimizer took away.

One run of antic writes one file of LLVM IR text, which `llvm_emit_module` translates from the IR. Each temporary of the IR becomes an `alloca` in the entry block. A definition stores into it and a use loads from it. The `sroa` and `mem2reg` passes of `opt` build the SSA form in release mode. Each block `b<n>` of the IR is the LLVM block of the same name.

This is `area` in dev mode, as `llc` receives it.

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

Line by line:

- `define hidden` makes `area` a global symbol that the link sees and a shared library does not export. A dev object holds one module, and another object may call the function.
- `noundef` on the result and the parameters tells LLVM that an `int` is never an undefined value.
- `%t0 = alloca` is the slot of a temporary. `%p0` and `%p1` are stored into `%t0` and `%t1`, and `%v0` and `%v1` are the loads.
- `llvm.smul.with.overflow.i64` is the `mulov` of the IR. It gives the product and one bit that is set on overflow.
- `mul nsw` computes the product again as the value of the expression. `nsw` holds because the branch leaves on overflow. `llc` merges the two into one multiplication.
- `extractvalue ... 1` takes the overflow bit, and the `br` goes to `b1` when it is set. `!prof !3` marks that side as cold, so `llc` places it after the return.
- `anti_rt_check_failed` never returns, so `unreachable` follows the call.
- `b2` loads the product and returns it.

In release mode the module holds the whole program, and `opt` has run over it. This is `main` as `llc` receives it. The module holds no `area` and no `anti.io.println`.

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

Line by line:

- `define internal` keeps `main` out of the symbol table of the link. A whole program keeps every function internal, so `opt` may inline or remove each of them.
- `%p0.0` and `%p0.1` are the pointer and the length of `args`. The System V convention passes a struct of 16 bytes in two registers, and `abi_classify` of `src/antic/abi.c` splits the parameter.
- `icmp eq i64 %p0.1, 1` is all that is left of `area(args.len, 7) == 7`. The overflow check is dropped in release mode, so the product is a plain `mul` that wraps. `opt` inlined `area` and solved `len * 7 == 7` to `len == 1`.
- `%s1.i` is the `Line` of `io.println`, inlined into the frame of `main`: the file descriptor 1, the count of its bytes and room for 256 of them. `opt` ran the writer of the text at compile time, so the 13 bytes of the line, its line feed among them, are stored as constants. Nothing is allocated.
- The one call of `anti_rt_write` sends the whole line to the file descriptor. It is a function of `src/rt/io.c`.

The runtime enters the program through `anti.rt.main`, an alias of the `main` of the program. That `main` is `noinline` and stands in `llvm.compiler.used`, so it keeps its own frame and its name in a stack trace.

The processor and its features stand in the attributes of each function, as `"target-cpu"="x86-64-v3"` here. The command lines of `opt` and `llc` carry neither, so the text alone decides the code.

## Machine code

The last form is what the processor runs, one instruction per line. A short excerpt answers the question of cost best: each line is work, and a `call` or a jump back is the start of more. The words in front of a value name registers, such as `%rdi` on x86_64 and `x0` on arm64.

`llc` writes the object from the module. An `asm` excerpt of this guide is `llvm-objdump -d` of that object. This is `area` in dev mode for linux-x86_64.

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

`pushq %rbp` and `movq %rsp, %rbp` build the frame record. On Linux and macOS every function that calls another keeps one, by the attribute `"frame-pointer"="non-leaf"`. The line `subq $0x20, %rsp` makes room for the four slots. The two `movq` lines after it store the parameters `w` and `h`, which arrive in `rdi` and `rsi`. `imulq` multiplies and sets the overflow flag. `jo` jumps to the failure arm at offset `0x24` when the flag is set. The other path loads the product into `rax` and returns. Dev mode runs `llc` at `-O1` with no `opt` before it. The slots of the temporaries stay in memory, and nothing is inlined.

The overflow check of a multiplication costs one `jo` on x86_64. On arm64 the same module gives four instructions, since ARM64 has no overflow flag for a multiplication.

```asm excerpt=walk target=linux-arm64 mode=dev
smulh x8, x0, x1
...
mul x9, x0, x1
cmp x8, x9, asr #63
...
b.ne 0x34 <walk.area+0x34>
```

`smulh` computes the upper 64 bits of the product and `mul` the lower 64. The product fits when the upper half equals the sign of the lower half, which `cmp x8, x9, asr #63` tests.

This is `main` of the release build for linux-x86_64.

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

`cmpq $0x1, %rsi` compares the length of `args` with 1, and `jne` skips the printing. The frame is built on the printing path alone, and its `0x110` bytes hold the `Line`. The lines left out clear the room of the line and store its text. The call takes the descriptor 1 in `edi`, the address of the text in `rsi` and its length in `edx`. `llvm-objdump -d` prints no relocations. The `callq` therefore shows the address after itself, where the linker later writes `anti_rt_write`. `xorl %eax, %eax` is the `return 0`.

## Dev and release builds

antic has two ways to go through the steps. Dev mode keeps every check and compiles each module alone, so a change of one module leaves the objects of the others in place. Release mode drops the checks and compiles all modules together, so the optimizer sees every call.

The mode is release for `antic` unless `--dev` is given, and dev for `anti build` unless `--release` is given.

| | Dev | Release |
|---|---|---|
| Unit of compilation | one module per object, linked as objects | the whole program in one LLVM module |
| Checks of dev mode | kept | dropped |
| `assert` | kept | dropped |
| Linkage of a function | `hidden`, and global on Windows, whose COFF has no hidden symbols | `internal` |
| `opt` | not run | `lto-pre-link<O3>` by default, `default<O3>` without LTO. The inline threshold is 225 in both |
| `llc` | `-O1` | `-O2`, or none under LTO |
| LTO with the runtime | none | full, and none with `--lto none` |
| Warnings | printed | refused as errors |

The checks of dev mode start with the overflow check of `+`, `-` and `*` and the bounds check of an index. A division, a shift and a narrowing conversion have one each, and later chapters name the rest. The build that compiles the program decides. A library file carries every check, and a release build of the program drops the ones in its libraries too.

A release build defines what a dropped check guarded. A signed `+`, `-` or `*` wraps, a division by zero gives 0, and a shift takes its count modulo the width. [Chapter 3]({{% relref "03-values" %}}) shows each.

`back_end` of `src/antic/driver.c` holds the rule for the checks and the assertions.

## Whole-program compilation and LTO

A compiler that sees one file at a time must assume that any other file may call a function or add a class. antic sees the whole program in a release build. A call may then become the body of the function, and a function that nobody calls disappears. The price is that every release build compiles everything again.

A release build of antic compiles the whole program in one run. The program holds the IR of the module on the command line. It also holds the IR of every library file that module imports, directly or through another import. The whole-program pass and the optimizer of antic therefore see every function and every class.

The whole-program pass uses that view in these steps. [Chapter 9]({{% relref "09-classes" %}}) describes the first, [chapter 24]({{% relref "24-json" %}}) the second and [chapter 10]({{% relref "10-generics" %}}) the third.

- A call through a class table becomes a direct call where one function alone can be its target.
- The list of the types that `json.read` may make is written.
- Copies of a generic whose code is equal become one function.

In dev mode the pass runs for the module that holds `main`, when that module links.

The link of a release build is a full LTO link: link-time optimization over the program and the runtime together. `opt` runs `lto-pre-link<O3>` and writes bitcode as the object. `lld` then links that bitcode with the runtime. The archive holds the runtime as bitcode in `lib/<target>/<level>/bitcode/full/`. LLVM then runs its passes over the program and the runtime as one module, at `--lto-O3`. A call of `anti_rt_write` may then be inlined like a call of a function of the program.

Dev mode, `-S`, `-c`, `--lib` and `--linker platform` link objects or link nothing, and refuse `--lto`. A build with `--memory-checks` links objects unless `--lto` is given, and a macOS build with `--memory-checks` refuses `--lto`. `--lto none` asks for the link of objects in release mode. That link runs `opt` with `default<O3>` into `<output>.bc` and `llc -O2` on the bitcode. `lto_mode` and `lto_usable` of `src/antic/driver.c` hold the rule.

Every link drops the functions and data that nothing reaches, with `--gc-sections`, `-dead_strip` or `/OPT:REF`. For that, `llc` writes each function and each datum into a section of its own on ELF and COFF.

## The runtime archive and the allocator

A program of Anti contains C functions that you did not write. They start the program, print the message of a failed check and run the threads. Together they are the runtime. The allocator is the part of the C library that hands out heap memory for `alloc`. This section says where both come from.

antic reads one directory beside its own executable. That directory is the runtime archive. A package is one runtime archive with `antic` and `anti` in its `bin/`. In the source tree the build writes the same layout to `build/host/runtime/`.

| Path | Contents |
|---|---|
| `bin/` | `opt`, `llc`, `lld`, `ld.lld`, `ld64.lld`, `lld-link`, `llvm-ar`, `llvm-objcopy`, `llvm-objdump`, `llvm-profdata`, `llvm-readobj`, `llvm-strip`, `dsymutil` and `llvm-version` |
| `std/` | the standard library: one `.antl` per module, and its dev object for each target, as `anti/io.linux-arm64.o` |
| `lib/<target>/<level>/` | `libanti_rt.a`, the runtime as objects, and `bitcode/full/` with the runtime as bitcode. On the two Linux targets also `libmimalloc.a`. The levels of macOS, windows-x86_64 and the two `-glibc` directories, where the memory checks run, hold two files more. `anti_rt_object_checks.o` is the part of the runtime that reads objects, with those checks. `libanti_rt_checks.a` has the files that read text, JSON and the text of a search. On Windows the names end in `.lib` and `.obj` |
| `lib/<target>/` | the native libraries PCRE2, SQLite, Mbed TLS, miniaudio and raylib, and the glue of `anti.regex`. On macOS and windows-x86_64 also the runtime of AddressSanitizer that `--memory-checks` links |
| `lib/<target>-glibc/` | the runtime of the two Linux targets built against glibc, with the runtime of AddressSanitizer and `libunwind.a` |
| `sysroot/<target>/` | the C library and the system libraries each link needs |
| `include/` | the headers of the native libraries |
| `licenses/` | the licence text of each component |

antic looks for the archive in two places, in this order: the directory above its own `bin/`, then the data directory of the user. The option `--runtime <dir>` names another. `user_runtime_archive` of `src/antic/userdirs.c` holds the rule.

`libanti_rt.a` is the runtime, written in C under `src/rt/`. It holds the entry point, the failure routines of the checks, the output functions and the thread pool. A program calls its functions as `anti_rt_*`. One runtime exists per target and processor level, so a program built with `--cpu v1` links a runtime compiled for `v1`.

A Linux program links statically against the C library musl, and its allocator is mimalloc. The archive `lib/<target>/<level>/libmimalloc.a` stands before `libc.a` on the link line. `malloc`, `free`, `calloc`, `realloc` and `aligned_alloc` of the program, the runtime and musl therefore resolve to mimalloc. `link_command` of `src/antic/linker.c` writes that line. A program that imports `anti.graphics`, `anti.audio` or `anti.raylib`, directly or through another module, links dynamically against glibc 2.35 and keeps its allocator. So does a build with `--memory-checks`.

A macOS program uses the allocator of `libSystem`, and a Windows program the one of `ucrtbase.dll`. On every target `alloc T { }` calls `malloc` and `delete` calls `free`. `alloc [n]T` calls `anti_rt_alloc_aligned` of `src/rt/mem.c`, which calls `malloc`, or `calloc` for elements whose default is all zero bytes, or the aligned allocation of the platform for a type that `align(N)` raises above 16. [Chapter 12]({{% relref "12-memory" %}}) describes both forms.

## Contents of an executable

A small program is a file of about 200 KB for Linux, and most of that is no code of yours. A Linux program brings its own C library and needs none of the machine. This section takes such a file apart.

An executable holds the code of the program, the parts of the runtime the program reaches and a licence notice. A Linux executable also holds the C library and the allocator. The table gives the sizes of `walk` for linux-x86_64 at the default level `v3`.

| Build | Command | File size in bytes |
|---|---|---|
| Release, full LTO | `antic --target linux-x86_64 -o walk walk.anti` | 204,592 |
| Release, objects | `antic --target linux-x86_64 --lto none -o walk walk.anti` | 209,608 |
| Dev | `antic --dev --target linux-x86_64 -o walk walk.anti` | 235,144 |

The sizes are of antic 0.2.0 at commit `4fc133ccd`. The dev build links the dev objects of `anti.io` and `anti.lang` from `std/` of the package. An object that you name on the command line stands in place of the one of the package.

The package holds these objects for the default level of each target and without the checks of `--memory-checks`. For a lower level or with those checks you make them yourself. Where one is missing, antic prints the command that makes it.

`llvm-objdump -h` and `llvm-objdump -t` of the release file give its parts.

| Part | Bytes | Contents |
|---|---|---|
| `.text` | 135,774 | all code. `walk.main` is 175 bytes of it |
| `.rodata` | 18,171 | constants. `anti_licenses`, the notice, is 8,259 bytes of it |
| `.eh_frame` | 7,648 | unwind tables |
| `.data.rel.ro` and `.data` | 10,920 | initialised data |
| `.bss` | 59,344 | zeroed data, which takes no bytes of the file |
| `.symtab` and `.strtab` | 24,050 | the symbol table and its names |

The rest of `.text` is the runtime with musl and mimalloc. The start of a program runs in this order, in `main` of `src/rt/start.c`:

1. `anti_rt_streams_binary` sets the standard streams to bytes, which matters on Windows.
2. `anti_rt_cpu_check` compares the processor with the level the runtime was built for. It ends the program with a message on a processor below that level.
3. `anti_rt_init` prepares the runtime.
4. The arguments become a `[]str`. Every argument that starts with `--anti.` is an option of the runtime, which [chapter 15]({{% relref "15-runtime-options" %}}) describes, and is taken out of the list.
5. The environment becomes a second `[]str`.
6. `anti.rt.main` runs, and its result is the exit status.

The notice names the licence of the runtime and of each library the program links. A program of musl carries the notices of musl and mimalloc. `anti license --from <binary>` prints it.

## Where a value lives

A value is in a register, in the frame of a function, in the read-only data of the file or on the heap. A register is the cheapest place, and the heap the dearest, since taking a block of it is a call of the allocator. Knowing the place of a value tells you most of its cost.

Every later section on how antic builds a feature answers the same questions with the parts of this chapter.

- A local is a slot of the frame in the IR and an `alloca` in the LLVM text. Dev mode keeps it in memory, so every use is a load and every assignment a store, as `area` shows above. In a release build `opt` moves a local whose address does not escape into a register.
- An aggregate, a struct, a `str`, a slice or a tuple, is a slot as well. The IR passes it by the address of the slot. The LLVM text passes it by the C convention of the target, which `abi_classify` of `src/antic/abi.c` gives every function of the program. A function of Anti and a C function of the same signature therefore take their arguments the same way.
- A literal text is a constant global, as `walk.1`, and stands in `.rodata` of the executable. Using it copies no byte.
- The heap is reached through a call: `alloc`, a function of a collection or of a builder, or a function of the runtime. A section names each heap allocation of its feature.
- A function of the runtime is named `anti_rt_*` and written in C under `src/rt/`. A dev object calls it, and the full LTO of a release build may inline it.

## Reading the excerpts

An excerpt is a piece of what antic wrote for the example above it. A line with `...` stands for lines that were left out. You need no more than that to read one. The rest of this section is for a reader who wants to know what is checked and how the blocks are marked.

Every example of this guide is checked by the test `guide_examples`, which runs `tests/runners/run_document_examples.cmake` over each page. The marks below tell the test what to check.

A block with a `main` is a program. The test builds it in release mode and runs it, and the `text output` block after it holds everything it prints. A second block, `text output windows`, follows it where the output on Windows differs, and a Windows host compares that one. A `//! name:` line on top names the block for the excerpts below it.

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

A block without a `main` goes through the front end alone. Its statements stand in the body of a function the test writes around them.

A block marked `refused` does not compile, and its `//! error:` line holds a text of the first error antic prints.

```anti refused
//! error: expected `int`, found `str`
let x: int = "a";
```

An excerpt names its block, a target and a mode. Each line of an excerpt stands in the output of antic for that block, in the order shown. A line of an excerpt matches a part of one output line, so it may leave out the end of a long line. Two lines of an excerpt with no `...` between them match two adjacent lines of the output, and a line of `...` stands for any number of lines left out. Runs of blanks count as one blank. The numbered names of LLVM, as `%12`, the labels of the assembler, as `.LBB0_3`, and the line number of a token are made equal before the comparison. The names antic gives its own values and blocks, as `%v2`, `%t0`, `%p0` and `b1`, are compared as written, so an excerpt shows them as antic numbers them.

| Fence | Output it quotes |
|---|---|
| `tokens`, `ast`, `types`, `ir`, `opt` | what `antic --dump-<name>` prints |
| `llvm` in dev mode | the LLVM text antic writes, which `llc` receives |
| `llvm` in release mode | the module after `opt` with `default<O3>`, which `llc` receives. A build with `-S` takes no LTO, so its passes are those of `--lto none` |
| `asm` | `llvm-objdump -d` of the object |

The release excerpts come from a build with `-S`, which links nothing. They show the module of the program before the LTO link, which may still inline the runtime into it.

In dev mode `twice` keeps its overflow check, and the constant 2 stands in the call of the intrinsic.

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

In release mode `opt` has put `twice` into `main` and folded `twice(21) - 42`. `main` returns the constant 0, and the module holds no `twice`.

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

A function shows in a release excerpt only when `main` reaches it and `opt` has not inlined every call of it. An example of the later chapters marks a function `export fn` where a release excerpt must show it. `opt` keeps an exported function under its plain name. A program of Linux that links musl statically and no object of C makes it `internal` and keeps it in `llvm.used`, so that the C library and mimalloc keep their own `read` and `write`. Every other build makes it `dso_local` with default visibility.

```asm excerpt=hello target=linux-x86_64 mode=release
<hello.main>:
...
xorl %eax, %eax
addq $0x110, %rsp
popq %rbp
retq
```

## Making your own

You can print every form of your own program. That is the way to answer a question about cost that this manual leaves open. Start with `antic --dump-ir file.anti`, which is the shortest form with everything in it.

Each dump option prints to the standard output and stops the compilation after its step. All of them take `--dev` and `--target <name>`.

| Option | Prints |
|---|---|
| `--dump-tokens` | the tokens, one per line |
| `--dump-ast` | the syntax tree |
| `--dump-types` | the checked tree with its types |
| `--dump-ir` | the IR after lowering, before the whole-program pass |
| `--dump-opt` | the IR after the whole-program pass and the optimizer of antic, with the checks still in |
| `--dump-llvm` | the LLVM text antic writes, before `opt` |

`--keep-llvm` keeps the files that antic otherwise deletes when `llc` ends. `<output>` is the path of `-o` as given.

| Build | Files kept |
|---|---|
| Dev | `<output>.ll`, the text that `llc` reads |
| Release with `-S` or `--lto none` | `<output>.ll`, the text before `opt`, and `<output>.bc`, the module after `opt` |
| Release with LTO | `<output>.ll` alone. The object `<output>.o` is the bitcode after `lto-pre-link<O3>` |

These commands reproduce the three kinds of excerpt for a file `walk.anti`. The tools `opt` and `llvm-objdump` stand in `bin/` of the runtime archive.

```sh
antic --dev --target linux-x86_64 -S --keep-llvm -o walk.s walk.anti
cat walk.s.ll

antic --target linux-x86_64 -S --keep-llvm -o walk.s walk.anti
opt -S -o - walk.s.bc

antic --target linux-x86_64 --lto none -o walk walk.anti
llvm-objdump -d walk.o
```

The first command writes the dev module as `walk.s.ll`. The second writes the release module as bitcode, which `opt -S` prints as text without running a pass. The third leaves the object `walk.o` beside the executable, and `llvm-objdump -d` disassembles it.

A release build inlines a small function into its callers and drops it. An excerpt of a function that takes a class shows its code all the same. For it the test makes the functions of the block hidden symbols in the LLVM text before `opt` runs, and changes nothing else.

The test removes the `//!` lines of a block and writes `import anti.lang;` in front of a block that does not import it. The import changes nothing in what the block means. The imports of a block move to the front. A line number inside an excerpt counts the lines of that module.

Where it lives: `compile`, `back_end`, `llvm_back_end` and `run` of `src/antic/driver.c` hold the order of the steps. `src/antic/ir_print.c` writes the IR dumps and `src/antic/llvm_emit.c` with the four files `llvm_emit_*.c` the LLVM text. `src/antic/llvm_run.c` runs the tools, and `src/rt/start.c` starts a program.
