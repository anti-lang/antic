# Anti v2.0 specification

The specification of Anti v2.0. The compiler, the standard library and the
tests are built from it. `docs/v2-decisions.md` binds it, and a rule here that
differs from a decision there is a defect of this document.

Every rule has an id, such as `M-3` for rule 3 of memory, and is stated once.
A rule says what antic accepts, what it refuses and what a program prints or
does. "Refused" means antic exits with status 1 and prints one message. The
text in quotes after "refused" is the gist of that message, and the test of
the rule holds the exact text.

Where the inputs left a rule open, the rule takes the smallest option and
gives its reason. Eddie confirmed each such choice on 2026-12-02.

Contents:

- [Lexical structure and keywords](#lexical-structure-and-keywords)
- [Types and values](#types-and-values)
- [Expressions and statements](#expressions-and-statements)
- [Memory](#memory)
- [Functions, function types and closures](#functions-function-types-and-closures)
- [Classes, interfaces and Object](#classes-interfaces-and-object)
- [Errors](#errors)
- [Generics and constraints](#generics-and-constraints)
- [Modules, library files and C](#modules-library-files-and-c)
- [Concurrency](#concurrency)
- [Regular expression literals](#regular-expression-literals)
- [Format values, Sink and Text](#format-values-sink-and-text)
- [JSON save and load](#json-save-and-load)
- [Dev mode, release mode and memory checks](#dev-mode-release-mode-and-memory-checks)
- [Standard library](#standard-library)
- [Tooling](#tooling)
- [Definition of done](#definition-of-done)
- [Later list](#later-list)
- [Spec choices](#spec-choices)
- [Contradictions found](#contradictions-found)

## Lexical structure and keywords

`L-1`. Source is UTF-8. A byte order mark at its start is skipped. A CR LF
line end inside a literal reads as LF. A byte above 7F outside a literal or a
comment is refused: "a character outside ASCII stands in a literal or a
comment alone".

`L-2`. An identifier is ASCII letters, digits and `_`, and does not start
with a digit. A reserved word of `L-10` is no identifier.

`L-3`. Comments are `//` to the end of the line and `/* */`, which do not
nest. `///` and `/** */` document the next item, and `//!` and `/*! */` the
module. `////`, `/**/` and a comment that opens with `/***` are ordinary
comments. A doc comment where no item follows it is ignored.
`//#` and `//#!` are ordinary comments, since `anti doc --dev` is
later.

`L-4`. antic reads any whitespace between tokens. The layout of `anti fmt`
is a tab per level. The `{` of an item body stands on its own line, and the
`{` of a statement block on the line of its statement. `anti check` reports a file
that differs from it.

`L-5`. An integer literal is decimal or hex with `0x`, with `_` between
digits. A decimal literal other than `0` does not start with `0`, and `0b`
and `0o` are refused. A literal that does not fit its type is refused:
"`300` does not fit `u8`".

`L-6`. A float literal has digits on both sides of `.` and an optional
exponent, `1.0e9`. `1e9` is refused: "a float literal needs digits on both
sides of `.`".

`L-7`. A char literal `'q'` holds one Unicode scalar value and takes the
escapes of a string.

`L-8`. A string literal `"..."` takes the escapes `\n \r \t \\ \" \' \0
\xHH \u{H}`, where `\u{}` takes one to six hex digits. In a `str` and a
`char`, `\xHH` stops at 7F and `\0` is refused. A byte string takes both.

`L-9`. The prefixes are `r` raw, `b` bytes, `br` raw bytes, `f` format,
`rf` raw format, `x` hex bytes and `re` pattern. `#"..."#` delimiters stand
on every form but `x"..."`. `fr"` is refused: "`fr\"` is not a prefix,
write `rf\"`". `b"..."`, `br"..."` and `x"00 AB"` have the type `[]byte` and
point at constant memory. An assignment to an element of one, a compound one
included, is refused: "the bytes of a literal are read-only, take memory with
`alloc`". The literal stands in the place, in a constant, or in a local that
holds it and never changes. A slice written in the place and the pointer of a
`for p in &b` count as well.

`L-10`. The 41 reserved words:

```text
abstract alloc as assert break catch class concrete const continue defer
delete do else enum export extern fail false fn for if implements import
in inherits interface let none pub return self size_of struct switch tests
true try union while yield
```

`L-11`. The 14 contextual words, each a word only where it stands:
`align` after a struct or union name, `allow` before a statement or item,
`by` in a `for` range, `fatal` after `catch`, `framework` after `link`,
`keep` before a parameter, `link` at module level, `may` before `fail`
after a signature, `never` after `->`, `operator` before `fn` in a body,
`own` before a field, `packed` before `struct` or `union`, `super` after
`self.`, and `worker` before `fn`. Elsewhere each is an identifier.

`L-12`. The type names `bool byte char f32 f64 i8 i16 i32 i64 int str u8
u16 u32 u64` are identifiers that `anti.lang` declares. Every name of
`anti.lang` is visible in every module without an import. A declaration
that reuses a type name is refused: "`int` is a type name of `anti.lang`".
Any other name of `anti.lang`, such as `Match`, `Text` or `Error`, may be
declared again. The declaration hides it in its module, where `lang.Error`
still reaches it. A shadowed type name helps
no reader, and the other names stay free for programs.

`L-13`. `null` is refused: "write `none`".

`L-14`. The tokens beside the operators of C are `=> -> .. ... ?? as?`,
`+% -% *%` with `+%= -%= *%=`, `<` and `>` around type parameters with `>>`
closing two lists, `?` before a type, and `.{` of a direct import. `++`,
`--` and `?:` are refused.

## Types and values

`T-1`. The integer types are `i8 i16 i32 i64 u8 u16 u32 u64`. `int` is
`i64` and `byte` is `u8`: one type under two names.

`T-2`. The float types are `f32` and `f64`. Every place where a program can
see the bits of a float holds the canonical NaN `0x7fc00000` or
`0x7ff8000000000000`, on every target.

`T-3`. `bool` holds `true` or `false`. `char` is a 32-bit Unicode scalar
value.

`T-4`. `str` is a read-only view of bytes, a pointer and a length. `s.len`
is an `int` and `s.ptr` a `?*byte`, both read-only. A literal and the text
of `text.format`, `text.copy` and the readers of the library carry a NUL
after their length. `s[i]` is a `byte`. `s[lo..hi]` is a `str` with no NUL
after it. `==` compares the bytes of two texts, and `<` orders them byte by
byte.

`T-5`. `[N]T` is a fixed array, where `N` is a constant `int` of at least
1. `a.len` is a constant. `[]T` is a slice, a pointer and a length, with
`.len` and `.ptr`. `a[lo..hi]` of an array, a slice or a `str` takes both
bounds. `[]T { ptr: p, len: n }` makes a slice from a `?*T`.

`T-6`. A `struct` has C layout. A field takes a constant default, `x: f32 =
0.0`. A literal `S { x: 1.0 }` names fields, each at most once. A field it
leaves out takes its default, and a field without a default must be named:
"the literal of `Point` misses the field `y`". A struct of another module is
named `geo.Rect { }`. Two struct declarations are two types.

`T-7`. A struct body declares, after its fields, functions with `self`,
functions without `self` and constants. `self` is a pointer to the value.
`v.f()` passes `&v`, and `S.g()` calls a function without `self`.

`T-8`. `packed` before `struct` or `union` removes padding. `align(N)` after
the name raises the alignment to `N`, a constant power of two up to 4096. A
field `flags: u32 : 4` is a bitfield, and `_: u32 : 0` breaks the unit as in
C. A union holds no zero-width bitfield. `packed`, `align` and bitfields on
any other type are refused: "`packed` stands on a `struct` or a `union`".

`T-9`. A `union` has C layout, and its literal names exactly one field.

`T-10`. An `enum` is a named integer type over `c.int`, or over the integer
type it names, `enum Mode: u8 { Read = 1, Write = 2 }`. A value without `=`
is the one before it plus 1, the first 0. The expression after `=` is a
constant that may name the values before it. A value that does not fit the
type is refused. The body takes functions and constants after the values,
and `k.f()` passes `&k`. `Kind.Circle` names a value, and `geo.Kind.Circle`
one of another module.

`T-11`. A tuple `(int, str)` is an anonymous struct with C layout. `(a, b)`
makes one, `t.0` reads an element, and two tuple types with the same element
types in order are one type.

`T-12`. `*T` never holds `none`. `?*T` may, and is one pointer. `?T` of any
other type is the value and a flag byte with C layout, `struct anti_opt_<T>`
with `value` and `has` in the header. `?T` where `T` is a pointer type is
that pointer. `?fn(A) -> R` is a function value that may be `none`. `?*I`
of an interface `I` is two words and is `none` when its object word is
null.

`T-13`. Numbers never convert implicitly. `x as T` converts between number
types, `b as int` of a `bool` gives 1 or 0, and no number converts to
`bool`. `p as *U` views a pointer as a pointer to another type when both
types are plain data, which holds no class value and no interface pointer.

`T-14`. Six conversions are implicit. `*T` converts to `?*T`, `T` to `?T`
and `str` to `Format`. A class pointer converts to a pointer to its base. A
pointer to a struct or class converts to a pointer to an interface it
implements. A named function converts to a function value of its
signature.

`T-15`. The default value of each type:

| Type | Default |
|---|---|
| numbers | 0 |
| `bool` | `false` |
| `char` | U+0000 |
| `str` | `""` |
| `[]T` | the empty slice |
| `?T`, `?*T`, `?fn` | `none` |
| `[N]T` | `N` defaults of `T` |
| tuple | the default of each element |
| enum | its first value. An enum without values has none |
| struct | the default of each field. A struct with a field without a default has none |
| class | `T { }` of a class without a `construct`, or `T()` of one whose `construct` takes no parameters and cannot fail. Any other class has none |
| `*T`, interface pointer, `fn` | none |

An enum takes its first value, as C code reads a zeroed
enum.

`T-16`. `size_of(T)` is a constant `int`, the size on the target. It stands
in the length of an array type of a field or a local.

`T-17`. A struct, a tuple, an array and a `?T` get a default `==` and a
default `hash` when every part has `eq` and `hash`. `==` compares part by
part in order, a `str` by its bytes and a pointer by its address. A union
has no default `==`. `x.hash()` gives a `u64`. A number hashes through the
finalizer of MurmurHash3, with zero of either sign as one value. A `str`
hashes its bytes, a pointer its address and an aggregate its parts in
order. Two values equal by `==` hash alike.

`==` and `!=` take a `?T` beside a `T` on either side: the `T` converts to
the `?T` by `T-14`, and the two compare. A `none` is therefore equal to no
`T`. For a `v` of type `?int` that is `none`, `v == 5` is false and `v != 5`
is true. A literal takes its type from the `T`. A `??T` compares with a `?T`
and a `T` in the same way. `v == 5` narrows nothing, and `v < 5` is refused:
"`v` may be `none`, test it before reading it".

`T-18`. No type gets a default `<`. Numbers, `char` and `str` have `<`, and
a struct or class gives `operator fn lt`.

## Expressions and statements

`S-1`. Operators bind as in C with these levels, loosest first: `||`, `&&`,
`|`, `^`, `&`, `== !=`, `< <= > >=`, `??` from the right, `<< >>`,
`+ - +% -%`, `* / % *%`, `as` and `as?`, then the unary `- ! ~ & *`. `-x as
u8` is `(-x) as u8`.

`S-2`. The operands of an operator and the arguments of a call run from left
to right. An assignment computes its place before its value.

`S-3`. `/` on integers truncates toward zero, and `%` takes the sign of
the dividend. `>>` is arithmetic on a signed type and logical on an
unsigned one. `B-1` and `B-2` give overflow, division by zero and shifts in
each mode.

`S-4`. `+% -% *%` wrap in every mode, and `+%= -%= *%=` assign the wrapped
result.

`S-5`. The compound assignments `+= -= *= /= %= &= |= ^= <<= >>=` take
numbers alone and call no `operator fn`. `a += b` on a type with `operator
fn add` is refused: "`+=` does not apply to `Money`". A
compound assignment never hides a call, so a game writes `pos = pos +
vel`.

`S-6`. `&x` takes the address of a local, a parameter, a field, an element
or a module variable. `*p` reads through a pointer. There is no pointer
arithmetic beyond indexing a slice.

`S-7`. `a ?? b` gives the value of the `?T` or `?*T` `a`, or `b` when `a` is
`none`. `b` runs only when `a` is `none`.

`S-8`. A struct literal and a struct that a call gives have an address
until the end of their statement. So `Vec2 { x: 1.0 }.length()` and an
operator on two literals work. A class literal that is no `let`, no
field default, no element and no operand of `alloc` is refused: "a class
value is made in a `let`, a field, an element or by `alloc`".

`S-9`. `let` declares a local and requires a value. Its type is written or
taken from the value. A name declared again in the same block is refused,
and an inner block may shadow it.

`S-10`. `const` declares a constant at module level, in a block and in a
struct, enum or class body, where `T.NAME` reaches it. A constant
expression holds literals, constants, enum values, `size_of`, the
arithmetic, bit and comparison operators and `as` between numbers. A
constant whose arithmetic leaves its type is refused: "`100 + 100` does not
fit `i8`". An `f"..."`, a `re"..."` and a call are no constant expressions.

`S-11`. `let (a, b) = e;` takes a tuple apart, and `for (a, b) in e` takes
each element apart. Nowhere else is a tuple taken apart, and a nested form
is refused.

`S-12`. `let v = e else { };` binds the value of the `?T` or `?*T` `e`. The
block runs when `e` is `none` and must leave: by `return`, `fail`, `break`,
`continue` or a call of a `-> never` function. A block that can reach its
end is refused: "the `else` of `let` must leave the block".

`S-13`. `if`, `else if` and `else` take a `bool`. `if let v = e { }` binds
the value of a `?T` or `?*T`, and `else if let` continues a chain.

`S-14`. `p != none` narrows a local or a parameter `p` of type `?T` or
`?*T` to its value in the block it guards, and through `&&`. After `if p ==
none { }` whose block leaves, `p` is narrowed for the rest of the block. An
assignment to `p` ends the narrowing. A field is never narrowed: "`n.next`
may be `none`, check it or use `?*T`". A function literal does not see the
narrowing of a name it captures.

`S-15`. `switch` takes an integer, an enum, a `char` or a `str`. An arm
names one or more constant values, `Dir.Left, Dir.Up => turn(),`, and
`else` takes the rest. An arm is a statement or a block. A value named in
two arms is refused. A `switch` on an enum without `else` names every
value: "the `switch` misses `Dir.Down`". A `switch` on a `bool` or on a
value of a type parameter is refused. A `switch` on a `str` compares the
bytes, arm by arm in order.

```anti
import anti.io;

enum Dir { Left, Right, Up, Down }

fn name(d: Dir) -> str
{
	switch d {
		Dir.Left, Dir.Right => { return "across"; },
		Dir.Up => { return "up"; },
		Dir.Down => { return "down"; },
	}
}

fn main() -> int
{
	io.println(name(Dir.Up));
	return 0;
}
```

```text
up
```

`S-16`. A `switch` whose every arm and `else` leave ends the path of its
function. A `while true do { }` without a `break` of its own ends it as
well. A function with a result whose end is reachable is refused: "`name`
can reach its end without a `return`".

`S-17`. `while cond do { }` is the one conditional loop. `break` and
`continue` reach the innermost loop.

`S-18`. `for i in lo..hi { }` visits `lo` up to and excluding `hi`. `lo` and
`hi` are integers of one type and run once. `by k` takes a constant that is
not 0, and a negative `k` visits the same values in reverse order. `for
0..n { }` names no variable. `by 0` is refused: "the step of `by` is not
0".

`S-19`. `for x in e` over an array or a slice gives a copy of each element,
and `for i, x in e` gives the index as well. `for p in &e` gives a `*T` to
each element. The loop variable is read-only: "`x` is a copy, write `for x
in &e`". Over a `List` the message of an index writes `for i, x in l.items()`.

`S-20`. `for x in e` over a value whose type has `operator fn iter` calls
`iter` once and then `next` of the iterator until it gives `none`. Over a
value whose type has `operator fn next` it calls `next` directly. `x` is
what `next` gives inside its `?`: a copy for `?T`, a pointer for `?*T`.

`S-21`. `defer statement;` runs its statement at every exit of its block,
the last `defer` first. `return`, `break`, `continue`, `fail`, `try` and
`defer` inside it are refused, apart from a `break` or a `continue` of a
loop inside the same statement. A failing call inside it is a statement
with `catch`.

`S-22`. A block keeps one stack of its defers and its class values, in the
order the block reaches them. At the exit of the block the stack runs from
the top: the last `defer` or class value first. A `defer` runs its
statement, and a class value is torn down.

```anti
import anti.io;

class Noisy
{
	pub name: str = "",

	fn destruct(self) { io.println(self.name); }
}

fn main() -> int
{
	let a = Noisy { name: "a" };
	let b = Noisy { name: "b" };
	defer io.println("defer");
	return 0;
}
```

```text
defer
b
a
```

`S-23`. `assert(cond)` and `assert(cond, "text")`, whose text is a string
literal, trap in dev mode when `cond` is false and vanish in release. A
call in the condition is the warning `assert-call`.

`S-24`. An expression statement is a call or an assignment. Any other
expression as a statement is refused: "a statement is a call or an
assignment".

`S-25`. `allow(name, "reason")` silences one warning. It stands before a
statement, last in the header of a declaration, or at the top of the file
followed by `;`. A clause that silences nothing is the warning
`unused-allow`, and an unknown name is refused.

## Memory

`M-1`. Values own nothing. Numbers, `bool`, `char`, structs, tuples,
arrays, slices, `str`, pointers, interface pointers, function values and
`?T` copy as bytes, and the compiler never frees one.

`M-2`. A class value stays where it is made. It is made in a `let`, as an
inline field of a class, as an element of an array, or by `alloc`. It is
never copied, moved, returned, assigned or passed by value: "a class value
cannot be copied, pass `&x`". Code reaches it through `*T`, and `x.f()`
passes `&x`. A struct, a tuple, a union and a `?T` never hold a class value.
`G-7` gives the one place a type argument holds one.

`M-3`. An array of class values is made by `alloc [n]T`, or by an array
literal or a repeat whose elements are `T { }` or `T()`. Each element is
made in place. The class of an element has the default of `T-15`.

```anti
import anti.io;

class Enemy
{
	pub state: str = "asleep",
}

fn main() -> int
{
	let wave = [Enemy { }; 8];
	wave[0].state = "awake";
	io.println(wave[0].state);
	io.println(wave[1].state);
	return 0;
}
```

```text
awake
asleep
```

`M-4`. A class value made by a `let` is torn down at the exit of its block,
by `S-22`. The elements of an array of class values are torn down last to
first.

`M-5`. `alloc T { fields }` and `alloc T(args)` make a struct or class on the
heap and give `*T`. `alloc [n]T` gives a `[]T` of `n` default elements, and
`T` must have a default: "`*Enemy` has no default, write `alloc [n]?*Enemy`".
A negative `n` traps in dev mode. `alloc T(args)` of a `construct` that may
fail is a failing call, and its failure frees the memory. When memory runs
out the program ends with `out of memory` on the standard error.

`M-6`. `delete(p)` takes a `*T`, a `?*T`, a `[]T`, a `str` or an interface
pointer. It runs the teardown of the object, or of each element of a slice,
and frees the memory. `delete` of `none` does nothing. `delete` of `&x`, of
a string literal and of a pattern literal is refused: "`delete` takes memory
from `alloc`".

`M-7`. The compiler writes one teardown per class. It runs `destruct` and
then deletes each `own` field. It then tears down each inline class field,
in reverse order of declaration, and last runs the teardown of the base. A struct
has no teardown.

`M-8`. `own` stands on a field of a class whose type is `*T`, `?*T`, an
interface pointer, `[]T`, `str`, or a `List`, `Map` or `Set` of
`anti.collection`. On `[]T` and on a collection it deletes each element
that is a pointer, an interface pointer, a slice or a `str`, then the
storage. `own` anywhere else is refused: "`own` stands on a field of a
class".

`M-9`. `=` into an `own` field frees nothing. The program deletes the old
value first, and the memory checks report a value it loses.

`M-10`. Heap text is text that `text.format`, `text.copy`, `text.join`,
`text.lower`, `text.upper`, `text.to_c`, `io.read_line`, `fs.list` and the
reader of `anti.json` under `own` give. `text.copy` of a literal gives heap
text. An `own` place and a collection under `own` hold heap text alone. A
literal text there is refused: "an `own` place holds heap text, write
`text.copy("zed")`". That covers a literal, `=`, a call that stores an
element, a constant, either side of a `??`, and a local that holds a literal
and never changes. The default of an `own` field of type `str` is `""`, which
a free leaves alone. An `own []byte` refuses the bytes of a literal the same
way: "an `own` place holds memory of `alloc`, and the bytes of a literal are
constant". A part of a text, a text of a `mem.Arena` or any other literal
deleted through one is a bad free, which the memory checks report.

`M-11`. A local reference is any of these:

- `&x` of a local or a parameter, or of a field or an element of one.
- A slice of a local array, and the `*T` of `for p in &a` over one.
- `&` or a slice taken through a local reference.
- A struct, tuple, array or `?T` value that holds a local reference.
- A local bound to a local reference.
- The result of a call whose result type holds a pointer, when an argument
  at a parameter without `keep` is a local reference.

The scope of a local reference is the block of the shortest-lived local it
reaches. A type holds a pointer when it is `*T`, `?*T`, `[]T`, `str`, an
interface pointer, or an aggregate with a part that holds one.

At a parameter without `keep`, a local reference stands only as the
argument itself. An argument that holds one inside an aggregate, or that
points at a place holding one, is refused there. The receiver of a call is an
argument too. For a value that the call writes, the message is "`Pair { ... }`
holds the local reference `&x`, let `read` take `&x` itself". For a place and a
receiver it names the way out: "`h` holds the local reference `&c`, and `close`
could keep it, make `c` with `alloc` and `defer delete(c)` before `h`, and store
`c`". A function value and a format value are exempt, since `F-7` and `W-2` keep
their contexts in the call.

`M-12`. The check `escaping-local` refuses these uses of a local
reference: a `return` from its function, and a store by `=` into a field
or an element of a place outside its scope. It refuses a store into a
module variable and an assignment to a local of a block outside its scope.
It refuses an argument at a `keep` parameter, and an argument of `M-11`
that holds one at a parameter without `keep`. The message names the local and
the line where it ends: "`&e` refers to the local `e`, which ends at line
9".

The locals and the `defer` statements of one block end last to first. A `=`
that gives a place of a local a reference to a later local of its block is
refused where one of two reads the place after that local has ended. The
first is a `destruct` of the module that reads through it: of the class of
the earlier local, of a class above it or of an inline part. The message is
"`&c` refers to the local `c`, which ends before the `destruct` of `h` reads
it, declare `c` before `h`". The second is a `defer` before the later local
that reads through the place. It may also give the place to a function of the
module whose body reads through that parameter. It is refused with
"`&c` refers to the local `c`, which ends before the `defer` at line 9 reads
it, declare `c` before the `defer`". The `=` passes where a statement that
runs after it may give the place another value. After a `return` that stands
between the two, it is refused, and the message says "reads it at the
`return` at line 7". A `return` under a condition that asks for the place alone,
`if h.m == none`, does not count. A read counts where it runs for certain once
the place holds the reference. Of the conditions, only a comparison of the place
with `none`, `if let` and `let` with `else` are certain. No run-time check covers
frames.

`M-13`. `keep` before a parameter says the function may store it. It stands
on a parameter whose type holds a pointer or is a type parameter, `keep
self` included. On any other parameter it is refused: "`keep` stands on a
parameter that holds a pointer". The mark is part of the signature. An
interface function declares it, and an implementation or a `concrete fn`
has the marks of the function it fills. The marks must be
equal, since a signature matches as a whole.

`M-14`. Each body is checked against its own signature. A value is derived
from a parameter by `&`, a slice, a literal or a local bound to it. A
parameter without `keep` and its derived values may be read, written
through, passed to a parameter without `keep` and returned. A store into a
field, an element, a module variable or a captured local of an outer
function is refused. So is an argument at a `keep` parameter: "`e` is not
marked `keep`, so `add` cannot store it". A pointer read from a field
through it is not derived from it, which `M-11` keeps sound by refusing a
local reference inside an argument.

A parameter without `keep` may stand in a part of an argument, as in `let h =
Holder { at: p }; store(&h);`. The call is refused where every run of the body of
`store` stores that part: "`p` is not marked `keep`, so `store` cannot store it".
What takes a store back, by the next paragraph, opens the call as well. Where
`store` only reads the part, or stores another one, the call passes. So does a
store into a local of the function that makes the call.

The value of a call may stand as an argument though it holds a local reference. It is
refused where every run of both bodies stores the reference past the local. The
message is "`stash` stores `h.p`, which is `&x`, and `x` ends at line 12, make `x`
with `alloc`", or "put `x` in an object of `alloc`" for a local that is no class,
struct or array. A body that antic does not see, and a store under a condition or in a
loop, refuse nothing. One loop is an exception: `for h in once(&x) { stash(h); }` is
refused as well. It walks an iterator that a call or a literal gives by value and that
holds the reference itself. Its `next` puts the reference in every element, changes
nothing but numbers in the iterator, and uses `self` for the fields alone. The store is the one statement of the loop that
may change a pointer. After a store, and after a value is made, everything takes it
back but a statement that surely changes no pointer in an object. That is a read, a
new object, an `=` or a compound `=` to a place whose type can hold no pointer, and a
call of a function of the module that holds no other statement. So is a text that
`anti.io` writes. The place is a name, a field or an element, and behind a pointer or
a slice it is a field of a struct or a class. So `*p = 0;` and `xs[i] = 0;` of a slice
take the store back, as the number may be a part of a union. Four more writes do. One
goes to a part of a union with a pointer, and one to an object that the module views
as another type with `p as *U`. One goes to plain data that a function of another
module or a function value gives a pointer to. The last writes a `u8`, an `i8`, a
`bool` or an enum of one of them, as those meet any memory. A field of a class of such
a type is no part of it, since no view shows a class.

The parameter of a function literal that `with` of a `thread.Locked` runs is
held to more. Every value with a pointer that is read out of it is a part of
it, through a call, a field, an element and a loop. No part leaves the
literal: "`q` may be a part of `v`, which `with` unlocks at line 9". It may go
back into the value of its own lock and into a local of the literal, by `=` or
by a function of `anti.collection`. The local then holds a part. So does an
object that the literal makes with `alloc`, as in `c.at = v.best; v.best = c;`,
until a statement hands it to something other than the value. Any other
parameter with `keep` refuses a part, that of a `construct` too: "`p` may be a
part of `v`, which `with` unlocks at line 9, and `put` may store it anywhere, so
assign it to a field or put it in a `List`". The `push` of a class below `List`
is such a function, also through a `*List`. A function literal that stands in a
call beside a part gets parts as well, as in `v.each(fn(x) { })`. A number and a
`text.copy` leave. So does a `*Channel`, a `*Locked` or a `*Atomic` that stood in
the value, since each guards itself. The address of one that is a part of the
value stays. A `T` leaves a generic, and `G-7` judges its argument.

```anti
import anti.collection.{List};

class Enemy
{
	pub hp: int = 10,
}

class Wave
{
	own enemies: List<*Enemy>,

	pub fn add(self, keep e: *Enemy) { self.enemies.push(e); }
}

fn spawn(w: *Wave)
{
	w.add(alloc Enemy { hp: 3 });
}
```

`spawn` passes heap memory. `let e = Enemy { }; w.add(&e);` is refused by
`M-12`, since `add` keeps `e`.

`M-15`. A function type carries no `keep` mark. A named function with a
`keep` parameter is no function value: "`add` keeps a parameter, so it is
no function value". A call through a function value keeps nothing.

`M-16`. The library file carries the `keep` marks with each signature. A
change of a mark changes the digest of the file, so `anti build` compiles
every module that imports it again. The file also carries what each body does
with the parts of its parameters, which the last rule of `M-14` reads.

`M-17`. A pointer parameter of an `extern fn` without `keep` is lent: C
reads it during the call alone. `keep` on one refuses a local reference
there.

`M-18`. Outside the checks of `B-1` and `B-7`, the compiler adds a call
where the source shows none in seven places alone:

1. an operator hook,
2. an iteration hook,
3. a teardown at the exit of a block or in `delete`,
4. the delete of a handled error,
5. the compile of the pattern literals before `main`,
6. `to_text` when a format value is written,
7. the `Error` that `fail "text"` and `fail f"..."` allocate, with its copy
   of the message.

The library adds four. The first `tone`, `load` or `music` opens the audio
device. The end
of the loop of `frames()` closes the window, and the loop updates the
music. Dev mode traps a collection changed under a loop. Each has its
test. A further test reads the IR of a program that uses none of the
eleven, and finds no call it did not write.

`M-19`. `M-11` has three costs, each with its form:

- A getter that returns a pointer gives a local reference when its object
  is a local, and a field read does not. `list.push(lv.target_of())` is
  refused and `list.push(lv.target)` passes. A pointer the object does not
  own is read from its field.
- `keep` refuses every local reference, whatever outlives what. In `main`,
  `world.add(&player)` of two locals is refused. State that lives as long
  as the program and is shared by pointer comes from `alloc`, as
  `let player = alloc Player { };` with `defer delete(player);`.
- A struct that holds a local reference is used where it stands. A call of
  one of its functions passes `&v`, which points at a local reference, so
  `M-11` refuses it. Its parts are passed alone.

## Functions, function types and closures

`F-1`. `fn name(a: T, b: T = 2) -> R { }` declares a function. A function
without a result writes no `->` and returns with `return;`. One scope holds
one function per name: "`area` is declared twice".

`F-2`. A default value is a constant expression. A parameter with a default
stands after every parameter without one. A call through a function value
gives every argument. There are no named arguments.

`F-3`. `-> never` marks a function that does not return. A reachable end
and a `return` in it are refused, and its call ends the path of its caller.

`F-4`. `main` is `fn main() -> int`, `fn main(args: []str) -> int` or `fn
main(args: []str, env: []str) -> int`. Its result is the exit status.

`F-5`. A function type is `fn(A) -> R`, `fn(A) -> R may fail` or `worker
fn(A) -> R`. A value of the first two is two words, the code and a context.
A named function has an empty context. A `worker fn` value is one word.

`F-6`. A function literal `fn(x) { }` stands as an argument at a parameter
of function type alone, and takes its types from that parameter. It
captures the locals it names by reference. A literal anywhere else is
refused: "a function literal stands as an argument". `break` and `continue`
inside it reach a loop inside it. A literal of a `may fail` type may use
`try`.

```anti
fn each(xs: []int, f: fn(int) may fail) may fail
{
	for x in xs { try f(x); }
}

fn count_positive(xs: []int) -> int may fail
{
	let hits = 0;
	try each(xs, fn(n) may fail {
		if n < 0 { fail "a negative entry"; }
		hits += 1;
	});
	return hits;
}
```

`F-7`. A parameter of function type is called, passed on as an argument, or
captured by a literal that is itself an argument. Storing it, returning it
and binding it to a local are refused: "the function parameter `f` is
called or passed on".

`F-8`. A field, a module variable, a local and a result of function type
hold a named function, or `none` in a `?fn`.

`F-9`. A `worker fn` value is always a named worker, so a field may hold
one. A function literal is never a worker.

`F-10`. A function type is no type argument: "`fn(int)` is no type
argument".

`F-11`. In an `extern fn` and an `export fn` a function type is a C function
pointer, and a named function alone passes there. A `may fail` function type
is refused there.

`F-12`. `x.f(args)` on a struct, class or enum value passes `&x` as `self`,
and on a pointer passes the pointer. `x.f` without a call is refused: "call
`f`, a function of a value is no function value". Where the call lacks its
brackets alone the message ends with "write `x.f()`". A bound
function would be a closure that outlives its statement.

## Classes, interfaces and Object

`C-1`. `class Name inherits Base implements I, J { }` declares a class. It
has at most one base, `anti.lang.Object` when `inherits` is absent, and any
number of interfaces. A base of another module is `geo.Shape`.

`C-2`. The first word of an object points at the table of its class. The
fields of the bases follow, from the root down, then the class's own fields
in order of declaration, with C alignment. `packed`, `align` and bitfields
do not stand on a class.

`C-3`. A field is `name: T = default`, `pub` or private, and `own` by `M-8`.
An inline class field without a default is made by `T { }` or `T()` and
needs the default of `T-15`: "the field `body` needs a value, `Body` has a
`construct` with parameters".

`C-4`. An item and a member are `pub` or private to their module. A private
member is visible in its whole module. A member of another module without
`pub` is refused: "`hp` is private to `game.units`". A class
of another module with a private abstract function cannot be inherited
outside its module, since no class there can fill it.

`C-5`. Every function with `self` of a class stands in its table. A function
without `self` is called as `T.f()`, and a constant as `T.NAME`.

`C-6`. `abstract class` holds at least one `abstract fn`, which takes `self`
and has no body. A class with a function without a body is refused unless
abstract. An abstract class is never made: "`Shape` is abstract". A class
that is not abstract fills every abstract function it inherits: "`Circle`
does not fill `area`".

`C-7`. `concrete fn` replaces an inherited function with the same name and
signature, `may fail` and `keep` marks included, and keeps its visibility.
A function with the name of an inherited one without `concrete` is refused,
and so is `concrete` without one.

`C-8`. `self.super.f()` calls the body of the base directly, and is refused
when that function is abstract.

`C-9`. A class with a `construct` is made by `T(args)` alone, `T()`
included. A class without one is made by `T { fields }` alone, which names
only `pub` fields outside the module. The other form is refused: "`Circle`
has a `construct`, write `Circle(...)`". A class has one `construct`. The
defaults fill the fields, then `construct` runs.

`C-10`. A `construct` that needs its base calls `self.super.construct(args)`
as its first statement. A class whose base has a `construct` with
parameters has a `construct` that calls it first: "`Circle` must call the
`construct` of `Shape`". A `construct` over any other base that leaves the
call out keeps the defaults of the base's fields. A base
whose `construct` takes parameters is never left half made. Every path of a `construct` that succeeds assigns
every field without a default.

`C-11`. `construct` may fail. A `construct` that fails tears down every
field already set and each base whose `construct` finished, in reverse
order. Its own `destruct` does not run.

`C-12`. `destruct` takes `self` alone and cannot fail: "`destruct` cannot
fail". A class has at most one.

`C-13`. `interface Name { fn f(self, x: int) -> R; }` holds functions alone,
with no field, no body and no constant. Each function takes `self` and is
public.

`C-14`. A class or a struct that names an interface after `implements`
gives each of its functions as a `pub fn` with the same name and signature.
A struct implements interfaces too, as the design's
`Label` and the interface `Text` need. A class implements the interfaces of
its base as well. Two interfaces of one type with a function of one name
and two signatures are refused.

`C-15`. A pointer to an interface is two words, the object and a table.
`*C` converts to `*I` when `C` or a base of `C` implements `I`. The table
holds the teardown of the type at entry 0, the type id at entry 1, and the
functions in order of declaration. The module of the type writes one table
per interface, and the module of a generic copy writes the tables of the
copy. No conversion goes from one interface to another.

`C-16`. A call through an interface pointer calls its table entry with the
object. `delete(i)` runs entry 0 and frees the object. `==` between two
interface pointers compares the objects.

`C-17`. `p as? *C`, where `p` is a class pointer or an interface pointer and
`C` a class, gives a `?*C`: the object when its class is `C` or below `C`,
and `none` otherwise, a struct object included. It reads the type id of
the class table or of the interface table. `as?` to an
interface or to a struct pointer is refused, since it needs a table per
type and interface at run time. `as?` to a class that cannot hold the
object is refused: "`Square` is no class below `Circle`".

`C-18`. A class pointer converts to a pointer to its base implicitly and to
a class below it through `as?` alone. `==` on pointers is identity.

`C-19`. `anti.lang.Object` gives every class four members.
`type_name()` gives the name with its module path, such as `app.Circle`.
`to_text(out)` writes that name into a `*Sink`, and a class replaces it.
The other two are the teardown of `M-7` and the type test of `C-17`.
`Object` is never made.

`C-20`. `operator fn` in a struct or class body names one of `eq lt hash
add sub mul div neg index set_index iter next`. Another name is refused and
the message lists the twelve. A hook with the wrong signature is refused,
and the message gives the right one.

| Hook | Signature in a struct | Operator |
|---|---|---|
| `eq` | `(self, o: T) -> bool` | `==`, and `!=` |
| `lt` | `(self, o: T) -> bool` | `<`, and `> <= >=` |
| `hash` | `(self) -> u64` | `x.hash()` |
| `add sub mul div` | `(self, o: T) -> T` | `+ - * /` |
| `neg` | `(self) -> T` | unary `-` |
| `index` | `(self, i: I) -> V` | `e[i]` |
| `set_index` | `(self, i: I, v: V)` | `e[i] = v` |
| `iter` | `(self) -> I` | `for x in e` |
| `next` | `(self) -> ?T` or `(self) -> ?*T` | `for x in e` |

In a class, `eq` and `lt` take `o: *T`, and `add sub mul div neg` are
refused, since a class value is never returned. The type of the left
operand alone decides. `a.add(b)` calls the hook by name.

`C-21`. A class compares by identity unless it gives `operator fn eq`. A
class gives `hash` with `operator fn hash`, and has no other default hash.

```anti
import anti.io;

interface Drawable
{
	fn draw(self);
}

abstract class Shape
{
	pub x: f32 = 0.0,

	pub abstract fn area(self) -> f32;

	pub fn move(self, dx: f32) { self.x += dx; }
}

class Circle inherits Shape implements Drawable
{
	r: f32 = 1.0,

	fn construct(self, r: f32) may fail
	{
		if r <= 0.0 { fail "the radius must be positive"; }
		self.r = r;
	}

	concrete fn area(self) -> f32 { return 3.0 * self.r * self.r; }

	pub fn draw(self) { io.println(f"circle at {self.x}"); }
}

struct Label implements Drawable
{
	text: str = "",

	pub fn draw(self) { io.println(self.text); }
}

fn main() -> int
{
	let c = Circle(2.0) catch fatal;
	let l = Label { text: "score" };
	c.move(1.0);
	let all: [2]*Drawable = [&c, &l];
	for d in all { d.draw(); }
	let s: *Shape = &c;
	if let k = s as? *Circle { io.println(f"{k.area()}"); }
	return 0;
}
```

```text
circle at 1
score
12
```

## Errors

`E-1`. `may fail` after a signature, `fn f() -> int may fail`, marks a
function that can fail. `fail e;` leaves with the `*Error` `e`.
`fail "text";` and `fail f"...";` leave with a new `Error` of code 0. Its
message is a heap copy of the text. A subclass of `Error` leaves as
`fail alloc regex.BadPattern(1, text);`.

`E-2`. A call of a function that may fail carries `try` or `catch`. A bare
one is refused: "`parse_int` may fail and its error is not handled".

`E-3`. A failing call stands in four places alone: as a statement, as the
value of a `let`, as the right side of `=`, and after `return`. An arm of a
`switch` is a statement. Anywhere else it is refused, inside an operand, a
condition, an argument, the braces of an `f"..."` and `+=` included: "a
failing call stands as a statement, a `let`, an assignment or after
`return`".

`E-4`. `try f()` hands the error on to the caller. It stands in a function
or a literal that may fail alone: "`try` needs a function that may fail".

`E-5`. `catch e { }` handles the error and binds `e: *Error` in its block.
`catch { }` binds no name. Where the place takes a value, the block ends
with `yield v;` or leaves. Where the call is a statement, the block may
reach its end or end with `yield;`. `yield` outside a handler is refused.

`E-6`. `catch fatal` ends the program. It writes the text of the error to
the standard error and exits with the code of the error, or 1 for code 0.
No `defer` runs.

`E-7`. The handler deletes the error it binds at every exit, unless
`fail e;` hands it on. `e` is lent by `M-14`: storing it is refused.

`E-8`. `anti.lang.Error` is a class with `pub code: int`, `pub own message:
str`, `pub own cause: ?*Error`, `pub at: SourceLocation` and the frames of a
trace. `Error(code, message)` copies the message. `e.to_text(out)` writes
`error N: message`, or the message alone for code 0, then each cause on a
line of its own, then the frames. `e.print()` writes that text to the
standard error, and `e.fatal()` does it and ends the program as `E-6` does.
A library subclasses `Error`, and a handler tests with `as?`.

`E-9`. The first `fail` of an error writes `at`, the file, line, column,
function and module of the `fail`. When backtraces are on it writes the
frames. `fail e;` of a handled error keeps them.

`E-10`. A function that may fail has the C form `?*Error f(args, R *out)`,
and the header writes it.

`E-11`. A call through a value of type `fn(A) -> R may fail` is a failing
call. A `construct` that may fail makes `T(args)` and `alloc T(args)`
failing calls.

`E-12`. A function that may fail and holds no `fail` and no `try` is the
warning `never-fails`. A name bound by `catch` that hides a variable is the
warning `shadowed-catch`.

```anti
import anti.fs;
import anti.io;
import anti.text;

struct Config
{
	size: int = 0,
}

fn load(path: str) -> Config may fail
{
	let f = try fs.open(path);
	defer f.close();
	let size = try f.size();
	if size == 0 { fail "empty configuration"; }
	return Config { size: size };
}

fn main() -> int
{
	let n = text.parse_int("12x") catch e {
		io.eprintln(f"bad number: {e.message}");
		yield 0;
	};
	let c = load("app.conf") catch fatal;
	io.println(f"{n + c.size}");
	return 0;
}
```

## Generics and constraints

`G-1`. Functions, structs, classes and interfaces take type parameters
between `<` and `>`. In an expression, `<` after a name opens type
arguments when a list of types closed by `>` follows. The token after the
`>` is then `(`, `.` or `{`. `>>` closes two lists.

`G-2`. A constraint follows `:` and is an interface, a hook name of `C-20`
or one of the built-in constraints `Float`, `Text` and `Default` of
`anti.lang`,
combined with `+`: `K: eq + hash`. The body is checked against its
constraints where it is written, and each use where it stands. A use that
misses a constraint is refused: "`Point` has no `lt`, which `max` needs".

`G-3`. A parameter without constraints is stored, copied, passed on and
measured with `size_of`.

`G-4`. A type meets a constraint in these cases:

| Constraint | Met by |
|---|---|
| `eq`, `hash` | numbers, `bool`, `char`, `str`, pointers, and an aggregate of `T-17`. A struct or class with the hook |
| `lt` | numbers, `char`, `str`. A struct or class with the hook |
| `add sub mul div` | numbers. A struct with the hook |
| `neg` | signed integers and floats. A struct with the hook |
| `index set_index iter next` | a struct or class with the hook |
| an interface `I` | a struct or class that implements `I`, and `*S` or `*C` where it does |
| `Float` | `f32` and `f64` |
| `Text` | numbers, `bool`, `char`, `str`, enums, every class and `*C` of one, a struct that implements it |
| `Default` | a type with a default of `T-15` |

A pointer to a struct or class meets the interfaces of its
type, so a generic over `*Circle` calls `draw` through the pointer.

`G-5`. A copy calls a function of an interface constraint directly, with no
table. `x.f()` on `x: T` passes `x` when `T` is a pointer and `&x`
otherwise.

`G-6`. A type argument is any type but a function type. A class is a type
argument by `G-7` alone.

`G-7`. A type parameter is in place in a generic when the body uses its
values in four ways alone. They are an inline field of a class, a value
behind `*T` or `?*T`, `alloc T { }`, `alloc T()` and `delete`, and the
argument of a generic whose parameter is in place. A parameter, a result, a local, an `=`, a
`[]T` and a `T` inside a struct, tuple, array or `?T` copy it. A class is a
type argument only at a parameter that is in place: "`List<T>` copies `T`
in `push`, so `Enemy` is no type argument of it". A generic whose body hands a
`T` out of a lock, by `M-14`, takes no type that holds a pointer: "`pop<T>`
hands a `T` out of `with`, so `str`, which holds a pointer, is no type argument
of it, use a number, a struct without pointers or a `*Channel`". The library file carries
the flag, and the flag is part of its digest, so a change of it makes `anti
build` compile every importer again. Generics of one module that use each other start
in place, and each copying use removes the flag until none changes.

```anti
import anti.thread;
import anti.collection.{List};

fn grow(q: *thread.Locked<List<int>>)
{
	q.with(fn(l) { l.push(1); });
}
```

`Locked<T>` holds its `T` as an inline field, so `List<int>` is its type
argument. `List<Enemy>` is refused, and `List<*Enemy>` holds pointers.

`G-8`. Each use with concrete arguments compiles a copy. Two uses with the
same arguments are one type in every module. A generic that nothing uses
compiles to nothing. A dev build marks each copy link-once, and a release
build merges copies with identical code. A generic whose copies name ever
deeper copies of it is refused, whether a field, a base, a signature or a body
names them. The message stands at the generic, or where the module asks for the
first copy of a generic of another module.

`G-9`. Type arguments are inferred from the arguments of a call and from
the field values of a struct literal. Inference walks up the bases of a
class pointer. A literal beside a type parameter takes the type the other
arguments fix, so `math.clamp(x, 0.1, 0.9)` with `x: f32` calls
`clamp<f32>`. A call of literals alone takes `int` or `f64`. Where nothing
gives them, the arguments are written out.

`G-10`. A library file carries the checked tree of every generic and of
every private function its body reaches. The symbol of each copy carries
the digest of its tree. `anti build` refuses two library files that name
two digests of one generic: "two versions of `List` reach this program".
A module variable is never copied. A copy of a generic, and a private
function it copies, name the one variable of its module by its symbol.

`G-11`. A generic function may fail. A generic struct or class declares
hooks, and every copy has them. A function of a class takes no type
parameters of its own: "a function of a class takes no type parameters of
its own". A `worker fn` takes none either.

`G-12`. `f"{x}"` with `x: T` needs `T: Text`.

```anti
import anti.io;

fn max<T: lt>(a: T, b: T) -> T
{
	if a < b { return b; }
	return a;
}

struct Pair<A, B>
{
	first: A,
	second: B,
}

fn main() -> int
{
	let p = Pair<int, str> { first: 3, second: "three" };
	io.println(f"{max(p.first, 2)} {p.second}");
	return 0;
}
```

```text
3 three
```

## Modules, library files and C

`P-1`. One file is one module. A module path is dotted lowercase
identifiers that mirror its directory under a root. `-I <dir>` names a
root, under which module `a.b` is `a/b.anti`, and the standard library is
the last root. A segment of a path is no reserved word. A library module
whose path has one segment is the warning `single-segment-path`, since one
segment is for the files of a program.

`P-2`. `import a.b;` makes `b` the name of the module. `import a.b as c;`
renames it. `import a.b.{X, y};` makes the listed public items visible
without the name, and the module stays reachable as `b`. A listed name that
clashes with a name of the file is refused, naming both. A file imports a
module once. The imports come first in a file, after any file-level
`allow`.

`P-3`. Two modules that import each other, at any depth, are refused, and
the message names the cycle.

`P-4`. A module declares functions, structs, unions, enums, classes,
interfaces, constants, variables, `extern fn`, `export` items and `link
framework` lines.

`P-5`. A module variable is `let name: T = value;`, private, or `pub let`,
which importers read and write as `m.name`. Its value is a constant
expression, set before `main` runs. It holds no class value: "a module
variable holds no class value". A variable of a pointer type `*T` has the
type `?*T` and starts as `none`: "a module variable of a pointer type is
`?*T`".
Importers may write a `pub let`, since `pub` means visible.

```anti
import anti.io;

let calls: int = 0;
pub let best: ?*int = none;

fn count() -> int
{
	calls += 1;
	return calls;
}

fn main() -> int
{
	count();
	io.println(f"{count()}");
	return 0;
}
```

```text
2
```

`P-6`. `antic -c` writes one library file per module. Its first bytes hold
the format version. It holds the public declarations, the layouts, the
constants and the `keep` marks. It holds the shapes of `J-1`, the checked
trees of `G-10`, the flags of `G-7` and the doc comments unless
`--strip-docs`. An
import reads the library file. A file of another format version is
refused: "`app/util.antl` was written by another version of antic".

`P-7`. A program built from library files behaves as the same program
built from its sources. The suite checks every feature both ways.

`P-8`. `extern fn name(a: c.int, p: ?*byte) -> c.int;` declares a C
function. It takes the types of `anti.c`, the sized numbers, `bool` and
`?*T` for every pointer. It takes structs and unions of such types by
value, function types by `F-11`, and `...` for a variadic function. A variadic argument is
an integer of 32 or 64 bits, an `f64` or a pointer. `*T`, `str`, a slice, a
tuple, a `?T`, a default value, `may fail` and `export` are refused: "every
pointer of an `extern fn` is `?*T`". One C function has one signature in a
program.

`P-9`. `anti.c` names the C types `c.char`, `c.uchar`, `c.short`,
`c.ushort`, `c.int`, `c.uint`, `c.long`, `c.ulong`, `c.longlong`,
`c.ulonglong`, `c.size_t`, `c.float`, `c.double` and `c.wchar`, each with
the width of the target.

`P-10`. `export` before `fn`, `struct`, `union`, `enum` and `const` makes
the item `pub` and writes it into the C header. An exported signature and
an exported field take the sized numbers, `int`, `bool`, the C types and
pointers to such types. They take exported structs, unions and enums, fixed
arrays as fields and function pointers of such signatures. `char`, `str`, slices,
arrays by value and types that are not exported are refused. An `export
const` is a number, a `bool` or a `str`. `export` before a class, an
interface, a generic and an `operator fn` is refused: "`export` takes a
function, a struct, a union, an enum or a constant".

`P-11`. `anti build --lib static` and `--lib shared` write the library and
`<name>.h`. The header includes `<stdbool.h>`, `<stddef.h>` and
`<stdint.h>`. It writes a function under its own name, an enum as a C enum
and a struct as C declares it. The header
compiles as C and as C++. A name that C up to C23 or C++ up to C++20 reserves
gets a trailing `_`, and an `export fn` with such a name is refused. A type
`module` gets a `_` as well, since C++20 reads a line that starts with the word
as a module declaration. A name that
the three headers define is refused, and so is one that antic or its runtime
defines for C: `anti_licenses`, `anti_main`, `anti_Error` and every name that
starts with `anti_rt_`, `anti_lang_` or `anti_opt_`. A function in the body of a type and a
value of an enum are `<Type>_<name>`. The two rules hold for that whole
name, so the function `local` of a struct `thread` is refused, and the value
`local` of an enum `thread` is `thread_local_`. An item of the
module with the name of another in the header is refused, also where that one
is an item of an imported library. Two imported libraries with one name in the
header are refused at the import that brings the second, by a build that writes
a header, and by every build where the name is the symbol of two functions. A
library that only the command line names has no import, so the message stands at
the other, or nowhere in the source where neither has one. The
name of an enum is a tag of C, so a function of an imported library may share it.
The include guard is the name of the header in capitals with `_H`, and it
gets a trailing `_` where a name of the header is that word. A name that
starts with a digit gets `LIB` before it, so `3d.h` has `LIB3D_H`. Two parameters
of a function and two fields of a type with one name in the header are
refused. The pointer of the result of a `may fail` function gives way to
them. A constant that gives two names of an imported library one name in the
header is refused where the header is written.

An `extern fn` and a function that crosses to C under its name are one function
of C, in one module or in two. A C library declares `app_init` for its user, and
the user writes `export fn app_init`. A call through the `extern fn` runs that
function. The two have one signature as C passes it, so `i32` agrees with `c.int`.
Another signature is refused in every build, also where nothing calls the
`extern fn` or where it is private to a library. The function is compared with
the `extern fn` of each module, and the order of the modules does not matter. C
passes `u8` as `bool`, `*T` as `?*T` and every other pointer, and `i32` as `u32`,
so a wrong pair of these is not found.

A function of the program may have the name of a C function. It then runs for each
call of that name. No call of another C function becomes a call of it.

The names of C that a module of the standard library in the program declares as
`extern fn` are taken, those of `anti.raylib` too. An `export fn` or a public
function of an exported type with such a name is refused, whatever its signature:
"`export fn fclose` has the name of a C function that module `anti.fs` uses".
So are the names of the C functions that the runtime or the back end calls on any
target, in every program and library: "`export fn strlen` has the name of a C
function that the runtime uses". The names that raylib, miniaudio or PCRE2 calls on
any target are taken where the program or library links it: "`export fn read` has the
name of a C function that raylib uses, and module `anti.raylib` links it".
`lib/c-names.txt` of the package lists them all. Every build with a runtime archive
checks the module and its imports, so a library file that `antic -c` wrote without one
is refused where it is used.

The compile of a module counts the modules that it reaches by its imports, over any
number of steps. It counts no other library file of the command line. A program or a
library for C is linked with all of them. It counts what it reaches. Of the other files
it counts the modules with an exported function or a pattern, each with its imports.

`P-12`. `link framework "Name";` at module level links a macOS program
against that framework of Apple's SDK. A build for another target leaves
the line aside.

`P-13`. A build links the runtime, and the native libraries that the import
closure needs: raylib for `anti.graphics`, `anti.audio` and `anti.raylib`,
and PCRE2 for a pattern literal or `anti.regex`. Every package carries them
for every target.

## Concurrency

`K-1`. A type is sendable when it is a number, a `bool`, a `char` or an
enum, or a struct, tuple, array or `?T` of sendable types. `*thread.Atomic<T>`,
`*thread.Locked<T>` and `*thread.Channel<T>` with a sendable `T` are
sendable. `*thread.Locked<T>` is sendable as well when `T`
is a `List`, `Map` or `Set` of sendable elements, so a queue of work has a
form. Every other type is not, and neither is a type that holds an
`anti.lang.Handle`. The chunk `[]T` that `thread.parallel` hands its worker
is the one slice a worker takes: `parallel` waits for every chunk, and no
two chunks overlap.

`K-2`. `worker fn` at module level marks a function that runs on another
thread. Each parameter and the result are sendable: "`names: []str` cannot
be sent to a worker". A worker of `thread.parallel` takes one parameter, a
chunk `[]T` of a sendable `T`. A worker takes no type parameters and cannot fail.
A worker cannot fail, since `join` has no handler to give
the error to.

`K-3`. The body of a worker names no module variable: "a worker does not
name the module variable `calls`". A function that a worker calls may.

`K-4`. `thread.parallel(items, size, work)` splits `items` in order into
chunks of `size` elements, the last one shorter. A `size` below 1 traps in
dev mode, and a constant one is refused. The pool runs `work` on each
chunk. Once every chunk is done `parallel` returns a heap `[]R` of the
results in the order of the chunks. `items` is lent. The chunks follow the
caller alone, so the result is the same on every machine, by `B-9`. `work`
sees what stood in memory before the call, and the caller sees what `work`
wrote once `parallel` returns.

`K-5`. `thread.start(work, arg)` takes a worker of one parameter, keeps
`arg` and gives a `thread.Job<R>`, a handle. One
parameter, since no overloading gives `start` a second form. `job.join()` waits and gives
the result. A second `join` is a stale handle by `LIB-2`. The job sees what
stood in memory before `start`, and after `join` the caller sees what the job
wrote.

`K-6`. `thread.Atomic<T>` takes an integer type and starts at 0. It has
`load()`, `store(v)`, `add(v)` and `sub(v)`, which give the old value,
`swap(v)` and `compare_swap(expected, new) -> bool`. Each is sequentially
consistent.

`K-7`. `thread.Locked<T>` holds a `T` in place behind a lock.
`with(f: fn(*T))` holds the lock for the call. `f` sees the value as the
holder before it left it. `with` on a lock its thread
holds traps in dev mode: "the lock is held by this thread".
The trap names the deadlock where it starts.

`K-8`. `thread.Channel<T>(capacity)` takes a sendable `T`. `send(v)` waits
while the channel is full. `recv()` waits while it is empty, and gives
`none` once it is closed and empty. The receiver sees the value whole, as it
was sent. Where the value holds a pointer to an `Atomic`, a `Locked` or a
`Channel`, it sees that object as it stood at the `send`, or later. `close()` closes it. `send` on a closed
channel traps in dev mode and ends the program in release: "`send` on a
closed channel". A send that nobody can receive must not
pass in silence.

`K-9`. The compiler checks each argument handed to a worker and each value
sent on a channel. It makes no claim beyond that: a function a worker calls
may touch a module variable. For memory that no sentence of `K-4` to `K-8`
names, nothing is promised about when a thread sees the write of another.

`K-10`. Workers run on a pool of `--anti.threads` threads, by default the
number of cores. `catch fatal` in a worker ends the whole program.

`K-11`. Dev mode, `anti run` and `anti test` record the order in which each
thread takes the locks of `thread.Locked<T>` values. Two values taken in
opposite orders, by any two threads, are reported with both places: "the
lock of `queue` taken after `stats` at app.anti:40, and before it at
app.anti:57". The report comes when the second order first runs, and the
program goes on. The record is in the runtime alone, and a release build
has none.

```anti
import anti.io;
import anti.thread;

worker fn sum(chunk: []int) -> int
{
	let total = 0;
	for x in chunk { total += x; }
	return total;
}

worker fn count(hits: *thread.Atomic<int>) -> int
{
	for 0..500 { hits.add(1); }
	return 500;
}

fn main() -> int
{
	let data = alloc [1000]int;
	defer delete(data);
	for p in &data { *p = 1; }
	let parts = thread.parallel(data, 250, sum);
	defer delete(parts);
	let hits = alloc thread.Atomic<int> { };
	defer delete(hits);
	let job = thread.start(count, hits);
	let done = job.join();
	let total = 0;
	for n in parts { total += n; }
	io.println(f"{total} {hits.load()} {done}");
	return 0;
}
```

```text
1000 500 500
```

## Regular expression literals

`R-1`. `re"..."` is a raw literal of type `*Regex`, and `re#"..."#` takes
quotes inside. antic compiles every literal with the pinned PCRE2 in UTF
mode. A malformed one is refused at the byte PCRE2 names: "the pattern
misses a closing parenthesis at byte 4". The settings `(*ANY)` and
`(*ANYCRLF)` are refused at their byte, and the message names what matches
the same line ends. An `(*ACCEPT)` or a `(*THEN)` beside a positive
lookaround or a scan of a substring is the warning `pattern-verb`, since
PCRE2 may give a wrong match there. So is a `(*THEN)`, a `(*PRUNE)`, a
`(*SKIP)` or a `(*COMMIT)` beside a call of a group, and a `(*THEN)` beside a
repeated group and a `|`.

`R-2`. Each module compiles its literals once, before `main`. A literal
never fails at run time and lives until the program exits.

`R-3`. `Regex` and `Match` stand in `anti.lang`, so a literal needs no
import. `\d`, `\w` and `\s` mean their ASCII sets, `(*UCP)` gives the
Unicode ones, and the inline flags of PCRE2 such as `(?i)` hold.
The ASCII classes give one result for any text, as v1 did.

`R-4`. `r.find(s)` gives the first match as a `?Match`. `r.find_all(s)`
gives an iterator over the matches that do not overlap, and an empty match
moves on by one character. `r.split(s)` gives a heap `[]str` of the parts
between the matches, each a view of `s`. `r.replace(out, s, template)`
writes `s` into a `*Sink` with each match replaced. The template names
groups as `$1` and `${name}`, and `$$` writes `$`. A group
that the template names and the pattern lacks writes nothing.

`R-5`. A `Match` has `text`, `start` and `end`, byte offsets into the
searched text, and `group(n)` and `group(name)`, each a `?str`. Group 0 is
the whole match. A group that does not exist or took no part gives
`none`. antic does not check the group names of a literal.

`R-6`. A search that reaches the match limit of PCRE2 gives no match in
every mode, with no message. `find` then gives `none`, and `find_all` and
`split` stop there. The limit is the default of PCRE2, 10
million steps.

`R-7`. `regex.compile(text)` may fail with `regex.BadPattern`, whose
message names the byte, and gives a `*Regex` that the caller deletes.

```anti
import anti.io;
import anti.regex;

fn main() -> int
{
	let line = "on 2026-09-23, at 7";
	let m = re"(?<year>\d{4})-(?<month>\d\d)".find(line) else {
		return 1;
	};
	io.println(m.group("year") ?? "");
	for n in re"\d+".find_all(line) {
		io.println(n.text);
	}
	let r = regex.compile(r"\s+") catch fatal;
	defer delete(r);
	let parts = r.split(line);
	defer delete(parts);
	io.println(f"{parts.len}");
	return 0;
}
```

```text
2026
2026
09
23
7
4
```

## Format values, Sink and Text

`W-1`. `f"..."` and `rf"..."` have the type `anti.lang.Format`, two words
like a function value. A format value stands as an argument at a parameter
of type `Format` alone: "an `f\"...\"` stands as an argument". A `str`
passes at a `Format` parameter. Any other value that meets `Text` is refused
there with the form to write: "expected `Format`, found `int`, write
`io.println(f\"{5}\")`".

`W-2`. A parameter of type `Format` is passed on as an argument or written
with `fmt.write(out)` into a `*Sink`. Storing it, returning it and binding
it to a local are refused.

`W-3`. A format value holds text and `{expr}` parts, and `{{` and `}}`
write a brace. Each `expr` meets `Text`. The parts run each time the value
is written, from left to right. A format value is code and
a context, so writing it twice runs its expressions twice.

`W-4`. `anti.lang.Sink` is `interface Sink { fn write(self, b: []byte); }`.
`text.Builder`, `fs.File`, `io.out()`, `io.err()` and the text of a frame
of `anti.graphics` implement it.

`W-5`. `anti.lang.Text` is `interface Text { fn to_text(self, out: *Sink);
}`. Numbers, `bool`, `char` and `str` meet it built in, every class meets
it through `Object`, and a struct implements it. An enum meets it and
writes the name of its value, as `J-3` does. A `?T` and a struct that does
not implement it are refused in `{}`: "`Spot` does not meet `Text`". For a
`?T` whose `T` meets it the message names `??`, `if let` and `let ... else`.

`W-6`. A number writes its decimal digits. A float writes the fewest digits
that read back as the same value. They stand in positional form when the
first digit is worth 10 to the power -4 up to 15, and as `d.ddde+XX`
otherwise. NaN and the
infinities write `nan`, `inf` and `-inf`. `bool` writes `true` or `false`,
`char` its UTF-8 and `str` its bytes.

`W-7`. A format specification `{x:spec}` is `[align][0][width][.precision]
[kind]`, each part optional and in that order, and stands on a number or a
`str` alone: "a format specification stands on a number or a `str`". The
alignment is `<`, `>` or `^`, and a width without one puts a number on the
right and a text on the left. `0` pads a number with zeros. The kinds `x`,
`X`, `b` and `o` write an integer in hex, upper-case hex, binary and octal.
`e` and `f` write a float with and without an exponent, with 6 digits
unless a precision is given. A precision takes a float alone.

`W-8`. `text.format(f)` gives the text as heap text, which the program
deletes.

```anti
import anti.io;

fn main() -> int
{
	let n = 255;
	let x = 3.14159;
	let s = "ab";
	io.println(f"{n:x} {n:X} {n:b} {n:o} {n:08}");
	io.println(f"[{s:<5}] [{s:>5}] [{s:^6}]");
	io.println(f"{x:.2f} {x:e} [{x:10.3f}] {{n}}");
	return 0;
}
```

```text
ff FF 11111111 377 00000255
[ab   ] [   ab] [  ab  ]
3.14 3.141590e+00 [     3.142] {n}
```

## JSON save and load

`J-1`. The compiler writes a shape for each struct, class, enum, union and
tuple that a copy of `json.write` or `json.read` reaches: the name with its
module path, the size, and each field with its name, offset, kind, type and
`own` mark. The whole-program pass adds to the shape of a class or an
interface the types below it or that implement it. The shapes are internal
to `anti.json` and the runtime, and no public name reaches them.

`J-2`. `json.write(out, value)` takes a `*Sink` and a `*T` and writes one
line of JSON. The members of an object stand in order of declaration,
base fields first, as `"name": value` separated by `, `. The top object and
every object of a class carry `"$type"` first, the name with its module
path.

`J-3`. Each field kind is written and read so:

| Field kind | Written as | Read as |
|---|---|---|
| integers | a number | a number in range, or the read fails |
| `f32`, `f64` | a number by `W-6`, or `"nan"`, `"inf"`, `"-inf"` | the same |
| `bool` | `true` or `false` | the same |
| `char` | a text of one scalar value | the same |
| enum | the name of the value | a name of the type, or the read fails |
| `str` | a text | heap text under `own`, text of the `mem.Arena` of the read otherwise |
| `[N]T` | an array of `N` elements | at most `N` elements, the rest default. More fail the read |
| `[]T` | an array | heap memory under `own`, memory of the `mem.Arena` otherwise |
| struct | an object by field names | field by field |
| union | a text of its bytes in hex, two digits per byte | byte for byte. A text of another length fails the read |
| tuple | an array | element by element |
| `?T`, `own ?*T` | `null` or the value | the same |
| inline class field | an object with `$type` | the class the field names |
| `own *T` of a class, `own` interface pointer | an object with `$type` | a new object of the type `$type` names |
| `own *T` of a struct | an object by field names, without `$type` | a new object of `T` |
| `?*T` and `?*I` without `own` | `null` | `none` |
| `?fn` | `null` | `none` |
| `List`, `Set` | an array | through `json.Custom` |
| `Map` | an object for `str` keys, an array of pairs otherwise | through `json.Custom` |
| `Atomic` | the value | the value |
| `Locked` | the value, under its lock | the value |
| a handle | `null` | the empty handle |

`J-4`. A type cannot be passed to `json.write` or `json.read` when it
reaches one of these fields. The call is refused, and the message names the
field and its path: "`Unit.game` is a `*Game` without `own`, write `?*Game`
or implement `json.Custom`".

- A `*T` without `own`, by answer 3 of the second set of 2026-12-02.
- A `*I` of an interface without `own`. It is a `*T` of two
  words.
- A `List`, `Map` or `Set` without `own` whose elements hold a pointer.
  The reader would make objects that nothing owns.
- A `fn` field. A function has no text.
- A class whose `construct` takes parameters, by answer (a) of the fourth
  set of 2026-12-02: "`Circle` has a `construct` with parameters, which
  the reader cannot call".
- A `Regex` or a `Match`. Each holds memory of PCRE2.
- A `Channel`. Its values are in flight between threads.

The whole-program pass finds a class below a field type that reaches such
a field. The link then refuses the call and names both classes.

`J-5`. `json.read<T>(text, texts)` takes a `str` and a `*mem.Arena` and
gives a heap `*T` that the caller deletes, or fails. It reads so:

1. `$type` of the top object names `T` or a class below it.
2. It makes a new object with every field at its default, then runs its
   `construct`, which takes no parameters, where the class has one.
3. It sets each field the text names. A member the type lacks is skipped.
   A field the text lacks keeps the value of step 2.
4. Where the text names an `own` field that is not `none`, the reader
   deletes the old value first, then sets the field.
5. A field without a default of a class without a `construct` fails the
   read when the text lacks it. So do a value of the wrong kind, an integer out of range and an unknown enum
   name. A `$type` that is no type below the type of the field fails it,
   and so does one that names an abstract class.
6. On a failure it deletes what it made and fails with a `json.ReadError`
   whose `path` names the place, such as `level.enemies[3].hp`.

```anti
class Enemy
{
	pub hp: int = 10,
}

class Boss
{
	pub own lead: ?*Enemy = none,

	fn construct(self) { self.lead = alloc Enemy { hp: 50 }; }
}
```

`json.read<Boss>` of `{"$type": "app.Boss", "lead": {"$type": "app.Enemy",
"hp": 7}}` runs `construct`, which fills `lead` with an enemy of 50. The
text names `lead`, so the reader deletes that enemy and sets `lead` to a new
one of 7. A text without `lead` keeps the enemy of 50, and nothing leaks.

`J-6`. A type gives its own form by implementing `json.Custom`, with `fn
write_json(self, w: *json.Writer)` and `fn read_json(self, r: *json.Reader)
may fail`. `List`, `Set` and `Map` implement it.

`J-7`. No version number is written. A text of an older shape gives a valid
current object by `J-5`.

```anti
import anti.collection.{List};
import anti.io;
import anti.json;
import anti.mem;
import anti.text;

class Enemy
{
	pub hp: int = 10,
	pub x: f32 = 0.0,
}

class Level
{
	pub name: str = "start",
	pub own enemies: List<*Enemy>,
}

fn main() -> int
{
	let level = alloc Level { };
	defer delete(level);
	level.enemies.push(alloc Enemy { hp: 3 });
	let out = text.Builder { };
	json.write(&out, level);
	io.println(out.text());
	let texts = mem.Arena { };
	let back = json.read<Level>(out.text(), &texts) catch fatal;
	defer delete(back);
	return 0;
}
```

```text
{"$type": "app.Level", "name": "start", "enemies": [{"$type": "app.Enemy", "hp": 3, "x": 0}]}
```

## Dev mode, release mode and memory checks

`B-1`. Dev mode is `antic --dev`, `anti build` without `--release`, `anti
run` and `anti test`. It checks every index of an array, a slice and a
`str` and both bounds of a part. It checks signed `+ - *` and unary `-`
for overflow, the least value divided by -1 and division by zero. It checks
a shift count below 0 or at or above the width and a narrowing `as`. It
checks a float converted to an integer that cannot hold it and a
conversion to `char` or to an enum. It checks a value stored into a
bitfield and the `n` of `alloc [n]T`. `assert`, stale
handles, a collection changed under a loop, a held lock and `send` on a
closed channel are checked too.

`B-2`. A failed check is a trap. It writes `trap: <check> at
<file>:<line>:<column>` and the frames to the standard error and aborts the
program.

`B-3`. Release mode is `antic` without `--dev` and `anti build --release`.
It holds none of the checks, and every target gives the result of ARM64.
Overflow wraps, and a division or a remainder by zero gives 0. The least
value divided by -1 gives itself, and a shift takes its count modulo the
width. A float out of range of its integer type saturates, with 0 for
NaN. An
`assert` runs nothing.

`B-4`. Where the operands are constants, antic refuses in every mode what
dev mode would stop. That is an arithmetic result out of range, a division
by zero, a bad shift count and an `as` that cannot hold the value. It is
also a constant index below zero or past the end of a fixed array, and a
constant that does not fit its bitfield.

`B-5`. A warning prints and the build goes on in dev mode, and a release
build refuses it. `--warnings-as-errors` gives a dev build the same. Each
message ends with the name of its warning: `shadowed-catch`,
`never-fails`, `assert-call`, `unused-allow`, `single-segment-path`,
`nothing-exported` and `pattern-verb`.

`B-6`. `-g` writes the line of every statement and an entry per function.
A dev build of `anti build` has it on. A release program carries no debug
information. On macOS and Linux it keeps the names of its functions, which a
stack trace reads. `anti build --release` writes `<program>-symbols.zip`
beside it, which adds the files and the lines.

`B-7`. The memory checks find a use after free, a double free and an access
outside a heap block, also where a call or a `return` copies a whole value.
They find a free of memory that `alloc` did not give,
and every leak at exit with the place its block was made. `anti run` and `anti test`
build with them on, and `--no-memory-checks` turns them off. `anti build`
and `antic` add them with `--memory-checks`. `anti build --release
--memory-checks` is refused: "a release build has no memory checks". A
report goes through Anti's symbolizer and ends the program with status 1.
`--no-memory-checks` is the off switch that answer 9
implies.

`B-8`. Backtraces are on in dev mode, and `--anti.backtrace` turns them on
in release.

`B-9`. One source gives one result on every target. The float bits come
from the canonical NaN and the libm of musl. The integers follow ARM64 in
release, and `anti.graphics` draws in the same units.

`B-10`. A release build devirtualizes a call where one body exists and
links the program and the runtime through full LTO, unless `--lto none`.

`B-11`. `--cpu` takes `v1`, `v2` or `v3` on x86_64 and `armv8.0`, `armv8.2`
or `armv8.5` on ARM64. Each target has the default level of
`src/antic/cpu.c`, `armv8.5` on macOS on ARM64. A program checks the
processor at start and refuses a machine below its level.

`B-12`. The runtime reads `--anti.threads=<n>`, `--anti.backtrace` and
`--anti.hash_seed=<n>` from the command line of a program and removes them
from `args`. Another argument that starts with `--anti.` ends the program
at start: "unknown runtime option `--anti.x`".

## Standard library

`LIB-1`. The modules under `anti.` ship in every package for every target,
and a program imports them without `-I` and without a manifest entry.
`anti.lang` is the root and imports nothing.

`LIB-2`. A handle is a struct that holds an `anti.lang.Handle`, an index
and a generation into a table of the runtime. The window, textures, fonts,
sounds, music, files and jobs are handles. The empty handle, `Handle { }`,
names no entry. An operation on a stale or empty handle traps in dev mode
and ends the program in release: "stale handle in `Sound.play`".
A release run ends rather than act on another entry, and the
check costs one compare in a table the runtime reads anyway.

`LIB-3`. At exit the runtime closes every open handle. Dev mode reports an
open file and a job that was never joined, beside the leaks.
The window, textures, fonts, sounds and music close at exit
without a report, so a game holds them to its end without a `defer`.

`LIB-4`. Absence is a `?T` and never a failure. A function that may fail
names its error in the table of `LIB-5`.

`LIB-5`. The modules and their public items:

| Module | Public items | May fail |
|---|---|---|
| `anti.lang` | the type names, `Object`, `Error`, `SourceLocation`, `StackTrace`, `Handle`, `Sink`, `Text`, `Format`, `Default`, `Float`, `Regex`, `Match`, `hash_seed` | |
| `anti.c` | the C types of `P-9` | |
| `anti.io` | `print`, `println`, `eprint`, `eprintln`, `out`, `err`, `exit`, `read_line`, `read_all` | `read_line`, `read_all` |
| `anti.text` | `Builder`, `format`, `copy`, `to_c`, `from_c`, `from_bytes`, `to_bytes`, `equal`, `find`, `split`, `trim`, `starts_with`, `ends_with`, `join`, `lower`, `upper`, `chars`, `parse_int`, `parse_float` | `from_bytes`, `parse_int`, `parse_float` |
| `anti.fs` | `Mode`, `File`, `open`, `read_file`, `write_file`, `list`, `remove`, `rename`, `make_dir`, `remove_dir` | `open`, `File.read`, `File.size`, `File.flush`, `read_file`, `write_file`, `list`, `remove`, `rename`, `make_dir`, `remove_dir` |
| `anti.os` | `args`, `env`, `program_dir`, `user_config_dir`, `user_data_dir`, `user_cache_dir`, `SystemError` | the three user directories |
| `anti.time` | `Duration`, `now`, `wall`, `sleep` | |
| `anti.math` | the functions and constants of `LIB-9` | |
| `anti.random` | `Random` | |
| `anti.collection` | `List<T>`, `Map<K, V>`, `Set<T>`, `sort`, `sort_by`, `delete_all` | |
| `anti.thread` | `parallel`, `start`, `Job<R>`, `Atomic<T>`, `Locked<T>`, `Channel<T>` | |
| `anti.json` | `write`, `read`, `Writer`, `Reader`, `Custom`, `ReadError` | `read`, the reads of `Reader` |
| `anti.regex` | `compile`, `BadPattern` | `compile` |
| `anti.mem` | `Arena`, `slice` | |
| `anti.args` | `Parser`, `UNKNOWN_OPTION`, `MISSING_VALUE`, `FLAG_WITH_VALUE` | `Parser.parse` |
| `anti.graphics` | the items of `LIB-16` to `LIB-26` and `LIB-34` to `LIB-36` | `open`, `Window.start`, `Texture.load`, `Texture.load_indexed`, `Texture.load_keyed`, `Texture.make`, `Font.load` |
| `anti.audio` | the items of `LIB-27` to `LIB-31` | `load`, `music` |
| `anti.raylib` | the binding of `LIB-33` | |
| `anti.license` | `text`, by `TOOL-16` | |

### Core modules

`LIB-6`. `anti.io`: `print(f: Format)` and `println(f: Format)` write to the
standard output, `eprint` and `eprintln` to the standard error. `out()` and
`err()` give the two as a `*Sink`. `exit(code: int) -> never` ends the
program without running a `defer`. `read_line() -> ?str may fail` gives the
next line of the standard input without its line end, as heap text, or
`none` at the end. `read_all() -> []byte may fail` gives the rest as heap
memory.

`LIB-7`. `anti.text`:

- `Builder` is a class that implements `Sink`, with `add(f: Format)`,
  `text() -> str`, a view valid until the next change, `len() -> int` and
  `clear()`.
- `format(f) -> str`, `copy(s) -> str`, `join(parts: []str, sep) -> str`,
  `lower(s) -> str`, `upper(s) -> str` and `to_c(s) -> str` give heap text
  with a NUL.
- `from_c(p: ?*byte) -> str` views a C text up to its NUL, and `""` for
  `none`. `to_bytes(s) -> []byte` views the bytes. `from_bytes(b) -> str`
  views them and fails when they are no UTF-8.
- `equal(a, b) -> bool`, `find(s, part) -> ?int`, `starts_with`,
  `ends_with` and `trim(s) -> str` read without allocating, and `trim`
  gives a view.
- `split(s, sep) -> []str` gives a heap slice of views. `chars(s)` gives an
  iterator of `char` that fails nothing and gives U+FFFD for a byte that
  is no UTF-8.
- `parse_int(s) -> int` and `parse_float(s) -> f64` fail on text that is
  no number or does not fit.

`LIB-8`. `anti.fs`:

- `Mode` is `Read`, `Write` or `Append`.
- `open(path, mode: Mode = Mode.Read) -> File` gives a handle that
  implements `Sink`.
- `f.read(buf: []byte) -> int` gives the count read, 0 at the end. `f.size()
  -> int`. `f.write(b)` of `Sink` records the first failure, and `f.flush()`
  reports it. `f.close()` cannot fail, so a writer calls `try f.flush()`
  before it.
- `read_file(path) -> []byte`, `write_file(path, data: []byte)`, `list(dir)
  -> []str` of heap names, `remove(path)` and `rename(from, to)`. `remove`
  takes a file alone, and a directory fails with the code 21.
- `make_dir(path)` makes one directory and not its parents, with the rights
  the system gives by default. It fails with the code 17 where something of
  that name is there. `remove_dir(path)` removes an empty directory alone.
  One that holds an entry fails with the code 17, a file or a link with 20,
  and the root of the file system with 16.
- A failure is an `os.SystemError` whose message names the path.

`LIB-9`. `anti.math` gives `sin`, `cos`, `tan`, `asin`, `acos`, `atan`,
`atan2`, `sinh`, `cosh`, `tanh`, `sqrt`, `cbrt`, `pow`, `exp`, `exp2`,
`log`, `log2`, `log10`, `hypot`, `floor`, `ceil`, `round`, `trunc`, `fmod`,
`abs`, `min`, `max`, `copysign`, `is_nan`, `is_inf`, `clamp`, `lerp`,
`normalize`, `remap` and `wrap`, each one generic name over `T: Float`. It
gives `PI`, `TAU`, `E`, `DEG2RAD` and `RAD2DEG` as `f32` and the same names
with `_F64` as `f64`. A domain error gives NaN, and every function gives
the bits of the libm of musl on every target.

`LIB-10`. `anti.os`: `args() -> []str`, `env(name) -> ?str`, `program_dir()
-> str` and the three user directories, each `-> str may fail`.
`SystemError` inherits `Error` and holds the number of the system's error
in `code`.

`LIB-11`. `anti.time`: `Duration` is a struct of `i64` nanoseconds with
`nanoseconds(n)`, `milliseconds(n)`, `seconds(s: f64)`, `as_milliseconds()`,
`as_seconds() -> f64`, `add(d)` and `between(a, b)`. `now()` gives the time
since the program started on a clock that never runs back, `wall()` the
time since 1970 in UTC, and `sleep(d)` waits.

`LIB-12`. `anti.random`: `Random(seed: u64)` is xoshiro256** whose four
words SplitMix64 fills from the seed. It has `next() -> u64`, `below(limit:
u64) -> u64` without bias, `between(low: int, high: int) -> int` with both
bounds included, `boolean()`, `fraction() -> f64` in 0 up to 1, and
`reseed(seed)`. One seed gives one sequence on every target.

`LIB-13`. `anti.mem`: `Arena` is a class with `copy(s: str) -> str`, and
`mem.slice(&arena, xs)` is a function of the module that takes a `[]T` and
gives one. Both copy into the blocks of the `Arena`. Its teardown frees every
block.

`LIB-14`. `anti.collection`:

- `List<T>` keeps elements in order. It has `push(keep v: T)`, `pop() -> ?T`,
  `get(i) -> ?T`, `set(i, keep v: T)`, `insert(i, keep v: T)`, `remove(i)
  -> T`, `len()`, `clear()`, `items() -> []T`, a view valid until the next
  change, `index` and `set_index`, `iter` over copies and `refs()` over
  `*T`.
- `Map<K: eq + hash, V>` walks in insertion order. It has `set(keep k: K,
  keep v: V)`, `get(k) -> ?V`, `has(k)`, `remove(k) -> ?V`, `len()`,
  `clear()`, `iter` over `(K, V)` tuples, `keys()` and `values()`.
- `Set<T: eq + hash>` walks in insertion order, with `add(keep v: T) ->
  bool`, `has(v)`, `remove(v) -> bool`, `len()`, `clear()` and `iter`.
- Each counts its changes. A loop over it that sees the count change traps
  in dev mode, naming the collection and the line of the change.
- The text of a collection writes an enum in an element, a key or a value as
  `f"{e}"` does, by `W-5`: `[Left, Right]`.
- Hashing mixes in the seed of the runtime, which `lang.hash_seed()` gives
  and `--anti.hash_seed` fixes. No walk depends on it.
- `sort(xs: []T)` with `T: lt` and `sort_by(xs, less: fn(T, T) -> bool)`
  sort a slice in place and keep the order of equal elements.
- `delete_all(c)` empties a collection. It first deletes each element, or
  each key and value of a map, whose type is a pointer, an interface
  pointer, a slice or `str`.

`LIB-15`. `anti.args`: `Parser(program, about)` with `flag(name, letter,
help)`, `value(name, letter, help, fallback)`, `parse(argv) may fail`,
`given(name) -> bool`, `text_of(name) -> ?str`, `int_of(name, fallback) ->
int`, `len()`, `at(i) -> ?str` and `help(out: *Sink)`. A failure carries
`UNKNOWN_OPTION`, `MISSING_VALUE` or `FLAG_WITH_VALUE` in `code`.

### Graphics

`LIB-16`. A program writes `import anti.graphics;` and nothing else: no
manifest entry, option, download or set-up call. The build links raylib
for every target, and every example of this section builds for every
target and runs in the suite on the Mac.

`LIB-17`. `graphics.Window` is a struct of the flags and sizes, each with a
constant default, and a handle. `width` and `height` give the size in
screen points, and 0 or less keeps two thirds of the monitor on that axis.
A size above the monitor takes the size of the monitor. The flags are
`resizable`, `highdpi`, `vsync` and `msaa`, on by default, and
`fullscreen`, `maximized` and `borderless`, off. Escape closes the window.

`LIB-18`. `w.start(title) may fail` opens the window. `graphics.open(title)
may fail` is `Window { }` and `start`. Either fails with
`graphics.NoDisplay` where the system gives no display. Either fails with
`graphics.NotMainThread` on any thread but the main one, and with an
`Error` while a window is open already. raylib holds one
window.

`LIB-19`. `w.monitor_width()`, `w.monitor_height()`, `w.screen_width()` and
`w.screen_height()` give `int` sizes in points. The first query of the
monitor before `start` opens the window hidden with the flags `w` holds
then. A flag changed after that query makes `start` fail with a text that
names the field. `width` and `height` may change. The screen sizes are 0
before the window opens, and every query is 0 on another thread.

`LIB-20`. `w.frames()` gives an iterator of `graphics.Canvas`, one per
frame, until the window closes. The end of the loop closes the window.
After a `break`, `w.close()` or the end of the program closes it. The loop
updates every playing `audio.Music`.

`LIB-21`. Positions and sizes are in units of the largest square that fits
the window, from 0.0 to 1.0 on both axes, centred. y points down from the
top left. A rotation is in degrees, clockwise. `c.bounds` gives the visible
`Rect`, and `c.pixel` the length of one pixel in units.

`LIB-22`. A canvas has `clear(color)`, `rect(r, color)`,
`rect_lines(r, thick, color)`, `rect_gradient_v(r, top, bottom)`,
`circle(at, radius, color)`, `circle_gradient(at, radius, inner, outer)`,
`circle_lines(at, radius, color)`, `ellipse(at, rx, ry, color)`, `line(a,
b, thick, color)`, `triangle(a, b, c, color)`, `poly(at, sides, radius,
degrees, color)`, `square(color)`, `text(at, size, f: Format, color)`,
`text_ex(font, at, size, f: Format, color)` and `texture(t, at, width,
tint)`. `move(x, y)`, `turn(degrees)` and `scale(k)` give a new canvas
whose unit square is moved, turned or scaled. `text_width(size, f: Format)
-> f32` and `text_width_ex(font, size, f: Format) -> f32` give the width in
units that `text` and `text_ex` take on the same canvas, for more than one
line that of the widest. `clear` covers all that was drawn before it. A
round shape with a radius of 0.0 or less draws nothing.

`LIB-23`. `w.time()`, `w.frame_time()`, `w.set_target_fps(n)` and
`w.toggle_borderless()` are the functions of raylib without the prefix.
Input is `w.key_pressed(k)`, `w.key_down(k)`, `w.key_released(k)`,
`w.mouse() -> Vec2` in units, `w.mouse_pressed(b)`, `w.mouse_down(b)`,
`w.mouse_wheel() -> f32` and `w.gamepad_button_down(pad, b)`. `Key`,
`Mouse` and `Pad` are enums with raylib's values.

`LIB-24`. `Vec2`, `xy(x, y)`, `Rect` and `Color`, four `u8` in sRGB, are
structs. `hex(rgba)`, `hsv(h, s, v)`, `c.fade(alpha)`, `a.lerp(b, t)` and
`c.brightness(k)` make colours, and the named colours of raylib are
constants. `Texture.load(path)` and `Font.load(path, size)` give handles
with `unload()`.

`LIB-34`. `Texture.load(path)` keeps the transparency of the file.
`Texture.load_indexed(path, index: int = 0) may fail` makes each pixel with that
index of the palette transparent, for a PNG, a BMP and a GIF. A pixel of the same
colour with another index stays. The first bytes of the file tell its kind, and not
its name. It fails for a file that cannot be read, for an image without a palette, for
an index the palette does not have and for an image that does not load, each with a
message of its own that names the file. `Texture.load` and `Font.load` name it too. `Texture.load_keyed(path, key: Color) may fail`
makes each pixel with the red, green and blue of `key` transparent, for the files that
`load` reads except a DDS with compressed pixels. Under `anti test` neither reads a file.

`LIB-35`. A `graphics.Sprite` is a struct that names a texture and a part of
it. `t.sprite()` is the whole image, `t.part(x, y, width, height)` a part in
pixels, and `t.frame(i, columns, rows)` cell `i` of an image cut into equal cells.
The cells count from 0, from left to right and then down. A cell outside the grid
stops a dev build, and a release build gives a sprite that draws nothing. `s.flip_x()`
and `s.flip_y()` give the sprite mirrored. `f.sprite(s, at, width, tint)` draws it and
keeps the shape of the part. A part without a width or a height draws nothing. The
recorder takes a cell for a square and records a sprite as a `Shape.Texture`. None of
these calls allocates.

`LIB-36`. `Texture.make(width, height) may fail` gives an empty, transparent image
in the memory of the display. The sizes are in units of the square of the window, and
the image has as many pixels as that part of the window has at that moment, and one at
least on each axis. A size that is not above 0.0 fails, and so does one that the
display does not take. `t.paint(f: fn(Canvas))` draws into it. The canvas that `f`
receives has the image as its window: the largest square that fits it runs from 0.0 to
1.0. What was painted before stays until `clear`. `paint` works inside a frame, outside
one and inside the `paint` of another image, and reserves no memory. The canvas around
it goes on as before afterwards. A painted image is drawn with `texture` and `sprite`
as any other. Drawn at its own size on whole pixels of the screen, it looks as if its
shapes were drawn there directly. Where the window
asks for `msaa`, the image holds 2 by 2 pixels for each one, whose mean gives smooth
edges, unless that is more than the display takes. No number that a program sees counts
them. Turned, scaled or drawn between whole pixels, its pixels mix with their neighbours
inside the part that is drawn. An image of a file shows the nearest one there. The
canvas of a `paint` is stale after it. The program stops where `paint` has an image that was loaded from a file. It stops
as well where an image that is being painted is painted, drawn or unloaded, and where
`f` starts a frame, closes the window or draws on the canvas around the `paint`.

`LIB-25`. A frame allocates nothing: `frames`, a canvas, `text` and
`text_width` with a format value and every shape write into memory the
window holds. The test `std_graphics_allocations` counts it under the
memory checks.

`LIB-26`. Under `anti test`, `start` opens over a recorder with no window.
It stands for a monitor of 1920 by 1080 points, and a window opens at its
size or at 1280 by 720. `graphics.recorded()` gives the calls as a
`[]graphics.Call`, each with its `shape`, `at`, `size` and `color`, and
`graphics.count(shape) -> int` counts one kind. `thick` of a call is how thick a line
and the edges of a rectangle are, and `second` is the second colour of a gradient.
The other shapes have 0.0 and `BLANK` there. `graphics.painted()` gives the calls of
every `paint` since the window opened, in units of the square of their image.
`recorded` and `count` leave those out. The two functions of the
width of a text count each character as half as wide as the text is high.

```anti
import anti.audio;
import anti.graphics;
import anti.math;

fn main() -> int
{
	let w = graphics.open("Bounce") catch fatal;
	let ping = audio.tone(880.0, 0.08);
	let x: f32 = 0.5;
	let speed: f32 = 0.6;
	for f in w.frames() {
		x += speed * w.frame_time();
		if x < 0.1 || x > 0.9 {
			x = math.clamp(x, 0.1, 0.9);
			speed = -speed;
			ping.play();
		}
		f.clear(graphics.RAYWHITE);
		f.circle(graphics.xy(x, 0.5), 0.1, graphics.PINK);
	}
	return 0;
}
```

### Audio

`LIB-27`. A program writes `import anti.audio;` and nothing else.
`anti.audio` wraps the sound part of raylib, which every package links.

`LIB-28`. `audio.load(path) may fail` gives a `Sound`, and
`audio.tone(hz: f32, seconds: f32)` makes one from a sine wave in memory.
A sound has `play()`, `stop()`, `set_volume(v)`, `set_pitch(p)`,
`set_pan(p)`, `playing() -> bool` and `unload()`.

`LIB-29`. `audio.music(path) may fail` gives a `Music` stream with `play()`,
`stop()`, `pause()`, `resume()`, `set_volume(v)`, `playing() -> bool` and
`unload()`. The loop of `frames()` updates it, and a program without a
window calls `audio.update()` in its own loop. A WAV whose samples have other
than 16, 24 or 32 bits fails, and samples of 24 bits are turned into 16.

`LIB-30`. The first call of `tone`, `load` or `music` opens the audio device,
before anything plays. Without a device every
sound is silent, and no call fails for it.

`LIB-31`. Under `anti test` audio is silent, and `audio.recorded()` gives
the plays as a `[]audio.Play`, each with its sound, volume, pitch and pan.

`LIB-32`. `anti.graphics` and `anti.audio` leave out any function that one
target cannot give.

`LIB-33`. `anti.raylib` is the binding of `raylib.h`, `rlgl.h`,
`raymath.h` and `rcamera.h` of the pinned raylib. `anti bind --clang`
writes it during the build into `std/anti/raylib.antl` of the runtime
archive. A program that imports it links raylib with no option.

## Tooling

`TOOL-1`. `anti new <name>` writes a starter project: `anti.toml`, `src/`
with one module and a `tests` block.

`TOOL-2`. `anti build` reads `anti.toml`, which may be empty. It resolves
path and `https` dependencies into `anti.lock`, fetches their library files
into the cache of the user and compiles the project. A dev build writes one
object per module with `-g` on. The digest of its input, the compiler, the
target, the level, the options and the digests of its imports key it.
`TOOL-17` says what keys an object of C. A build whose inputs did not change
links nothing. A project without `main` is a library project.

`TOOL-3`. `anti build --release` compiles the whole program in one call,
writes `<program>-symbols.zip` beside it and writes `NOTICE.txt` from
`anti.lock` and the bundled libraries the program links. The options are
`--target <name>` or `--target all`, `--cpu <level>`, `--lib static|shared`,
`--memory-checks` in dev mode, `--offline`, `--strip-docs` and `--lto
full|none`.

`TOOL-4`. `anti run` builds for the host in dev mode with the memory checks
and runs the program with the arguments after `--`. It takes the options
of `anti build` that apply to the host, and `--no-memory-checks`.

`TOOL-5`. A module holds at most one `tests { }` block of functions that
take nothing and return nothing: "a `tests` function takes no parameters
and returns nothing". They see the private items of the module. Only
`anti test` and `antic --tests` compile them, and every other build drops
the block after parsing.

`TOOL-6`. `anti test` compiles each module with its tests, writes a runner,
links it in dev mode with the memory checks and runs it. It prints `ok
<module>.<test>` for a test that returns. A failed assertion prints `FAIL
<module>.<test>` with the file and the line, and the run exits with status
1. `--release` runs the same tests in release mode without the memory
checks, and `--no-memory-checks` turns them off in dev mode. Without a file
it tests every module of `src/` that declares a test.

`TOOL-7`. `anti fmt` writes the canonical form of each file, and `--check`
reports a file that differs.

`TOOL-8`. `anti check` runs the front end on every source with
`--warnings-as-errors` and then compares each file with the form of `anti
fmt`. The first failing step ends the run. `--targets all` runs the front
end once per target.

`TOOL-9`. `anti doc` writes one page per module and an index from the
library files, as HTML or with `--markdown`.

`TOOL-10`. `anti bind <api.json>` and `anti bind --clang <header>` write a
binding module of `extern fn` declarations, structs, enums and constants.

`TOOL-11`. `anti sdk export` packs the stubs of Apple's SDK into a bundle on
a Mac. `anti sdk import <bundle>` unpacks it into the sysroot, for a
program that names a framework.

`TOOL-12`. The options of `antic`:

| Option | Meaning |
|---|---|
| `-o <file>`, `-c`, `-S` | the output, a library file, the assembly text |
| `-g` | `B-6` |
| `-I <dir>`, `--runtime <dir>` | a root of the imports, the runtime archive |
| `--dev` | dev mode, one module into its object, linked when it defines `main` |
| `--front-end`, `--tests` | the front end alone, the `tests` blocks kept |
| `--memory-checks` | `B-7` |
| `--target <name>`, `--cpu <level>` | the target and the level |
| `--lto full\|none` | `B-10` |
| `--lib static\|shared` | a library with its header |
| `--linker`, `--opt`, `--llc`, `--llvm-ar`, `--dependency`, `--license`, `--keep-llvm`, `--framework <name>` | internal options that `anti` passes, kept as in v1. `--framework` carries each `link framework` line |
| `--warnings-as-errors`, `--strip-docs` | `B-5`, a library file without doc text |
| `--dump-tokens`, `--dump-ast`, `--dump-types`, `--dump-ir`, `--dump-llvm` | print one stage and stop |
| `--print-targets`, `--print-host-target`, `--print-cpu-levels`, `--version` | print a fact and stop |

A program built with `--dev` links the dev object of each module of the
standard library that it imports, directly or through another. The package
holds them for each target at its default level. An object on the command
line wins over the one of the package. With `--linker platform`, a command
line that names an object names every one. A library file outside `std/` of the
package gets no object by itself. Where the link fails and the package lacks
an object, antic names the module and the command that makes the object.

`TOOL-13`. antic exits with 0 when it wrote its output, and with 1 when
it refused the program or a step of the build failed. It exits with 2 when
it refused the command line and with 70 when memory ran out.

`TOOL-14`. A package holds antic, anti, the pinned LLVM tools and the
standard library. It holds the runtime of every target and level, the
native libraries with their headers, the sysroots and the licence texts. A build needs nothing
outside the package and no network, apart from Apple's frameworks.

`TOOL-15`. `anti symbols` is the tool of v1, kept as it is. Every program
carries a build id in its section `anti_licenses`. `anti symbols
inventory` lists the binaries of a deployment with their build ids.
`check` matches each to its symbols archive of `TOOL-3`. `resolve` turns a
raw trace into names, files and lines. `resolve` names a frame from the debug
link and fills what it lacks from the map of the archive. The parts that
read the runtime configuration file and the libraries of plugins go with
those features.

`TOOL-16`. `anti license` is the tool of v1, kept as it is, in its five
forms. The plain form prints the licence texts of the package.
`--project` prints those of a project, and `--project --notice` its
`NOTICE.txt`, which `anti build` writes by the same code. `--from
<binary>` reads the texts a binary carries, and `--from-archive <library>`
those of a library. `anti.license` gives `text`, which a program calls to
print the texts it carries.

`TOOL-17`. `anti build` takes C code of the project itself, which the table
`[c]` of `anti.toml` names. Every key is optional.

| Key | Meaning |
|---|---|
| `sources` | the `.c` files, which a C compiler of the user compiles |
| `compiler` | the program that compiles them |
| `flags` | its flags, one string each |
| `objects` | compiled objects and archives, which the link takes as they stand |

`[c.<target>]` holds `compiler`, `flags` and `objects` for one target, and
each key it holds replaces that of `[c]`. The `compiler` and the `objects` of
`[c]` are those of the host. A build for another target that needs one and
has no `[c.<target>]` with it is refused before anything is compiled.
`flags` of `[c]` serve every target.

anti names no compiler of its own. `sources` without a `compiler` is refused,
and a project without `sources` starts none. The compiler runs once per
source, in the directory of the project and without a shell, as `<compiler>
<flags> -MD -MF <dep file> -c <source> -o <object>`. anti adds no other flag.
For a target of macOS the environment of the compiler holds the least version
of the program in `MACOSX_DEPLOYMENT_TARGET`, unless the user has set the
variable. What the compiler prints reaches the user as it stands. A source
is compiled again when its bytes, a file it includes, the flags, the compiler
or that variable changed. It is also compiled again when a new file stands
where an include could find it in place of the one it took. That covers the
directories of the flags `-I`, `-iquote`, `-isystem` and `-idirafter` and
those of the including files. A flag `@<file>` and a thin archive are
refused, since anti would not see a change behind them. So is a flag that
asks for a dep file, such as `-MMD`, since anti asks for its own.

`anti build`, `anti run` and `anti test` link the objects in both modes, and
`--lib static` and `--lib shared` put them into the library. `anti check`,
`anti doc` and `anti fmt` compile no C. The memory checks do not see an
access inside C code. The `[c]` of the project that is built is the only one
that anti obeys. A path dependency with a table `[c]` is refused, and so is a
plain build of a library project with one, since a library file holds no C
code.

## Definition of done

A feature is done when it works in every context its row names, on every
target, with a test for each. "n/a" gives the reason a context does not
apply.

| Feature | Rules | Across a library file | In a generic | Dev and release | C header | JSON |
|---|---|---|---|---|---|---|
| Numbers, `bool`, `char` | `T-1` to `T-3` | yes | yes | yes, by `B-1` and `B-3` | yes | yes |
| `str` | `T-4` | yes | yes | yes | n/a: `P-10` refuses it, C takes `text.to_c` | yes |
| Arrays and slices | `T-5` | yes | yes | yes | fixed array fields. n/a for slices: `P-10` refuses them | yes |
| Structs, defaults, body functions | `T-6`, `T-7` | yes | yes | yes | yes, without the defaults | yes |
| `packed`, `align`, bitfields | `T-8` | yes | yes | yes | yes | yes |
| Unions | `T-9` | yes | yes | yes | yes | yes, as hex by `J-3` |
| Enums with functions | `T-10` | yes | as a type argument | yes | yes | yes |
| Tuples | `T-11`, `S-11` | yes | yes | yes | n/a: no C form in v2.0 | yes |
| `?T`, `?*T`, narrowing, `??`, `let ... else` | `T-12`, `S-7`, `S-12` to `S-14` | yes | yes | yes | `?*T` as a pointer, `?T` as the struct of `T-12` | yes |
| Default `==` and `hash` | `T-17` | yes | yes | yes | n/a: C has no operators | n/a: no data |
| `switch`, loops, `defer`, block exit order | `S-15` to `S-22` | yes, in generic trees | yes | yes | n/a: statements | n/a: no data |
| Iteration hooks and change count | `S-20`, `LIB-14` | yes | yes | trap in dev alone | n/a: `P-10` refuses an `operator fn` | n/a: hooks are no data, and the count is not saved |
| `alloc`, `delete`, teardown | `M-5` to `M-7` | yes | yes | yes | n/a: no class in the header | yes, the reader makes and deletes |
| `own` | `M-8` to `M-10` | yes | yes | yes | n/a: no class in the header | yes |
| `escaping-local` and `keep` | `M-11` to `M-17` | yes, marks in the file | yes, the body is checked once | yes, at compile time | n/a: C carries no mark | n/a: a check of code, no data |
| Function values and literals | `F-5` to `F-11` | yes | yes | yes | named functions as C function pointers | `?fn` as `null` |
| Classes, `inherits`, abstract, `construct`, `destruct` | `C-1` to `C-12` | yes, a base of another module | yes | yes | n/a: `export class` is later | yes |
| Interfaces and two-word pointers | `C-13` to `C-16` | yes | yes, as constraints | yes | n/a: `P-10` refuses an interface | `own` interface pointers |
| `as?` | `C-17` | yes | yes | yes | n/a: an expression | n/a: no data |
| `Object` members | `C-19` | yes | yes | yes | n/a: no class in the header | n/a: functions, no data |
| Operator hooks | `C-20`, `C-21` | yes | yes | yes | n/a: `P-10` refuses an `operator fn` | n/a: functions, no data |
| Errors | `E-1` to `E-12` | yes | yes | yes, frames in dev | the C form of `E-10` | n/a: frames are no field kind |
| Generics and constraints | `G-1` to `G-12` | yes, checked trees | yes | yes | n/a: no generic is exported | yes, one shape per copy |
| A class as a type argument | `G-7` | yes, the flag in the file | yes | yes | n/a: no generic is exported | yes, `json.read<Level>` |
| Module variables | `P-5` | yes | yes, a copy reaches the variable | yes | n/a: `export` takes no variable | n/a: `J-2` takes a `*T`, wherever it points |
| Imports and visibility | `P-1` to `P-4`, `C-4` | yes | yes | yes | n/a: C has no modules and no `pub` | n/a: private fields and the module path of `$type` stand under `C-1` and `J-1` |
| `extern fn`, `export`, the header | `P-8` to `P-11` | yes | n/a: refused | yes | yes | n/a: functions and a header, no data |
| `worker`, sendable, `anti.thread` | `K-1` to `K-10` | yes | `Atomic`, `Locked`, `Channel` | yes | n/a: `anti.thread` is generic, and no generic is exported | `Atomic` and `Locked`. `Channel` refused |
| Pattern literals | `R-1` to `R-7` | yes | yes, the copying module compiles it | yes | n/a: `Regex` and `Match` are not exported | n/a: refused by `J-4` |
| Format values, `Sink`, `Text` | `W-1` to `W-8` | yes | yes, under `Text` | yes | n/a: `P-10` takes no `Format` and no interface | n/a: a format value is no field by `W-1`, and `J-2` holds the `*Sink` of the writer |
| JSON save and load | `J-1` to `J-7` | yes | yes | yes | n/a: no generic, class or interface is exported | the subject |
| Memory checks | `B-7` | yes | yes | dev alone | n/a: a build option, no item | n/a: a build option. Leaks of what the reader makes stand under `M-8` and `J-1` |
| Handles | `LIB-2`, `LIB-3` | yes | yes | trap in dev, end in release | n/a: `Handle` is not exported | the empty handle |
| `List`, `Map`, `Set` | `LIB-14` | yes, tested from library files | yes | yes | n/a: no generic is exported | through `json.Custom` |
| `anti.graphics`, `anti.audio` | `LIB-16` to `LIB-32`, `LIB-34` to `LIB-36` | yes | n/a: no generic item | yes | n/a: no item is exported | n/a: the structs stand under `T-6`, the enums under `T-10` and the handles under `LIB-2` |
| `tests` blocks | `TOOL-5`, `TOOL-6` | n/a: never in a library file | yes | `anti test` and `--release` | n/a: every build but a test run drops the block | n/a: functions, no data |

## Later list

The code of these features is deleted from the v2 tree, not kept dormant.
A feature of this list may come back from the history of git.

1. Variants.
2. `export class` and `export type`.
3. `select` over `Channel<T>`.
4. `HashMap`, `HashSet`, `BitSet`, the sorted collections, `Pool<T>`,
   `Tree<T>`, `PriorityQueue<T>`, `Deque`, `Ring` and `Grid`.
5. `ConcurrentMap` and `SpscRing`.
6. `anti.toml`, `anti.config` and `anti.log`.
7. Simd structs.
8. The check of the group names of a pattern literal, and `ByteRegex`.
9. Labels on loops.
10. Text that a worker can receive.
11. The variables of `-g`.
12. 3D, cameras and shaders in `anti.graphics`.
13. The modules over SQLite, Mbed TLS and the network.
14. `as?` to an interface.
15. The doc examples and doc warnings of `anti check`, and `anti doc --dev`.
16. `--bundle-runtime`, `--soname` and the profile options.
17. `anti bind --probe` and `anti bind --header`.
18. A `link` line for a system library of the glibc sysroot.

## Spec choices

Eddie confirmed every choice that the rules give with its reason on
2026-12-02, in the fourth set of answers.

## Contradictions found

Each input below contradicts a decision of `docs/v2-decisions.md`. The
specification follows the decision.

1. `build/v2/design-core.md` infers a kept bit per pointer parameter and
   lists `keep` among the drops. Answer 1 of the second set of 2026-12-02
   declares `keep`, so `L-11` adds it as a fourteenth contextual word and
   `M-13` to `M-16` replace the bit.
2. `build/v2/review-design-2.md` asks that an interface function lend every
   pointer parameter and that a returned parameter carry a second bit. The
   same answer has an interface function declare the mark. `M-11` keeps a
   returned reference at the caller from the signature alone.
3. `build/v2/design-core.md` makes no class a type argument and writes
   `Map<str, *List<int>>`. Answer 2 of the second set allows a class held in
   place, which `G-7` builds.
4. The coordinator's settlement of answer 3 had the JSON reader run no
   `construct`. Answer (a) of the fourth set of 2026-12-02 runs a
   `construct` without parameters and refuses a class whose `construct`
   takes some, which `J-4` and `J-5` follow.
5. `build/v2/design-core.md` writes nothing for a `?*T` without `own`.
   Answer 3 of the second set writes `null`.
6. `build/v2/design-core.md` writes nothing for a function value. Answer 3
   of 2026-12-02 has the writer write every field, so `J-4` refuses a `fn`
   field and `J-3` writes a `?fn` as `null`.
7. `build/v2/design-core.md` speaks of "the memory checks of dev mode".
   Answer 9 turns them on for `anti run` and `anti test` alone, so a dev
   build of `anti build` has them with `--memory-checks`, by `B-7`.
