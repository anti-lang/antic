---
title: "Flow"
description: "How a program chooses between lines, repeats them and stops: if, while, for, switch, break, continue and defer."
summary: "`if` and `while`, `for` over numbers and over the elements of a collection, and `switch` to choose between values. Also `break` and `continue`, `defer` for cleaning up, and when a function needs a `return`. For each you read how antic builds it and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 40
tags: [compilers, programming-languages]
keywords: [control flow, if, while, for loop, switch, break, continue, defer, missing return, noreturn]
---

Normally a program runs its lines from top to bottom. The statements in this chapter change that order. With them a program chooses between lines, repeats lines, or leaves a block early. You also read how to run a cleanup every time a block ends.

Each section starts with a part called "In short". It says what the feature is for, shows a small program and gives the cost. If you are learning the language, read those six parts first. The other parts contain every rule, explain what the compiler makes of the feature, and give the exact cost. Read them when you need them.

| You want to | Section |
|---|---|
| run lines only if a condition is true, or repeat them as long as it is true | [if and while](#if-and-while) |
| count, or do something with every element of a list or an array | [for: counting and going through a collection](#for-counting-and-going-through-a-collection) |
| choose what to do by comparing one value with a list of values | [switch](#switch) |
| stop a loop early, or skip the rest of one turn | [break and continue](#break-and-continue) |
| clean something up, no matter how a block ends | [defer](#defer) |
| understand why the compiler asks for a `return` | [When a function needs a return](#when-a-function-needs-a-return) |

Three rules are the same in the whole chapter:

- A condition must be a `bool`, so `true` or `false`. A number or a pointer does not count as true.
- You always write the braces around a block. A variable that you declare between them exists only until the closing brace.
- None of these statements reserves memory by itself or uses a lock.

## if and while

### In short

`if` runs a block when its condition is true. The block after `else` runs when the condition is false. `while` repeats a block as long as its condition is true. It checks the condition before each turn. One run of the block is called a turn.

You do not need parentheses around a condition. After the condition of a `while` you write the word `do`. `&&` means "and", and `||` means "or". To check another condition after the first one, write `else if`, as two words.

```anti
//! name: savings
import anti.io;

fn rate(balance: int) -> int
{
	if balance >= 2000 {
		return 5;
	} else if balance >= 1000 {
		return 3;
	} else {
		return 1;
	}
}

fn main() -> int
{
	let balance = 900;
	let years = 0;
	while balance < 1500 do {
		balance += 100 + balance * rate(balance) / 100;
		years += 1;
	}
	io.println(f"{balance} euro after {years} years");
	return 0;
}
```

```text output
1553 euro after 5 years
```

The function `rate` checks its conditions from top to bottom. The first condition that is true decides which `return` runs. The loop in `main` adds money until the balance is at least 1500, and it counts the years. If the balance started at 1500, the block would not run at all, and `years` would stay 0.

Use a `while` when you do not know beforehand how often the block must run. Use a `for` to count or to go through the elements of a list. An `if` has no result that you can store in a variable. Instead, assign to the variable inside each block, or write a function that returns the value.

Cost: one comparison and one branch for each condition. A branch is an instruction that jumps to another place in the program if a condition is true. Each turn of a `while` checks the condition once and then jumps back to the start.

### Compared with Java, C and C++

In C and C++ a condition can be a number or a pointer. Zero and the null pointer count as false, and everything else counts as true. In Java a condition must be a `boolean`.

All three languages need parentheses around the condition and let you leave out the braces. All three have the conditional expression `c ? a : b`. An assignment is an expression in all three, so you can write one inside a condition.

### All the rules

An `if` has a condition and a block. You can add more conditions with `else if`, and a last block with `else`. The braces are required. Parentheses around the condition are allowed but not needed.

A condition must have the type `bool`. Anti does not turn a number or a pointer into a `bool`. To check a number, write `n != 0`. To check whether a pointer is present, write `p != none`.

`&&` and `||` evaluate the left side first. They evaluate the right side only if the left side does not already decide the result. `!` turns `true` into `false` and `false` into `true`.

`while cond do { }` checks its condition before each turn, so the block runs zero or more times. It is the only loop with a condition. Sometimes the block must run once before the first check. Then write `while true do { }` and leave the loop with a `break` or a `return`. The function `digits` in the next example does this.

An `if` is a statement and has no value. Anti has no conditional expression such as `c ? a : b`. An assignment is a statement too, so you cannot write one inside a condition.

A variable that you declare in a block no longer exists after the block. The condition of a `while` is outside the block, so it can use only variables that are declared before the loop.

```anti
//! name: branch
import anti.io;

export fn sign(x: int) -> int
{
	if x > 0 {
		return 1;
	} else if x < 0 {
		return -1;
	} else {
		return 0;
	}
}

export fn odd_part(n: int) -> int
{
	while n > 1 && (n & 1) == 0 do {
		n = n >> 1;
	}
	return n;
}

export fn digits(n: int) -> int
{
	let count = 0;
	while true do {
		count += 1;
		n = n / 10;
		if n == 0 {
			break;
		}
	}
	return count;
}

export fn length(p: ?*int) -> int
{
	if p != none && *p > 0 {
		return *p;
	}
	return 0;
}

fn main() -> int
{
	io.println(f"sign {sign(7)} {sign(-7)} {sign(0)}");
	io.println(f"odd_part {odd_part(48)} {odd_part(7)}");
	io.println(f"digits {digits(0)} {digits(1234)}");
	let n = 12;
	io.println(f"length {length(&n)} {length(none)}");
	return 0;
}
```

```text output
sign 1 -1 0
odd_part 3 7
digits 1 4
length 12 0
```

The word `export` before a function makes it available to C. Here it also keeps the function in a release build, so that the excerpts below can show it. [Chapter 5]({{% relref "05-functions" %}}) describes it.

- `sign` returns 1, -1 or 0 for a number above zero, below zero, or zero.
- `odd_part` divides `n` by 2 as long as `n` is even. `n & 1` is the last bit of `n`, and it is 0 for an even number.
- `digits` counts the digits of a number. The number 0 has one digit, so the block must run once before the check.
- `length` reads a number through a pointer that can be missing, and returns 0 when the pointer is missing.

When you compare a local variable or a parameter with `none`, the compiler remembers the result. In `length` the parameter `p` has the type `?*int`, which is a pointer or `none`. After `p != none &&`, and inside the block, `p` cannot be `none`. There its type is `*int`, so `*p` is allowed. This is called narrowing. [Chapter 7]({{% relref "07-optionals" %}}) contains the full rule. It also describes `if let` and `let ... else`, which give the checked value a new name.

A function with a result must return a value on every path. A path is one way through the function, from its start to a place where it ends. To check this, the compiler looks at the kind of the last statement. An `if` is accepted as the last statement when it has an `else` and every block leaves the function. [When a function needs a return](#when-a-function-needs-a-return) lists all accepted statements, for every kind of function and handler.

The compiler does not accept the following five examples. The first line of each one shows the error.

```anti refused
//! error: a condition has type `bool`, found `int`
let n = 3;
if n {
	n = 0;
}
```

```anti refused
//! error: a condition has type `bool`, found `?*int`
fn length(p: ?*int) -> int
{
	if p {
		return 1;
	}
	return 0;
}
```

```anti refused
//! error: expected `{`
let n = 3;
if n > 0
	n = 0;
```

```anti refused
//! error: expected `do`
let n = 3;
while n > 0 {
	n -= 1;
}
```

```anti refused
//! error: `forever` can reach its end without `return`
fn forever() -> int
{
	while true do {
		break;
	}
}
```

In the first two, the condition is a number and a pointer. The third has no braces, and the fourth has no `do`. In the last one, the `break` leaves the loop, so the function could end without a result.

### How the compiler implements it

antic, the compiler, first translates your program to IR. IR stands for intermediate representation: a form between your source code and machine code. In the IR a function is a list of basic blocks. A basic block is a row of instructions that always run one after the other. You can enter it only at the top and leave it only at the bottom. The statements of this chapter become basic blocks with branches between them.

Two statements also call a function. A `for` over a collection calls the functions that give the next element. A `switch` on a `str` calls the runtime to compare the texts. The runtime is the small library, written in C, that is part of every Anti program. A dev build also calls the runtime when a check fails.

An excerpt marked `ir` shows the IR of antic, which `antic --dump-ir` prints. [Chapter 2]({{% relref "02-how-antic-works" %}}) explains it. You can read it as follows:

- `b0`, `b1` and so forth are the names of the basic blocks.
- `%0`, `%1` and so forth are values. The first ones are the parameters.
- `branch %c, b1, b2` goes to `b1` if `%c` is true, and otherwise to `b2`.
- `jump b1` always goes to `b1`.

The IR contains the checks of a dev build in both modes. A release build removes those blocks later.

An `if` becomes one conditional branch for each condition, and one block for each body. A loop becomes a block for the check, a block for the body and a jump back. `&&` and `||` become branches too. The right side has a block of its own, which is skipped when the left side decides the result.

```ir excerpt=branch target=linux-x86_64 mode=dev
export fn branch.odd_part(%0: i64) -> i64 {
b0:
    jump b1
b1:
    %1 = sgt i8 %0, 1
    branch %1, b4, b3
...
b3:
    ret i64 %0
b4:
    %2 = and i64 %0, 1
    %3 = eq i8 %2, 0
    branch %3, b2, b3
...
b6:
    %7 = sshr i64 %0, 1
    %0 = copy i64 %7
    jump b1
}
```

This is `odd_part`, and `%0` is `n`.

- `b1` is the condition of the `while`. `sgt` means "signed greater than", so the first instruction checks `n > 1`. If that is false, the branch goes to `b3`.
- `b4` is the right side of `&&`, `(n & 1) == 0`. It runs only if the left side was true.
- `b6` is the body. `sshr` shifts the bits to the right, `copy` assigns the result to `n`, and `jump b1` goes back to the condition.
- `b3` comes after the loop. Both sides of the `&&` go there when they are false.

The blocks that are left out check whether the number of bits to shift is allowed. [Chapter 3]({{% relref "03-values" %}}) describes that check.

antic then translates the IR to LLVM IR. This is the language of LLVM, the set of tools that makes the machine code. In a dev build antic translates one instruction at a time and runs no optimizer. Every local variable and every intermediate result then has a place in the stack frame. The stack is the memory for local variables, and a frame is the part of it that one call uses.

```llvm excerpt=branch target=linux-x86_64 mode=dev
define internal noundef i64 @sign(i64 noundef %p0) #0 {
b0:
  %t0 = alloca i64, align 8
  %t1 = alloca i8, align 1
  %t2 = alloca i8, align 1
  store i64 %p0, ptr %t0, align 8
  %v0 = load i64, ptr %t0, align 8
  %v1 = icmp sgt i64 %v0, 0
  %v2 = zext i1 %v1 to i8
  store i8 %v2, ptr %t1, align 1
  %v3 = load i8, ptr %t1, align 1
  %v4 = trunc i8 %v3 to i1
  br i1 %v4, label %b1, label %b2
```

This is the start of `sign`.

- Each `alloca` line reserves a place in the frame: for `x` and for the results of the two conditions.
- `icmp sgt` compares `x` with 0. The result is one bit.
- `zext` makes a byte of it, an `i8`, because a `bool` is one byte in Anti.
- `store` writes that byte to its place in the frame, and `load` reads it back.
- `trunc` makes one bit of it again, because the branch instruction `br` needs one bit.

So in a dev build a condition needs one comparison, one store, one load and one branch.

In a release build the optimizer of LLVM, a program called `opt`, works on this code. It removes the places in the frame and rewrites the branches.

```llvm excerpt=branch target=linux-x86_64 mode=release
define internal noundef range(i64 -1, 2) i64 @sign(i64 noundef %p0) #1 {
b0:
  %common.ret.op = tail call i64 @llvm.scmp.i64.i64(i64 %p0, i64 0)
  ret i64 %common.ret.op
}
```

`opt` replaced the whole `if` chain of `sign` by one comparison with three results, `llvm.scmp`. Its result is -1, 0 or 1. The function no longer contains a branch.

```llvm excerpt=branch target=linux-x86_64 mode=release
b0:
  %v1.not = icmp eq ptr %p0, null
  br i1 %v1.not, label %common.ret, label %b3
...
b3:                                               ; preds = %b0
  %v9 = load i64, ptr %p0, align 8, !tbaa !12
  %spec.select = tail call i64 @llvm.smax.i64(i64 %v9, i64 0)
  br label %common.ret
```

This is `length` in a release build. The check for `none` compares the pointer with null, the address 0. That check stays a branch, because the `load` in `b3` must not run for a null pointer. The second condition and the two `return` statements became one instruction, `smax`. Its result is the larger of `*p` and 0.

```asm excerpt=branch target=linux-x86_64 mode=release
<length>:
testq %rdi, %rdi
je 0x15 <length+0x15>
movq (%rdi), %rax
movq %rax, %rcx
sarq $0x3f, %rcx
andnq %rax, %rcx, %rax
retq
xorl %eax, %eax
retq
```

These are the machine instructions of `length` for an x86-64 processor. `testq` and `je` are the check for `none`. The first `movq` loads the number. The next three instructions calculate the larger of that number and 0 without a branch. On arm64, the kind of processor in newer Macs, the check for `none` is one instruction, `cbz`.

In the source of the compiler: `if_statement` and `statement` in `src/antic/parser_stmt.c` read these statements. `check_condition`, `checked_against_none` and `stmt_leaves` in `src/antic/sema_stmt.c` check the condition, the narrowing and the missing `return`. `lower_if` and `lower_loop` in `src/antic/lower_stmt.c` write the blocks. `src/antic/llvm_emit_function.c` writes each `branch` as a `br`.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| A condition | one comparison, one store and one load of a byte in the frame, one conditional branch | one comparison and one branch, or other code without a branch if `opt` chooses that |
| `&&` and `||` | one conditional branch for each side | one branch for each side, or one `and` if both sides are safe to evaluate |
| One turn of a `while` | the condition and one jump back | the condition |
| Narrowing | nothing, because only the compiler uses it | nothing |
| Memory reserved on the heap | 0 | 0 |
| Calls into the runtime | 0 | 0 |
| Locks and atomic operations | 0 | 0 |
| Checks added by the compiler | none | none |

The heap is the memory that a program reserves while it runs, for example with `alloc`. An atomic operation is a slower instruction that threads use to share data safely.

The compiler adds no check for an `if` or a loop itself. The checks in `odd_part` and `digits` belong to the operators `>>`, `/` and `+=`. [Chapter 3]({{% relref "03-values" %}}) gives their cost.

Some jobs can be written in more than one way. This table helps you choose:

| Job | Write | Cost |
|---|---|---|
| count from one number to another | `for i in lo..hi` | one comparison for each turn. The counter cannot overflow at the end of its type, and `opt` can work out the number of turns |
| repeat until something in the body decides to stop | `while cond do { }` | the condition for each turn |
| run the body once before the first check | `while true do { }` with an `if` and a `break` at the end | the condition for each turn, but not before the first one |
| compare one value with a list of constants | `switch` | in a release build a table or a jump, if `opt` finds one |
| check whether a value lies between two bounds | `x >= lo && x < hi` | two comparisons, or one in a release build if the bounds are constants |

If you count with `i += 1` in a `while`, a dev build checks each addition for overflow. Overflow means that a number becomes too large for its type. A `for` over the same numbers does not need that check, as the next section shows. So use a `for` to count.

### What to watch out for

If you know Java:

- You write a loop as `while cond do { }`. Without the `do` the compiler gives an error.
- Anti has no `c ? a : b`. Use an `if` with an assignment in each block.
- A check for `none` narrows a local variable or a parameter, but not a field. Copy the field into a local variable first. The check also does not narrow a variable whose address you take with `&`, or one that a closure assigns to. A closure is a function without a name that uses the variables around it. In all these cases you can use `if let`.

If you know C:

- `if n` and `if p` are not allowed. The condition must be a `bool`.
- `if x = 1` is an error, because an assignment is a statement.
- The braces are required, so an `else` can never belong to the wrong `if`.
- Anti has no `do { } while (cond)`. Use `while true do { }` with a `break`, which runs the body once before the first check.

If you know C++:

- An object of a class can never be used as a condition. There is nothing like `explicit operator bool`.
- You cannot declare a variable in an `if`, as in `if (auto x = f())`. For an optional value there is `if let`, which gives the value a name. [Chapter 7]({{% relref "07-optionals" %}}) describes it.
- After `p != none`, the variable is a normal `*T` in the block. Using `*p` there adds no hidden check.

## for: counting and going through a collection

### In short

`for` runs a block once for each number in a range, or once for each element of a list or an array.

- `for i in 0..5` counts 0, 1, 2, 3 and 4.
- `for x in items` gives you each element, one after the other.
- `for i, x in items` also gives you the index of the element, if `items` is an array.

```anti
//! name: week
import anti.io;

fn main() -> int
{
	let degrees = [14, 17, 21, 19, 16];
	let warmest = 0;
	for day, d in degrees {
		if d > degrees[warmest] {
			warmest = day;
		}
	}
	io.println(f"day {warmest} was the warmest, {degrees[warmest]} degrees");

	for d in &degrees {
		*d = *d * 9 / 5 + 32;
	}
	for day in 0..degrees.len by 2 {
		io.println(f"day {day}: {degrees[day]} F");
	}
	return 0;
}
```

```text output
day 2 was the warmest, 21 degrees
day 0: 57 F
day 2: 69 F
day 4: 60 F
```

The first loop looks for the highest number and remembers its index in `warmest`. The second loop changes every element from Celsius to Fahrenheit. The third loop visits every second day, because `by 2` makes the counter go up by 2.

The end of a range is not included. So `0..degrees.len` contains only valid indexes of the array.

`for d in degrees` gives you a copy of each element, and you cannot change it. `for d in &degrees` gives you a pointer to each element, and with `*d` you change the element itself. "[Pointers, arrays and slices in short]({{% relref "03-values#pointers-arrays-and-slices-in-short" %}})" in chapter 3 explains both.

`for x in items` also works for a `List`, a `Map` and your own collections. The version with an index works only for an array or a slice. A slice is a pointer to a row of elements, together with their number. For a list, write `for i, x in list.items()`, because `items()` returns the elements as a slice.

Use a `while` when the body decides how long the loop goes on.

Cost: a counter, and one comparison for each turn of a range. Over an array each turn also copies one element. Over a collection each turn calls the function that returns the next element. The loop reserves no memory.

### Compared with Java, C and C++

C has the `for` with three parts, `for (init; test; step)`, and Java and C++ have it too. Java also has `for (T x : items)` for an array or an `Iterable`. It calls `iterator()`, `hasNext()` and `next()`. C++ has `for (auto x : items)`, which calls `begin()` and `end()`. It copies each element, unless the variable is a reference.

### All the rules

Anti has no `for` with three parts. A `for` goes through a range or through a row of elements. For every other loop you use a `while`.

A range is written `lo..hi`. It starts at `lo` and stops before `hi`.

- Both bounds must have the same integer type. The loop variable has that type too.
- Each bound is evaluated once, before the first turn.
- If `lo` is equal to `hi` or larger, the block does not run.
- If you do not need the number, leave the variable out: `for lo..hi { }`.

With `by k` you set the step, which is the difference between two numbers. `k` must be a constant expression, so the compiler must know its value. `by -k` visits the same numbers as `by k`, in reverse order. For example, `0..10 by -3` gives 9, 6, 3 and 0. The loop never calculates a number outside the range. So a range can safely end at the largest value of its type.

`for x in e` goes through a slice, an array, a collection or an iterator. An iterator is an object that returns one element at a time. There are four versions:

| You write | You get |
|---|---|
| `for x in e` | the elements. For a slice or an array, `x` is a copy of the element |
| `for x in &e` | a pointer to each element of a slice or an array. You may use it only during that turn |
| `for i, x in e` | the index and the element of a slice or an array |
| `for (k, v) in m` | the parts of each element, if the elements are tuples. For a map these are the key and the value |

You cannot assign to the variable of a `for`, and it no longer exists after the loop. You also cannot take its address with `&`. If the variable is an array itself, you cannot go through it with `for y in &x`. When you need to change the value, write `let own = x;` in the body. This gives you a copy of your own.

```anti
//! name: loops
import anti.io;
import anti.text;
import anti.collection.{List};

export fn sum_to(n: int) -> int
{
	let total = 0;
	for i in 0..n {
		total +%= i;
	}
	return total;
}

fn total_of(items: *List<int>) -> int
{
	let sum = 0;
	for x in items {
		sum +%= x;
	}
	return sum;
}

fn main() -> int
{
	let b = text.Builder { };
	for i in 0..10 by 3 {
		b.add(f"{i} ");
	}
	for i in 0..10 by -3 {
		b.add(f"{i} ");
	}
	for 0..2 {
		b.add("tick ");
	}
	io.println(b.text());

	let squares = [1, 4, 9];
	for p in &squares {
		*p += 1;
	}
	for i, x in squares {
		io.println(f"{i}: {x}");
	}

	let numbers = List<int> { };
	numbers.push(3);
	numbers.push(4);
	io.println(f"sum_to {sum_to(5)}, total_of {total_of(&numbers)}");
	io.println(f"iterator {size_of(collection.ListWalk<int>)} bytes");
	return 0;
}
```

```text output
0 3 6 9 9 6 3 0 tick tick 
0: 2
1: 5
2: 10
sum_to 10, total_of 7
iterator 40 bytes
```

- The first line of the output comes from the first three loops. They count up in steps of 3, visit the same numbers in reverse order, and run two turns without a variable. `text.Builder` collects the pieces of text.
- `for p in &squares` adds 1 to each element of the array. `for i, x in squares` then prints the index and the new value.
- `sum_to` adds the numbers from 0 to `n - 1`. `+%=` is an addition that starts again at the lowest value when the result is too large.
- `total_of` goes through a list. `items` is a pointer to the list, and `for x in items` accepts that.

`List<int>` is a list from `anti.collection` that can grow. [Chapter 16]({{% relref "16-collections" %}}) describes it.

You can also make your own type work with `for`. Two functions with fixed names do this:

- A collection has `operator fn iter(self)`. It returns a new iterator each time it is called.
- An iterator has `operator fn next(self) -> ?T`. It returns the next element, or `none` when there are no more elements.

`for x in c` calls `iter` once, and then `next` before each turn. If you write `for x in it` with an iterator, the loop uses that iterator itself and calls only `next`. "Going through a collection" in [chapter 16]({{% relref "16-collections#going-through-a-collection" %}}) shows an example.

The type that `next` returns decides what `x` is. For `?T` it is a copy of the element, and for `?*T` it is a pointer to the element. This is why `for x in &e` works only for a slice or an array: an iterator already decides what it returns.

Do not add or remove elements of a collection while a loop goes through it. If this happens in a dev build, the program stops with a message. The message names the collection, the loop and the place of the change.

The compiler does not accept the following examples.

```anti refused
//! error: the step of `by` is not 0
let total = 0;
for i in 0..10 by 0 {
	total += i;
}
```

```anti refused
//! error: a variable is not a constant expression
fn sum(step: int) -> int
{
	let total = 0;
	for i in 0..10 by step {
		total += i;
	}
	return total;
}
```

```anti refused
//! error: `i` is the variable of a `for` and is read-only
for i in 0..10 {
	i = 5;
}
```

```anti refused
//! error: `x` is a copy, write `for x in &items`
let items = [1, 2, 3];
for x in items {
	x = 5;
}
```

```anti refused
//! error: a `for` range counts over an integer, found `f64`
let turns = 0;
for t in 0.0..1.0 {
	turns += 1;
}
```

```anti refused
//! error: `for` walks a range, a slice, an array, a collection or an iterator, found `int`
let total = 0;
for x in 5 {
	total += x;
}
```

```anti refused
//! error: `for i, x` binds the index and the element of a slice or an array
let total = 0;
for i, x in 0..10 {
	total += i;
}
```

```anti refused
//! error: unknown name `i`
fn last() -> int
{
	for i in 0..3 { }
	return i;
}
```

The first two have a step of 0 and a step that is a variable. The next two assign to the loop variable. After that come a range of floating point numbers, a loop over a single number, and an index for a range. The last example uses the loop variable after the loop.

### How the compiler implements it

A loop over a range has a counter, one check before the loop and one check for each turn.

```ir excerpt=loops target=linux-x86_64 mode=dev
export fn loops.sum_to(%0: i64) -> i64 {
b0:
    %1 = copy i64 0
    %2 = copy i64 0
    %3 = copy i64 %0
    %4 = copy i64 %2
    %5 = slt i8 %2, %3
    branch %5, b1, b3
b1:
    %6 = copy i64 %4
    %7 = add i64 %1, %6
...
b2:
    %8 = sub i64 %3, %4
    %9 = ule i8 %8, 1
    branch %9, b3, b4
...
b4:
    %10 = add nuw nsw i64 %4, 1
```

This is `sum_to`, where `%0` is `n` and `%1` is `total`.

- `b0` copies the two bounds to `%2` and `%3`, so the body cannot change them. It sets the counter `%4` to the lower bound. `slt` means "signed less than". This is the check for an empty range, and it is the only comparison that looks at the sign of the numbers.
- `b1` is the body. `%6` is the variable `i`, a copy of the counter.
- `b2` is the step. It calculates how far the counter is from the end, `hi - counter`. `ule` means "unsigned less than or equal". Unsigned means that the numbers are read as numbers without a minus sign. If the distance is not larger than the step, the loop ends.
- `b4` runs only if there is another turn. It increases the counter. `nuw nsw` tells LLVM that this addition cannot overflow, because the new counter is still inside the range.

A `continue` in the body would jump to `b2`.

The step never calculates a number past `hi`. In C, a loop with `i < hi; i += k` can overflow when `hi` is close to the largest value of the type. Here the check of the distance stops the loop before that. For the same reason the counter needs no overflow check in a dev build.

In a release build `opt` can work out how often this loop runs. Here it even replaces the loop by a formula.

```asm excerpt=loops target=linux-x86_64 mode=release
<sum_to>:
testq %rdi, %rdi
jle 0x1f <sum_to+0x1f>
leaq -0x1(%rdi), %rdx
leaq -0x2(%rdi), %rax
mulxq %rax, %rcx, %rax
shrdq $0x1, %rax, %rcx
leaq (%rdi,%rcx), %rax
decq %rax
retq
xorl %eax, %eax
retq
```

`testq` and `jle` are the check for an empty range. The other instructions multiply `n - 1` by `n - 2`, divide the product by 2 and add `n - 1`. The result is the sum of the numbers from 0 to `n - 1`. No instruction of the loop is left.

A loop over a slice or an array reads the pointer and the length once and uses a counter as the index. It does not check each index, because the counter always stays below that length. Each turn copies one element.

A loop over a collection consists of the calls of `iter` and `next`.

```ir excerpt=loops target=linux-x86_64 mode=release
fn loops.total_of(%0: ptr nonnull deref(size_of anti.collection.List<int>)) -> i64 {
b0:
    %2 = slot anti.collection.ListWalk<int>
    %8 = slot ?int
...
    memcopy %2, %7, anti.collection.ListWalk<int>
    jump b1
b1:
...
    branch %13, b4, b5
b2:
    %30 = load i64 %8
...
    call void @anti_rt_walk_changed(%14, 57, %17, %21, %25)
    unreachable
b5:
    %26 = call agg @anti.collection.ListWalk<int>.next(%2)
    memcopy %8, %26, ?int
...
    branch %29, b2, b3
```

This is `total_of`. A `slot` is a place in the frame. `%2` is the place for the iterator, which is 40 bytes, and `%8` is the place for the result of `next`.

- `b0` calls `iter` and copies the iterator into its slot. `items` is a pointer to the list, so the program finds the function `iter` in a table that belongs to the class of the list. A dev build first checks the pointer to that table. [Chapter 9]({{% relref "09-classes" %}}) describes both.
- `b1` runs before each turn. It checks whether the list has changed. For this, the list counts its changes. `b1` compares the count of this moment with the count from the start of the loop.
- If the two counts differ, `b4` calls `anti_rt_walk_changed`. That function prints the message and stops the program.
- `b5` calls `next`. The result is a `?int`, which has a flag that says whether there is a value. If the flag is 0, the loop ends.
- `b2` reads the element.

The count of the list is stored in an object called `Changes`. The iterator contains a `Watch`, which is a pointer to that `Changes` and the count at the start of the loop. "Going through a collection" in [chapter 16]({{% relref "16-collections" %}}) describes both, and what each change of a collection stores. If your own iterator has no field of the type `Watch`, the loop does not check for changes.

A release build removes `b4` and the comparison before it. `next` is a normal function, and `opt` can inline it. Inlining means that the body of a function replaces the call. `opt` does this if the function is small enough.

In the source of the compiler: `check_for`, `check_step` and the rule that you cannot assign to the variable are in `src/antic/sema_stmt.c`. `sema_iterate` in `src/antic/sema_expr.c` finds `iter` and `next`. In `src/antic/lower_stmt.c`, `lower_for`, `range_start` and `range_step` write a loop over a range or a slice, and `lower_for_hooks` and `walk_check` write a loop over a collection. `anti_rt_walk_changed` is in `src/rt/check.c`. `Changes` and `Watch` are in `src/std/anti/lang.anti`, and `ListWalk` is in `src/std/anti/collection.anti`.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| A range, before the first turn | copies of the two bounds, one comparison | one comparison |
| A range, each turn | one subtraction, one comparison, one addition | at most the same. Nothing for each turn if `opt` finds a formula, and less if it handles several numbers in one instruction |
| A slice or an array, each turn | one comparison, one addition, one copy of the element | the same or less |
| A collection, before the first turn | one call of `iter`, one copy of the iterator into the frame | the same, but `opt` may inline the call |
| A collection, each turn | three loads and one comparison for the counts of changes, one call of `next`, one copy of the `?T` that it returns | `next`, without the comparison of the counts |
| `for x in &e`, each turn | no copy of the element | no copy of the element |
| Memory reserved on the heap | 0 | 0 |
| Locks and atomic operations | 0 | 0 |
| Checks added by the compiler | the check for changes in a loop over a collection | none |

The iterator is stored in the stack frame of the function that contains the loop. For a `List<int>` it is a `ListWalk<int>` of 40 bytes. The last line of the example prints this size.

A release build does not check for changes. So if the body adds elements to the list, the loop can read memory that the list has already freed. Test your loops with a dev build.

The copy in `for x in e` is as large as the element. For an `int` it is one load. For a struct of 200 bytes, each turn copies 200 bytes. Use `for x in &e` to avoid that copy.

### What to watch out for

If you know Java:

- `0..10` stops before 10. `0..10 by -1` visits the same ten numbers in reverse order, so it starts at 9 and not at 10.
- If a collection changes during its own loop, a dev build stops. This is like a `ConcurrentModificationException`. A release build does not check this.
- For structs, `for x in items` gives you a copy, and you cannot change it. Use `for x in &items` to change the elements of a slice or an array. Use `for x in list.refs()` for those of a `List`.

If you know C:

- The bounds are evaluated once. If the body changes `n`, the number of turns of `for i in 0..n` stays the same.
- You cannot assign to the variable. To skip a turn, use `continue` and not `i += 1`.
- To count down, write the smaller bound first. `0..10 by -1` counts from 9 down to 0. To start at 10, write `0..11 by -1`. The range `10..0` runs no turn, with or without a step.
- The variable does not exist after the loop. If you search for something, store the result in a variable that you declare before the loop.

If you know C++:

- `for x in items` makes copies, as `for (auto x : items)` does. For a slice or an array, `for x in &items` is like `for (auto& x : items)`.
- An iterator is one struct with a function `next`. There is no pair of `begin` and `end`, and iterators are not compared with each other.
- In a dev build you are told when an iterator is no longer valid. The program stops at the next turn.

## switch

### In short

`switch` compares one value with a list of constants and runs the code that belongs to the matching one. Use it when you would otherwise write a chain of `if` statements that all check the same value. For an enum, a type with a fixed set of values, the compiler also checks that you did not forget a value.

```anti
//! name: robot
import anti.io;

enum Turn { Left, Right, Back }

fn turned(heading: int, t: Turn) -> int
{
	switch t {
		Turn.Left => return (heading + 270) % 360,
		Turn.Right => return (heading + 90) % 360,
		Turn.Back => return (heading + 180) % 360,
	}
}

fn main() -> int
{
	let heading = 0;
	for word in ["right", "right", "left", "jump"] {
		switch word {
			"left" => heading = turned(heading, Turn.Left),
			"right" => heading = turned(heading, Turn.Right),
			"back", "return" => heading = turned(heading, Turn.Back),
			else => io.println(f"unknown word: {word}"),
		}
	}
	io.println(f"heading {heading}");
	return 0;
}
```

```text output
unknown word: jump
heading 90
```

Each line inside a `switch`, such as `Turn.Left => return ...`, is called an arm. The first `switch` calculates the new heading for each kind of turn. The second `switch` compares the text in `word`. The word `jump` has no arm of its own, so the `else` arm prints the message.

Only one arm runs, so you do not write a `break`. You write a comma after each arm. One arm can have more than one value, such as `"back", "return"`.

If you later add a value to `Turn`, the function `turned` no longer compiles until you add an arm for it. If the `switch` had an `else`, you would not get that error. So leave out the `else` for an enum where you can.

An arm contains single values. For a condition such as `age < 18`, use a chain of `if` statements.

Cost: a dev build compares the value with the arms, one after the other. A release build may use a table instead. A `switch` on a `str` compares the text with the arms one by one in both builds.

### Compared with Java, C and C++

In C, C++ and Java, `switch` jumps to the `case` that is equal to the value. After that `case` the program continues with the next one, unless you write a `break`. This is called fallthrough. C and C++ can switch on integers and enums. Java can also switch on strings, and its version with arrows runs one arm without fallthrough.

### All the rules

A `switch` works on a value of an integer type, an enum, a `char` or a `str`. A `bool` is not allowed, and neither is a value whose type is a type parameter of a generic.

An arm has one or more values with commas between them, then `=>`, then a body, and a comma at the end. One arm runs, and the program never continues into the next arm.

The body of an arm is one statement or a block. After a single statement you write the comma of the arm instead of a `;`. Here are some examples:

- `1 => delete(p),`
- `1, 2 => return n,`
- `1 => save(n) catch { },`, a call that may fail, with the code that handles its error

A `let`, a `const` and a `defer` only make sense if other statements follow. In an arm you can therefore use them only inside a block.

These are the rules for the values of the arms:

- Each value is a constant expression, so the compiler must know it. It has the same type as the value of the `switch`.
- You write an enum value with its type, such as `Kind.Circle`.
- A value can appear only once in the whole `switch`. The compiler compares the values and not the way you write them. So `size_of(i64)` and `8` are the same value.
- Two names of an enum can have the same number. You can then use only one of them in a `switch`, and its arm is used for both.
- `else` is for every value that has no arm. A `switch` can have one `else`.
- For a `char` you write `char` literals, such as `'a' =>` or `'\n' =>`. The program compares their character codes as integers.

A `switch` on an enum must have an arm for every value of the enum, or an `else`. A `switch` on an integer, a `char` or a `str` may leave values out. If no arm matches and there is no `else`, it does nothing.

```anti
//! name: arms
import anti.io;

enum Kind { Circle, Square, Rect }

export fn days(month: int) -> int
{
	let n = 31;
	switch month {
		2 => n = 28,
		4, 6, 9, 11 => n = 30,
	}
	return n;
}

export fn in_month(n: int) -> bool
{
	return n >= 1 && n < 13;
}

fn level(name: str) -> int
{
	switch name {
		"debug" => return 0,
		"info", "note" => return 1,
		"warn" => return 2,
	}
	return -1;
}

fn corners(k: Kind) -> int
{
	let n = 0;
	switch k {
		Kind.Circle => { },
		Kind.Square, Kind.Rect => n = 4,
	}
	return n;
}

fn main() -> int
{
	io.println(f"days {days(2)} {days(4)} {days(12)}");
	io.println(f"in_month {in_month(12)} {in_month(13)}");
	let info = level("info");
	let trace = level("trace");
	io.println(f"level {info} {trace}");
	io.println(f"corners {corners(Kind.Circle)} {corners(Kind.Square)} {corners(Kind.Rect)}");
	return 0;
}
```

```text output
days 28 30 31
in_month true false
level 1 -1
corners 0 4 4
```

- In `days`, December has no arm, so `n` stays 31.
- In `level`, the text `"trace"` matches no arm. The program continues after the `switch` and returns -1.
- In `corners`, the empty block `{ }` says that nothing has to be done for a circle.

An arm cannot contain a range of values. `in_month` shows how to check a range: `n >= 1 && n < 13`. If you have several ranges, write a chain of `if` statements in place of the `switch`.

The compiler does not accept the following examples.

```anti refused
//! error: `switch` takes an enum, an integer, a `char` or a `str`, found `f64`
let x = 1.5;
switch x {
	1.5 => x = 0.0,
}
```

```anti refused
//! error: `switch` takes an enum, an integer, a `char` or a `str`, found `bool`
let b = true;
let n = 0;
switch b {
	true => n = 1,
}
```

```anti refused
//! error: a variable is not a constant expression
let x = 1;
let y = 1;
switch x {
	y => x = 0,
}
```

```anti refused
//! error: this value already has an arm
let x = 1;
switch x {
	1 => x = 0,
	1 => x = 2,
}
```

```anti refused
//! error: this arm names the value twice
let x = 1;
switch x {
	1, 2, 1 => x = 0,
}
```

```anti refused
//! error: this value already has an arm
let n = 8;
let r = 0;
switch n {
	size_of(i64) => r = 1,
	8 => r = 2,
}
```

```anti refused
//! error: this value already has an arm
enum Code { Ok = 0, Fine = 0, Bad = 1 }

fn rank(c: Code) -> int
{
	let r = 0;
	switch c {
		Code.Ok => r = 1,
		Code.Fine => r = 2,
		Code.Bad => r = 3,
	}
	return r;
}
```

```anti refused
//! error: the `switch` misses `Kind.Rect`
enum Kind { Circle, Square, Rect }

fn corners(k: Kind) -> int
{
	let n = 0;
	switch k {
		Kind.Circle => n = 0,
		Kind.Square => n = 4,
	}
	return n;
}
```

```anti refused
//! error: an arm of a `switch` is a statement or a block
let x = 1;
switch x {
	1 => x + 1,
}
```

```anti refused
//! error: a `switch` has one `else`
let x = 1;
switch x {
	else => x = 2,
	else => x = 3,
}
```

```anti refused
//! error: an arm of a `switch` takes `defer` in a block alone
let x = 1;
switch x {
	1 => defer x = 2,
}
```

### How the compiler implements it

antic writes a `switch` as a chain of comparisons, one for each value, in the order of your source code. The LLVM IR that antic writes contains no `switch` instruction and no jump table, neither in a dev build nor in a release build.

```ir excerpt=arms target=linux-x86_64 mode=dev
export fn arms.days(%0: i64) -> i64 {
b0:
    %1 = copy i64 31
    %2 = copy i64 %0
    %3 = eq i8 %2, 2
    branch %3, b1, b2
b1:
    %1 = copy i64 28
    jump b3
b2:
    %4 = eq i8 %2, 4
    branch %4, b4, b6
b3:
    ret i64 %1
b4:
    %1 = copy i64 30
    jump b3
```

This is `days`. `%0` is `month` and `%1` is `n`.

- `b0` sets `n` to 31 and copies the month to `%2`, so it is evaluated once. `eq` means "equal". The first comparison is with 2, the value of the first arm.
- `b1` is the body of the first arm. After it the program jumps to `b3`, the code after the `switch`.
- `b2` is the first check of the second arm. That arm has four values, so it has four checks. All of them go to the same body, `b4`.

If the last arm matches, the program has done all the comparisons before it. A dev build runs the chain in exactly this way.

In a release build `opt` recognizes the chain and chooses another solution. For `days` it makes a table.

```llvm excerpt=arms target=linux-x86_64 mode=release
@switch.table.days = private unnamed_addr constant [10 x i8] c"\1C\1F\1E\1F\1E\1F\1F\1E\1F\1E", align 8
...
b0:
  %switch.tableidx = add i64 %p0, -2
  %0 = icmp ult i64 %switch.tableidx, 10
  br i1 %0, label %switch.lookup, label %b3
...
switch.lookup:                                    ; preds = %b0
  %switch.gep = getelementptr inbounds nuw i8, ptr @switch.table.days, i64 %switch.tableidx
  %switch.load = load i8, ptr %switch.gep, align 1
  %switch.ext = zext i8 %switch.load to i64
```

The table contains one byte for each month from 2 to 11. The bytes are written as hexadecimal numbers: `\1C` is 28, `\1E` is 30 and `\1F` is 31. `b0` subtracts 2 from the month. Then it needs only one comparison, `ult`, which means "unsigned less than". In an unsigned comparison a negative number counts as a huge one, so months below 2 also fail the check. `switch.lookup` loads the byte from the table. So five comparisons became one comparison, one branch and one load, for every month.

```asm excerpt=arms target=linux-x86_64 mode=release
<days>:
addq $-0x2, %rdi
movl $0x1f, %eax
cmpq $0x9, %rdi
ja 0x1a <days+0x1a>
leaq (%rip), %rax
movzbl (%rdi,%rax), %eax
retq
```

`movl $0x1f` loads 31, the result when no arm matches. `ja` skips the table if the month is not between 2 and 11.

A `switch` on a `str` evaluates the text once and then compares it with each value, as `==` does. You do not have to import a module for it.

```ir excerpt=arms target=linux-x86_64 mode=dev
fn arms.level(%0: agg str) -> i64 {
b0:
    %1 = slot str
...
    %2 = addr @arms.0
    store ptr %2, %1
    %3 = ptradd %1, offset_of str.len
    store i64 5, %3
    %4 = load ptr %0
    %5 = ptradd %0, offset_of str.len
    %6 = load i64 %5
    %7 = load ptr %1
    %8 = ptradd %1, offset_of str.len
    %9 = load i64 %8
    %10 = call i32 @anti_rt_same_bytes(%4, %6, %7, %9)
    %11 = ne i8 %10, 0
    branch %11, b1, b2
b1:
    ret i64 0
b2:
```

This is the first comparison in `level`. A `str` consists of the address of its bytes and its length. `%1` is a `str` in the frame for the literal `"debug"`. The program stores the address of the bytes in it, and the length 5. Then it calls `anti_rt_same_bytes` with the address and the length of both texts. That function compares the lengths first. Only if they are equal does it compare the bytes, with `memcmp` from the C library. The program uses no faster way to search. So a text that matches no arm needs one call for each value.

The check in `in_month`, `n >= 1 && n < 13`, needs two comparisons with a branch between them in a dev build. In a release build the two become one, because the bounds are constants.

```llvm excerpt=arms target=linux-x86_64 mode=release
define internal noundef zeroext range(i8 0, 2) i8 @in_month(i64 noundef %p0)
b0:
  %0 = add i64 %p0, -1
  %spec.select = icmp ult i64 %0, 12
```

`add` subtracts 1, so the allowed numbers become 0 to 11. The unsigned comparison `ult` with 12 then checks both bounds at once, because a value below 1 becomes a huge unsigned number. The machine code consists of `decq`, `cmpq $12` and `setb`, without a branch.

In the source of the compiler: the case `TOKEN_SWITCH` of `statement`, and `arm_body`, in `src/antic/parser_stmt.c`. `check_switch`, `check_switch_covers` and `add_arm_constant` in `src/antic/sema_stmt.c`. `lower_switch` and `arm_test` in `src/antic/lower_stmt.c`, and `lower_compare_text` in `src/antic/lower_expr.c`.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| A `switch` on an integer, a `char` or an enum with n values | up to n comparisons and n branches, in the order of the arms | what `opt` chooses: a table of results, a table of jumps or a shorter chain |
| A `switch` on a `str` with n values | up to n calls of `anti_rt_same_bytes` | the same calls |
| Memory reserved on the heap | 0 | 0 |
| Calls into the runtime | 0, except the calls for a `str` | 0, except the calls for a `str` |
| Checks added by the compiler | none | none |

The compiler checks that a `switch` on an enum handles every value. This happens while it compiles. When the program runs, there is no extra code that catches an impossible value.

In a dev build the arms are checked in the order in which you write them. In a release build `opt` may change the order for a `switch` on an integer.

| Cost of `x >= lo && x < hi` | Dev build | Release build |
|---|---|---|
| Comparisons | two, with a branch between them | two, or one unsigned comparison if the bounds are constants |
| Calls | none, or two calls of `operator fn lt` if `x` is an object of a class | the same |

How to choose between the ways to select one path:

- If you compare an integer, a `char` or an enum with many single values, use a `switch`. A release build may make a table of it, which is faster than many comparisons. `opt` can do the same for a chain of `if` statements that compares one value with constants. So choose the `switch` because it is easier to read, and because the compiler finds a value that you wrote twice.
- For an enum, use a `switch` without `else`. The compiler then tells you when a new value has no arm. A release build can also leave out the check of the last arm, as the last section of this chapter shows.
- A `switch` on a `str` with n values compares up to n texts. If you have many texts, look the text up in a `Map<str, V>`. It hashes the text once, which means that it calculates a number from the text. With that number it finds the entry quickly. [Chapter 16]({{% relref "16-collections" %}}) describes it.
- To check ranges, use a chain of `if` statements, because an arm contains only single values.

### What to watch out for

If you know Java:

- `case 4, 6, 9, 11 ->` becomes `4, 6, 9, 11 =>`, without the word `case`.
- A `switch` has no result. Declare a variable before it and assign to that variable in the arms.
- A `switch` on a `str` compares the text with one arm after the other. It does not calculate a hash first, as Java does.

If you know C:

- The program does not continue into the next arm, so an arm needs no `break`.
- A `break` inside an arm leaves the loop around the `switch`. The next section shows this.
- In a `switch` on a `char` you must write `'a'`. The number `97` is not allowed, even though the program compares the characters as integers.
- If a `switch` on an enum misses a value, you get an error. In C it is a warning at most.

If you know C++:

- A `switch` with a `return` in every arm can be the last statement of a function. This works if it has an `else`, or if it has an arm for every value of an enum. A `switch` on an integer without `else` continues for all other values, so you need a `return` after it.
- If you add a value to an enum, every `switch` on it without an `else` stops compiling until you add an arm.

## break and continue

### In short

`break` ends a loop. `continue` skips the rest of the current turn and goes on with the next one. If loops are nested, both work on the innermost loop, the one closest around them.

```anti
//! name: settings
import anti.io;
import anti.text;

fn main() -> int
{
	let lines = ["# colours", "red", "", "green", "end", "blue"];
	let used = 0;
	for line in lines {
		if line == "" || text.starts_with(line, "#") {
			continue;
		}
		if line == "end" {
			break;
		}
		used += 1;
		io.println(f"{used}: {line}");
	}
	return 0;
}
```

```text output
1: red
2: green
```

The `continue` skips the comment and the empty line. The `break` ends the loop at the line `end`, so the program never reaches `blue`. The lines after the two `if` blocks run only for a normal line, so they need no `else` around them.

If you write a `break` in an arm of a `switch`, it ends the loop around the `switch`. If you want to leave two loops at once, put them in a function and use `return`.

Cost: one jump. If the body contains a `defer`, its statement runs before the jump.

### Compared with Java, C and C++

In C, C++ and Java, `break` leaves the innermost loop or `switch`, and `continue` starts the next turn of the innermost loop. To leave an outer loop, Java has labels, and C and C++ have `goto`.

### All the rules

`break;` ends the innermost `while` or `for`. `continue;` ends the current turn. In a `while` the program then checks the condition again. In a `for` it first goes to the next number or element.

A `break` does not leave a `switch`. Inside an arm, `break` and `continue` work on the loop around the `switch`.

Before the jump, the program cleans up every block that it leaves, starting with the innermost one. It runs the statements after `defer` and destroys the local objects of those blocks. The next section describes `defer`.

Anti has no labels and no `goto`. There are two ways to leave an outer loop. You can set a variable that the condition of the outer loop checks. Or you put both loops in a function and use `return`.

```anti
//! name: jumps
import anti.io;

export fn first_negative(p: *int, n: int) -> int
{
	let xs = []int { ptr: p, len: n };
	let at = -1;
	for i, x in xs {
		if x >= 0 {
			continue;
		}
		at = i;
		break;
	}
	return at;
}

fn main() -> int
{
	let items = [4, 0, 7, -2, 9];
	io.println(f"first negative at {first_negative(&items[0], 5)}");

	let count = 0;
	for x in items {
		switch x {
			0 => continue,
			7 => break,
			else => count += 1,
		}
	}
	io.println(f"count {count}");

	let i = 0;
	while true do {
		i += 1;
		defer io.println(f"left turn {i}");
		if i == 1 {
			continue;
		}
		if i == 2 {
			break;
		}
	}
	return 0;
}
```

```text output
first negative at 3
count 1
left turn 1
left turn 2
```

- `first_negative` skips the numbers from 0 up with `continue`. At the first negative number it stores the index and ends the loop. The line `[]int { ptr: p, len: n }` makes a slice from a pointer and a length.
- The second loop counts the 4, skips the 0 and stops at the 7. So `count` is 1.
- In the third loop the `defer` prints its line each time a turn ends. In the first turn this happens because of the `continue`, and in the second turn because of the `break`.

The compiler does not accept a `break` or a `continue` without a loop around it. A `switch` does not count as a loop.

```anti refused
//! error: `break` outside a loop
let n = 3;
if n > 0 {
	break;
}
```

```anti refused
//! error: `break` outside a loop
let x = 1;
switch x {
	1 => { break; },
}
```

```anti refused
//! error: `continue` outside a loop
let n = 3;
if n > 0 {
	continue;
}
```

You can write statements after a `break`, a `continue` or a `return` in the same block, but they can never run. The compiler makes no code for them.

### How the compiler implements it

A `break` and a `continue` are one jump each. If the program leaves blocks with a `defer`, a copy of the deferred statements comes before the jump.

The next example calls `note`. The line with `extern fn` says that `note` is a function written in C. Its code is not in this program text. The optimizer cannot look inside it, so it never removes a call of it. [Chapter 17]({{% relref "17-c-interop" %}}) describes `extern fn`.

```anti
//! name: scan
import anti.c;

extern fn note(n: c.int);

export fn scan(p: *int, n: int)
{
	let xs = []int { ptr: p, len: n };
	for x in xs {
		defer note(2);
		if x == 0 {
			continue;
		}
		if x < 0 {
			break;
		}
		note(1);
	}
}
```

```ir excerpt=scan target=linux-x86_64 mode=dev
b3:
    %14 = add i64 %7, 1
    %7 = copy i64 %14
    jump b1
b4:
    lifeend %2
    ret
b5:
    call void @note(2)
    jump b3
...
b7:
    call void @note(2)
    jump b4
b8:
    call void @note(1)
    call void @note(2)
    jump b3
```

- `b3` is the step of the `for`, and `b4` is the code after the loop. `lifeend` says that the place `%2` in the frame is no longer used.
- `b5` is the `continue`. It calls `note(2)`, the deferred statement, and jumps to the step.
- `b7` is the `break`. It calls `note(2)` too and jumps to the end of the loop.
- `b8` is the end of the body. After `note(1)` it also calls `note(2)`.

So the function contains the call `note(2)` three times: once for each place where the block can end.

In a release build `opt` may combine such copies. In this example the `continue` and the end of the body share one call. The `break` has a call of its own.

```asm excerpt=scan target=linux-x86_64 mode=release
<scan>:
...
movl $0x2, %edi
callq 0x2a <scan+0x2a>
incq %r15
...
movl $0x1, %edi
callq 0x45 <scan+0x45>
jmp 0x20 <scan+0x20>
...
movl $0x2, %edi
...
jmp 0x66 <scan+0x66>
```

The number 2 for `note(2)` is loaded by `movl $0x2, %edi`. The first one is at the address `0x20` of the function. Together with the `callq` after it, it is the deferred call for the `continue` and for the end of the body. After `note(1)` the instruction `jmp 0x20` goes back to it. The second `movl $0x2, %edi` belongs to the `break`. The `jmp` at the end is a tail call: the function jumps to `note`, and `note` returns directly to the caller of `scan`.

In the source of the compiler: the cases `STMT_BREAK` and `STMT_CONTINUE` of `check_stmt` in `src/antic/sema_stmt.c` give the error outside a loop. The same cases of `lower_stmt_kind` in `src/antic/lower_stmt.c` call `lower_run_defers_to` and write the jump. `lower_block` skips the statements after it.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| `break` | one jump | one jump or none |
| `continue` | one jump | one jump or none |
| Deferred statements of the blocks that are left | each runs once, from a copy of its code at this place | the same, but `opt` may combine copies |
| Memory reserved on the heap | 0 | 0 |
| Calls into the runtime | 0 | 0 |
| Checks added by the compiler | none | none |

The program becomes larger when a block has more places where it ends. A block with d deferred statements and e such places has d times e copies in the IR.

The two ways to leave more than one loop also have a cost:

- A variable that the outer condition checks needs one store at the place where you set it. A dev build adds one load and one comparison for each turn of the outer loop.
- A function with both loops and a `return` needs one call, unless `opt` inlines it. You need no extra variable. The function also gives a name to what you search for.

### What to watch out for

If you know Java:

- You cannot give a loop a label, so there is no `break outer;`. Put the loops in a function and use `return`.
- A `break` in an arm of a `switch` leaves the loop around the `switch`. In Java it leaves only the `switch`.

If you know C:

- An arm of a `switch` needs no `break`. If you write one out of habit, it ends the loop.
- In a `for`, `continue` goes on with the next number, as in C. In a `while` your own code moves the loop forward, so do that before the `continue`.
- There is no `goto`. For a cleanup at the end of a function, use `defer`.

If you know C++:

- A `break` and a `continue` destroy the local objects of a class, as in C++.
- The code of a `defer` is copied to each place where the block ends. It is not one function that all these places call.

## defer

### In short

With `defer` you write a statement that runs later, when the block ends. You use it to clean up. You write the cleanup directly after the line that makes it necessary. It then runs no matter how the block ends, also with a `return` in the middle.

```anti
//! name: stock
import anti.io;
import anti.text;

fn report(name: str, counts: []int)
{
	let title = text.format(f"== {name} ==");
	defer delete(title);
	io.println(title);
	defer io.println("end of report");

	if counts.len == 0 {
		io.println("nothing in stock");
		return;
	}
	let total = 0;
	for n in counts {
		total += n;
	}
	io.println(f"{total} pieces");
}

fn main() -> int
{
	let apples = [12, 30];
	report("apples", apples[0..apples.len]);
	report("pears", apples[0..0]);
	return 0;
}
```

```text output
== apples ==
42 pieces
end of report
== pears ==
nothing in stock
end of report
```

`text.format` makes a new text, and the program must delete it later. The `defer` on the next line does that. For the pears the function ends early with a `return`, and the title is still deleted.

If a block has more than one `defer`, the last one runs first. So `report` first prints `end of report` and then deletes `title`.

The parameter `counts` is a slice, `[]int`, so `report` works for any number of values. The number of elements is part of the type of an array, so an array would not do that. `apples[0..apples.len]` makes a slice of the whole array. There is no shorter way to write this.

Use `defer` for everything that a block opens or reserves and must close or free again. For a `List`, or another object of a class that you declare with `let`, you need no `defer`. It cleans up by itself.

Cost: the statement itself, which runs once. The compiler copies its code to each place where the block can end. So the program becomes a little larger, but it has nothing extra to remember while it runs.

### Compared with Java, C and C++

In C you free everything at the end of the function, often after a label that you reach with `goto cleanup`. In C++ you put the cleanup in a destructor, which runs every time the scope ends. In Java you write it in `finally`, or you open the resource in `try (...)`. None of the three has a separate form for a cleanup that is needed only after a failure.

### All the rules

`defer stmt;` makes `stmt` run each time the block that contains it ends. A block can end at its closing brace. It can also end with a `return`, a `break`, a `continue`, or an error that leaves the block. If a block has more than one `defer`, they run in reverse order: the last one first.

Sometimes you want a cleanup only after a failure. Then declare a variable of type `bool` and set it to `true` when the work has succeeded. The `defer` checks that variable. The next example does this with `built`.

The examples in this section use functions that can fail. [Chapter 6]({{% relref "06-errors" %}}) describes these fully. For now you need to know this:

- A function marked `may fail` can end with an error. `fail` does that.
- `try` before a call passes the error of that call on to the caller of your function.
- `catch { }` after a call handles the error. With an empty block the program ignores it and continues.

A `defer` counts only from the line where you write it. If the block ends before the program reaches that line, the statement does not run. The statement reads its variables at the moment it runs, not at the line of the `defer`.

After `defer` you write one statement or a block. If the statement is a call that may fail, you must handle its error there, for example with `defer f.flush() catch fatal;`. Some statements are not allowed in a `defer`. The end of this section lists them.

A local object of a class with a function `destruct` is destroyed at the end of its block. This works as if you had written a `defer` directly after its declaration. [Chapter 11]({{% relref "11-ownership" %}}) describes the order.

```anti
//! name: exits
import anti.io;

fn step(name: str, ok: bool) may fail
{
	io.println(name);
	if !ok {
		fail "stopped";
	}
}

fn build(ok: bool) may fail
{
	let built = false;
	io.println("open a");
	defer io.println("defer: close a");
	defer {
		if !built {
			io.println("defer: remove a");
		}
	}
	io.println("open b");
	defer io.println("defer: close b");
	try step("write", ok);
	built = true;
	io.println("done");
}

fn order() -> int
{
	let n = 1;
	defer {
		io.println(f"deferred, n is {n}");
	}
	{
		defer io.println("inner block ends");
		n = 2;
	}
	n = 3;
	return n;
}

fn main() -> int
{
	build(true) catch { };
	io.println("--");
	build(false) catch { };
	io.println("--");
	let n = order();
	io.println(f"order gave {n}");
	return 0;
}
```

```text output
open a
open b
write
done
defer: close b
defer: close a
--
open a
open b
write
defer: close b
defer: remove a
defer: close a
--
inner block ends
deferred, n is 3
order gave 3
```

- The first call, `build(true)`, succeeds. It sets `built` to `true`, so the `defer` that checks it prints nothing.
- The second call fails in `step`, before `built` is set. So this time you see `defer: remove a`. The three deferred statements run from the last to the first.
- In `order`, the statement in the inner block runs at the closing brace of that inner block. The other deferred block prints 3, because `n` is 3 when the function returns.

In `return v;` the program first reads the whole value of `v`, and then runs the deferred statements. If a deferred statement changes the variable, the result stays the same. This is true for an `int`, a pointer, a struct, a tuple and a `str`.

```anti
//! name: results
import anti.io;

struct Pair { a: int, b: int }

fn scalar() -> int
{
	let n = 1;
	defer n = 99;
	return n;
}

fn aggregate() -> Pair
{
	let p = Pair { a: 1, b: 2 };
	defer p.a = 99;
	return p;
}

fn main() -> int
{
	let p = aggregate();
	io.println(f"scalar {scalar()}, aggregate {p.a}");
	return 0;
}
```

```text output
scalar 1, aggregate 1
```

Both functions return 1, although the deferred statement sets the variable to 99.

You cannot write a `defer` inside the statement of another `defer`, not even inside a nested block. A function that you write there is an exception. It has a body of its own, and that body may contain a `defer`.

```anti refused
//! error: `defer` inside a `defer`
let n = 0;
defer {
	defer n = 1;
	n = 2;
}
```

The next example is not accepted because `step` may fail and the `defer` does not handle its error.

```anti refused
//! error: `step` may fail and its error is not handled
fn step() may fail
{
	fail "stopped";
}

fn build() -> int
{
	defer step();
	return 0;
}
```

A deferred statement runs while the program is already leaving the block. It must therefore not leave the block itself. The compiler does not accept `return`, `break`, `continue`, `fail`, `try`, `yield` and `defer` inside a `defer`. There is one exception: a `break` or a `continue` is allowed if its loop is inside the same deferred statement.

```anti refused
//! error: `return` inside a `defer`
fn run(n: int) -> int
{
	defer return n + 1;
	return n;
}
```

### How the compiler implements it

The program does not keep a list of deferred statements while it runs. Instead, antic copies the code of the statement to each place where the block ends. If there is more than one, the code of the last one comes first.

```anti
//! name: paths
extern fn close_a();

fn step(ok: bool) may fail
{
	if !ok {
		fail "stopped";
	}
}

fn build(ok: bool) may fail
{
	defer close_a();
	try step(ok);
}
```

```ir excerpt=paths target=linux-x86_64 mode=dev
fn paths.build(%0: i8 zeroext) -> ptr {
b0:
    %1 = call ptr @paths.step(%0)
    %2 = eq i8 %1, 0
    branch %2, b2, b1
b1:
    call void @close_a()
    ret ptr %1
b2:
    call void @close_a()
    ret ptr 0
}
```

In the IR, a function that may fail returns a pointer: the address of the error, or 0 if there is no error. [Chapter 6]({{% relref "06-errors" %}}) describes this.

- `b0` calls `step` and compares the returned pointer with 0.
- `b1` runs if `step` failed. It runs the deferred `close_a` and returns the error to the caller.
- `b2` is the closing brace of `build`. It also runs `close_a`, and returns 0.

So the call of `close_a` is in the function twice. The program does not call it through a pointer and stores nothing about it in the frame. The executable contains no table for it either.

In the source of the compiler: the case `TOKEN_DEFER` of `statement` in `src/antic/parser_stmt.c` reads a `defer`. `push_exit_action`, `lower_run_defers` and `lower_run_defers_to` in `src/antic/lower_stmt.c` keep the list while the compiler runs, and write the copies. `lower_block` writes the copies for the closing brace.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| The line with the `defer` | no instruction | no instruction |
| The deferred statement | runs once when the block ends | the same |
| Size of the code | one copy of the statement for each place where the block ends | the same, but `opt` may combine copies |
| Bytes in the stack frame | 0 | 0 |
| Memory reserved on the heap | 0 | 0 |
| Calls into the runtime | 0 | 0 |
| Checks added by the compiler | none | none |

The cost is the size of the code. Suppose a block has three deferred calls and four calls with `try`. The block can end in five places: at each of the four `try` calls and at the closing brace. So the program contains each deferred call five times. If the deferred work is long, put it in a function and let the `defer` call that function.

### What to watch out for

If you know Java:

- A `defer` belongs to its block and not to the function. In the block of an `if` or a loop, it runs when that block ends.
- A `defer` works only if the program has reached it. After a `return` above it, it does not run. A `finally` always covers its whole `try`.
- An error in Anti is not an exception. The program does not search through the calling functions for a handler. A `defer` runs because its code is at every place where the block ends.

If you know C:

- The deferred statement reads its variable when the block ends. `defer delete(p);` frees the object that `p` points to at that moment. So do not assign another pointer to `p` in between.
- In C you may write `if (failed)` before a cleanup label. In Anti you write a `defer` with a block that checks a variable.
- A deferred statement cannot jump away. `return`, `fail` and `try` are not allowed in it, and neither is a `break` or `continue` of a loop outside it. So a cleanup never leaves its function early.

If you know C++:

- The order is the same as for destructors: the last one declared runs first.
- A `defer` is not an object, so you cannot cancel it as you can with a scope guard. Let its block check a variable instead.
- The result of a `return` is read before the deferred statements run. This is true for a struct as well as for an `int`. If a deferred statement changes the local variable, the caller does not see it.

## When a function needs a return

### In short

A function with `-> int` in its first line promises to return an `int`. The compiler checks this promise. It follows every path, which is every way through the function. If a path can reach the closing brace without a `return`, you get an error. So a caller can never receive a result that was not set.

```anti
//! name: parcel
import anti.io;

enum Size { Small, Medium, Large }

fn size_of_parcel(grams: int) -> Size
{
	if grams <= 2000 {
		return Size.Small;
	} else if grams <= 10000 {
		return Size.Medium;
	} else {
		return Size.Large;
	}
}

fn cents(size: Size) -> int
{
	switch size {
		Size.Small => return 425,
		Size.Medium => return 695,
		Size.Large => return 1325,
	}
}

fn main() -> int
{
	for grams in [350, 4200, 18000] {
		io.println(f"{grams} g costs {cents(size_of_parcel(grams))} cents");
	}
	return 0;
}
```

```text output
350 g costs 425 cents
4200 g costs 695 cents
18000 g costs 1325 cents
```

`size_of_parcel` ends with an `if` that has an `else`, and each block returns a value. `cents` ends with a `switch` that has an arm for each value of `Size`, and each arm returns a value. So neither function needs another `return` at the end.

The compiler looks only at the kind of statement. It does not work out what the conditions mean. If you write two separate `if` statements that together cover every number, it still gives an error. Write the second one as an `else`.

Cost: none. The compiler does this check, so nothing of it is left in the program. A path that can never be taken gets no instructions.

### Compared with Java, C and C++

Java gives the error "missing return statement" when a method with a result can reach its end. It accepts `while (true)` without a `break` as a loop that never ends.

C and C++ accept a function that ends without a `return`. The caller then reads a value that is undefined. A compiler warns about it with `-Wreturn-type` where it sees such a path. A function that never returns is marked `[[noreturn]]` in C++ and `_Noreturn` in C11.

### All the rules

The rule depends on the kind of function. Some handlers and the `else` of a `let` have a similar rule. A handler is the block after `catch`. The table shows how every path must end, and which error you get otherwise.

| Kind | Every path must end with | Error message |
|---|---|---|
| a function with a result, with or without `may fail` | `return`, `fail` or a call that never returns | `` `f` can reach its end without `return` `` |
| an anonymous function with a result | the same | `` the anonymous function can reach its end without `return` `` |
| a function that returns `never` | a call that never returns, or a `while true` without a `break` | `` `f` returns `never` and can reach its end `` |
| the handler of a call whose value you use, `let v = f() catch { }` | `yield`, `return`, `fail`, `break`, `continue` or a call that never returns | `` the handler of a value can reach its end without `yield` `` |
| the `else` of a `let` | `return`, `fail`, `break`, `continue` or a call that never returns | `` the `else` of `let` must leave the block `` |

Two kinds may reach their end:

- A function that may fail and has no result. If it reaches its end, there was no error.
- The handler of a call whose result you do not use. After `save(n) catch { };` the program continues with the next statement.

[Chapter 6]({{% relref "06-errors" %}}) describes handlers, and [chapter 7]({{% relref "07-optionals" %}}) describes the `else` of a `let`.

The compiler looks at the last statement of a block, and never at the values. The path ends if this statement is one of the following:

- `return`, `fail`, or a call of a function that returns `never`. [Chapter 5]({{% relref "05-functions" %}}) describes `never`.
- A block whose last statement ends the path.
- An `if` with an `else`, if every one of its blocks ends the path. For an `if let`, both its block and its `else` must do so.
- A `switch`, if every arm and the `else` end the path. Without an `else` this works only for an enum, with an arm for every value.
- `while true do { }`, if the body has no `break` that belongs to this loop. The condition must be the word `true` itself.

A `break` or a `continue` also ends the path of a handler and of the `else` of a `let`, because both leave the statement. They work on the innermost loop around the statement with the call. The compiler does not accept a call that may fail in the condition of a `while` or in the bounds of a `for`. So it is always clear which loop is meant.

```anti
//! name: ends
import anti.io;

export enum Dir { North, East, South, West }

export fn turn(d: Dir) -> Dir
{
	switch d {
		Dir.North => { return Dir.East; },
		Dir.East => { return Dir.South; },
		Dir.South => { return Dir.West; },
		Dir.West => { return Dir.North; },
	}
}

export fn first_zero(p: *int, n: int) -> int
{
	let xs = []int { ptr: p, len: n };
	let i = 0;
	while true do {
		if xs[i] == 0 {
			return i;
		}
		i += 1;
	}
}

fn checked(n: int) -> int may fail
{
	if n < 0 {
		fail "negative";
	}
	return n;
}

fn doubled(n: int) -> int
{
	let v = checked(n) catch {
		return -1;
	};
	return v * 2;
}

fn halve(n: int) -> int
{
	let h = checked(n) catch {
		yield 0;
	};
	return h / 2;
}

fn first_of(p: ?*int) -> int
{
	let v = p else {
		return -1;
	};
	return *v;
}

fn count_ok(items: []int) -> int
{
	let ok = 0;
	for x in items {
		checked(x) catch {
			continue;
		};
		ok += 1;
	}
	return ok;
}

fn stop(code: int) -> never
{
	io.println("stopping");
	io.exit(code);
}

fn main() -> int
{
	let zs = [3, 1, 0, -4];
	io.println(f"turn {turn(Dir.West) as int}, first_zero {first_zero(&zs[0], zs.len)}");
	io.println(f"doubled {doubled(4)} {doubled(-4)}, halve {halve(9)} {halve(-9)}");
	io.println(f"first_of {first_of(&zs[1])} {first_of(none)}, count_ok {count_ok(zs[0..4])}");
	stop(0);
}
```

```text output
turn 0, first_zero 2
doubled 8 -1, halve 4 0
first_of 1 -1, count_ok 3
stopping
```

- `turn` ends with a `switch` that has an arm for every value of `Dir`. `turn {turn(Dir.West) as int}` prints 0, the number of `Dir.North`.
- `first_zero` ends with a `while true` without a `break`. The only way out is the `return`.
- In `doubled` the handler returns -1 from the whole function. In `halve` the handler uses `yield 0`, so `h` becomes 0 and the function continues.
- In `count_ok` the handler skips the rest of the turn with `continue`. So only the three numbers that are not negative are counted.
- `main` ends with a call of `stop`. `stop` returns `never`, so `main` needs no `return`.

The compiler does not accept the following examples. In each one, a path can reach the end in some run of the program, or the compiler cannot see that this is impossible.

```anti refused
//! error: `sign` can reach its end without `return`
fn sign(x: int) -> int
{
	if x > 0 {
		return 1;
	}
	if x <= 0 {
		return 0;
	}
}
```

```anti refused
//! error: `name` can reach its end without `return`
fn name(n: int) -> int
{
	switch n {
		0 => { return 10; },
		1 => { return 11; },
	}
}
```

```anti refused
//! error: `spin` can reach its end without `return`
fn spin(n: int) -> int
{
	while n >= 0 do {
		if n == 5 {
			return n;
		}
		n += 1;
	}
}
```

```anti refused
//! error: `stop` returns `never` and can reach its end
import anti.c;

extern fn exit(status: c.int) -> never;

fn stop(n: int) -> never
{
	if n > 0 {
		exit(n as c.int);
	}
}
```

```anti refused
//! error: the handler of a value can reach its end without `yield`
fn checked(n: int) -> int may fail
{
	if n < 0 {
		fail "negative";
	}
	return n;
}

fn halve(n: int) -> int
{
	let h = checked(n) catch {
		let zero = 0;
	};
	return h / 2;
}
```

```anti refused
//! error: the `else` of `let` must leave the block
fn first_of(p: ?*int) -> int
{
	let v = p else {
		let missing = -1;
	};
	return *v;
}
```

```anti refused
//! error: `break` outside a loop
fn count() -> int may fail
{
	fail "no count";
}

fn total() -> int
{
	let t = count() catch { break; };
	return t;
}
```

```anti refused
//! error: the anonymous function can reach its end without `return`
fn apply(f: fn(int) -> int) -> int
{
	return f(1);
}

fn run() -> int
{
	return apply(fn(x) {
		if x > 0 {
			return x;
		}
	});
}
```

In `sign`, the two `if` statements cover every number, but the compiler does not work that out. In `total`, the `break` in the handler has no loop around it.

### How the compiler implements it

The check only decides which programs compile, so it takes no time when the program runs. After the check, the compiler knows that each path ends in one of three ways. It ends in a `ret`, in a call that never returns, or in a jump to other code.

Some blocks in the IR can never be reached. Examples are the code after a `while true` and the code after a `switch` whose arms all return. antic ends such a block with the instruction `unreachable`. The block needs no `return`, and it runs no deferred statement.

```ir excerpt=ends target=linux-x86_64 mode=dev
export fn ends.turn(%0: i32) -> i32 range 0, 4 {
...
b6:
    %5 = eq i8 %1, 3
    branch %5, b7, b8
b7:
    ret i32 0
b8:
    jump b9
b9:
    unreachable
}
```

This is the end of `turn`, and `%1` is the direction.

- `b6` is the check of the last arm. The number of `Dir.West` is 3.
- `b7` is the `return` of that arm. It returns 0, the number of `Dir.North`.
- `b8` would run for a value that has no arm. It jumps to `b9`, the code after the `switch`, which is `unreachable`.

A dev build writes no instruction for `b9`. It also writes no instruction that would stop the program there.

A release build uses `unreachable` as a fact. It assumes that the value of the `switch` is always one of the four.

```llvm excerpt=ends target=linux-x86_64 mode=release
define internal noundef range(i32 0, 4) i32 @turn(i32 noundef %p0)
b0:
  %0 = icmp ult i32 %p0, 3
  br i1 %0, label %switch.lookup, label %b6
...
b6:                                               ; preds = %b0
  %v16 = icmp eq i32 %p0, 3
  tail call void @llvm.assume(i1 %v16)
  br label %common.ret
```

For the first three directions the result is the number of the direction plus 1. The last comparison is no longer a branch. `llvm.assume` tells the optimizer that `%p0` is 3 on that path, and the function returns 0. The code for a value outside `Dir` is gone.

A call of a function that returns `never` also ends its block with `unreachable`. LLVM marks such a function with `noreturn` and `cold`. "never" in [chapter 5]({{% relref "05-functions#never-functions-that-do-not-return" %}}) shows both.

The assumption of the release build is right only if the value really is one of the enum. There are four ways to get a value of an enum:

- its name, as in `Dir.West`, which is always correct
- a conversion of a number, `n as Dir`
- a field of a union, where the same memory is used for more than one type
- a value from C

A dev build checks only the conversion with `as`. For a wrong number it stops the program with a message such as `value not declared by Dir: value 7`. A release build does not check it. If a `switch` receives a wrong value there, the program runs code that was made for another value. What happens then is not defined. The same is true for every other use of such a value, for example when you print it.

In the source of the compiler: `stmt_returns`, `stmt_leaves`, `switch_ends` and `loops_forever` in `src/antic/sema_stmt.c` look at the statements. In the same file, `sema_check_function` gives the errors for a function, and `check_let` checks the `else` of a `let`. `refuse_handler_end` in `src/antic/sema_call.c` checks a handler. `end_path` in `src/antic/lower_stmt.c` writes `unreachable`. `src/antic/llvm_emit_function.c` writes `noreturn cold` for a function that returns `never`.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| A path that the compiler knows is never taken | a block without instructions | nothing, and the comparison before it may disappear too |
| A call of a function that returns `never` | the call | the call, in a part of the code for paths that are rarely taken |
| Memory reserved on the heap | 0 | 0 |
| Calls into the runtime | 0 | 0 |
| Checks added by the compiler | none for this rule. `n as Dir` checks the number | none |

Only the check of `as` protects a `switch` against a wrong value of an enum. A dev build has this check, and a release build does not. No build checks a value from a union or from C.

You can end a path without a `return` in these ways:

- Use a `switch` on an enum without `else`. A release build can then leave out the check of the last arm. A `switch` with an `else` that returns also ends the path, but it keeps code for every other value.
- Use `while true` if you leave the loop only with a `return`. After a `while` with a condition you need a `return`. It costs nothing if the program can never get there.
- Call a function that returns `never` if the program must stop. Examples are `io.exit`, `Error.fatal`, or a function of your own that calls one of them.

### What to watch out for

If you know Java:

- The compiler looks only at the kind of statement, as in Java. After a loop such as `while n >= 0` you need a `return`, even if the loop never ends.
- A `switch` on an enum with an arm for every value ends the path. In Java the `switch` statement needs a `default` for that.

If you know C:

- A function with a result that can reach its end does not compile. So no path returns an undefined value.
- `if (x > 0) return 1; if (x <= 0) return 0;` is not accepted. Write the second check as an `else`.
- If a function ends the program, declare it with `-> never`. The compiler then knows that a path ends at every call of it.

If you know C++:

- `-> never` is part of the type of the function and not an attribute. If the body of such a function can reach its end, the compiler gives an error.
- A wrong value of an enum can come from `as`, from a union or from C. A dev build checks only the `as`. A release build assumes that a `switch` with an arm for every value never receives another one. In C++ you would tell the compiler this with `std::unreachable()` after the `switch`.
