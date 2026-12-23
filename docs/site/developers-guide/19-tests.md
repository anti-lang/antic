---
title: "Tests"
description: "tests blocks, anti test, expected output and memory checks in tests."
summary: "The `tests` block of a module with how antic builds them and what they cost, `anti test`, how a test states the expected output, and the memory checks in tests."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 190
tags: [compilers, programming-languages]
keywords: [unit tests, test runner, expected output, memory checks]
---

A test is a small function that calls your code and compares the result with what you expect. You run all tests after each change, and the first one that disagrees tells you what the change broke. Anti has tests in the language, so you need no library and no second project for them.

Each section opens with "In short": what it is for, an example and its cost. Read those four parts first. The parts after them hold every rule, how a test is built and what it costs.

| You want to | Section |
|---|---|
| write a test | [tests blocks](#tests-blocks) |
| run the tests and read the report | [anti test](#anti-test) |
| test a function that prints or gives a text | [Expected output](#expected-output) |
| find memory that a test loses or uses after its end | [Memory checks in tests](#memory-checks-in-tests) |

Three facts hold in the whole chapter. A module holds its tests beside its code, in a `tests` block. `anti test` compiles a module with the block, writes a runner that calls every test, links it and runs it. Every other build drops the block after parsing, so a program and a library file hold nothing of it.

## tests blocks

### In short

Write `tests { }` at the end of a file and put functions in it. Each one is a test. It computes something and states with `assert` what must be true.

```anti tested
//! name: vat
/// The tax on `cents`, rounded to the nearest cent.
pub fn vat(cents: int, percent: int) -> int
{
	return (cents * percent + 50) / 100;
}

tests
{
	fn a_round_amount()
	{
		let tax = vat(1000, 21);
		assert(tax == 210);
	}

	fn half_a_cent_goes_up()
	{
		let tax = vat(50, 21);
		assert(tax == 11);
	}
}
```

```text output
ok vat.a_round_amount
ok vat.half_a_cent_goes_up
anti test: 2 tests in 1 modules, 0 modules failed
```

The name of a test says what holds, since the report prints it. Call the function first and assert on the result, as `tax` shows. The compiler warns about a call inside `assert`.

Test the edges: nothing, one, the largest value, the case that must round. Test one fact per function, because a failed `assert` ends the run of its module. When you find a bug, write the test that shows it before you repair the code.

Cost: none in the program. No byte of a `tests` block is in any build but that of `anti test`.

### What you know

JUnit keeps a test in a class of its own, in a second source tree, and finds the methods marked `@Test` by reflection. Such a test reaches the package-private members of the class under test and none of its private ones. C has no test form in the language. A test is a second program that links the code, and it reaches a `static` function only by including the source file. The frameworks of C++ register each test from a macro before `main` runs, and a test reaches a private member through a `friend` declaration.

### The feature

`tests { }` is a block at module level. A module has at most one, and it holds functions and nothing else.

```anti tested
//! name: purse
import anti.io;

pub class Purse
{
	coins: [8]int = [0; 8],
	count: int = 0,

	pub fn add(self, coin: int)
	{
		self.coins[self.count] = coin;
		self.count += 1;
	}

	pub fn total(self) -> int
	{
		return self.sum(self.count);
	}

	fn sum(self, n: int) -> int
	{
		let t = 0;
		for i in 0..n {
			t += self.coins[i];
		}
		return t;
	}
}

fn largest(a: int, b: int) -> int
{
	if a > b {
		return a;
	}
	return b;
}

fn fill(p: *Purse, n: int)
{
	for i in 0..n {
		p.add(i + 1);
	}
}

tests
{
	fn total_adds_every_coin()
	{
		io.println("four coins");
		let p = Purse { };
		fill(&p, 4);
		let t = p.total();
		assert(t == 10);
	}

	fn sum_stops_at_n()
	{
		let p = Purse { };
		fill(&p, 4);
		assert(p.count == 4);
		let first_two = p.sum(2);
		assert(first_two == 3);
	}

	fn largest_takes_the_second()
	{
		let m = largest(2, 7);
		assert(m == 7, "largest gives the larger one");
	}
}
```

```text output
four coins
ok purse.total_adds_every_coin
ok purse.sum_stops_at_n
ok purse.largest_takes_the_second
anti test: 3 tests in 1 modules, 0 modules failed
```

`anti test` prints what a test prints, one `ok` line per test and one line of totals. All of it goes to the standard output. The exit status is 0 when no module failed and 1 otherwise.

The rules of the block follow.

- Every `fn` of `tests` is a test. It takes no parameters and returns nothing, and its name is the name the report prints. The tests of a module run in the order the block writes them.
- A helper of the tests is a private function of the module, as `fill` is. It takes any parameters and returns any type.
- The block sees every private item of its module. `sum_stops_at_n` reads the private field `count` and calls the private function `sum` of `Purse`. `largest` is private to the module, and its test calls it. A class of another module keeps its private members to itself.
- A test states what it expects with `assert`. A condition that calls a function is the warning `assert-call`, so a test binds the result to a local first, as `t`, `first_two` and `m` above.
- A test calls another test as it calls any function of the module.

The compiler refuses a second block.

```anti refused
//! error: a module has at most one `tests` block
tests
{
	fn first()
	{
	}
}

tests
{
	fn second()
	{
	}
}
```

A block holds functions alone. A type that a test needs stands at module level.

```anti refused
//! error: `tests` holds functions and nothing else
tests
{
	struct Point { x: int, y: int }
}
```

A test takes no parameter and returns nothing. The same message refuses a test marked `may fail`, since such a function returns an error.

```anti refused
//! error: a `tests` function takes no parameters and returns nothing
tests
{
	fn adds(n: int)
	{
	}
}
```

```anti refused
//! error: a `tests` function takes no parameters and returns nothing
fn half(n: int) -> int may fail
{
	if n % 2 != 0 {
		fail "odd";
	}
	return n / 2;
}

tests
{
	fn halves() may fail
	{
		let h = try half(4);
		assert(h == 2);
	}
}
```

A test of a failing function takes a handler. `let h = half(4) catch fatal;` ends the run with the error when `half` fails.

Code outside the block cannot call into it. The test build accepts the module below, and every other build refuses it, since the test is gone before the checker runs.

```anti refused
//! error: unknown name `first`
tests
{
	fn first()
	{
	}
}

fn again()
{
	first();
}
```

A block inside a function is a syntax error, "expected an expression", since `tests` is a keyword.

### How antic builds it

A test is an ordinary function of its module, and it lands in the object of the module beside the code it tests. The runner is a second program, one per module. Its `main` calls the tests one after the other in the order of the block. The tests of a module therefore share one process, its main thread and its globals. A test that changes a module-level variable leaves the change for the tests after it.

- Before each test the runner stores the address and the length of the test's name in two words of the runtime. After the test returns it prints the `ok` line.
- An `assert` is a compare and a branch. The passing path goes on. The failing path calls `anti_rt_assert_failed` with the text the compiler built, which prints `FAIL <name>` and the trap and calls `abort`.
- The process ends at that `abort`, so the later tests of the module do not run. `anti test` reads the status of the process and counts the module as failed.

The block reaches no build other than `anti test`. The parser turns each of its functions into an ordinary function of the module and marks it as one of the block. Without `--tests` the driver removes those functions before the checker runs, with their `allow` clauses, so no later pass sees a test. With `--tests` it keeps them and makes each one public, so that the runner, a module of its own, calls them by name.

`anti test` passes `--tests` on every compile of a run. The dev module of the block `purse` holds the test below.

```llvm excerpt=purse target=linux-x86_64 mode=dev option=tests
define hidden void @purse.largest_takes_the_second() #0 {
b0:
...
  %v0 = call i64 (i64, i64) @purse.largest(i64 2, i64 7)
...
  %v2 = icmp eq i64 %v1, 7
...
  br i1 %v5, label %b2, label %b1
...
b1:
...
  call void (ptr, i64) @anti_rt_assert_failed(ptr %v6, i64 63)
  unreachable
...
b2:
  ret void
```

- The test is `purse.largest_takes_the_second`, its module path and its name. `hidden` is the visibility of a function of a dev module that other objects of the program call.
- `%v0` is the call of `largest`, and `%v2` compares its result with 7.
- The branch goes to `b2` when the assertion holds and to `b1` when it fails.
- `b1` passes the text of the assertion and its length, 63 bytes, to `anti_rt_assert_failed`. That function never returns.

The runner is Anti source that `anti test` writes, one file per module. The runner of the module `com.example.change` of the next section follows. It is `anti/test/com_example_change.anti` under the work directory.

```text
//! The runner `anti test` wrote for one module.
import anti.c;
import com.example.change as tested;

extern fn printf(format: ?*byte, ...) -> c.int;
extern fn anti_rt_test_running(name: ?*byte, length: int);

fn main() -> int
{
	anti_rt_test_running("com.example.change.ten_is_two_fives".ptr, 35);
	tested.ten_is_two_fives();
	printf("ok %.*s\n".ptr, 35 as c.int, "com.example.change.ten_is_two_fives".ptr);
	anti_rt_test_running("com.example.change.seven_is_three_twos".ptr, 38);
	tested.seven_is_three_twos();
	printf("ok %.*s\n".ptr, 38 as c.int, "com.example.change.seven_is_three_twos".ptr);
	anti_rt_test_running("com.example.change.nine_is_three_threes".ptr, 39);
	tested.nine_is_three_threes();
	printf("ok %.*s\n".ptr, 39 as c.int, "com.example.change.nine_is_three_threes".ptr);
	anti_rt_test_running(none, 0);
	return 0;
}
```

The module path of a runner is `anti.test.<module>`, with each dot of the module written as `_`. The compiler refuses a library of a program under the root `anti.`, so the two never clash.

`anti_rt_test_running` stores the address and the length of the name in two words of the runtime, under a lock of the runtime that guards the pair. A worker of the test that fails while the runner names the next test then reads one name whole. `anti_rt_trap` takes the same lock to read the pair. With a name set it prints `FAIL <name>` and then the trap to the standard error, and calls `abort`. Without one, in a program that is no runner, it prints the trap alone. A test that returns reaches the `printf` that prints `ok <name>`.

The mode decides how the runner is built.

| | Dev run | Run with `--release` |
|---|---|---|
| The module under test | its library file and its object | its library file |
| The modules it imports | one object per library file, the imports of the imports included | read from their library files |
| The runner | one object, linked with the objects above | one whole program of the runner and every module it reaches |
| Assertions and dev checks | on | off |

Where it lives: `test_block` and `parser_parse` of `src/antic/parser.c`, `drop_test_blocks` of `src/antic/driver.c`, and `sema_check_test_fn` of `src/antic/sema_stmt.c`. `write_runner`, `compile_imports` and `test_run` of `src/anti/test.c` build a run. `anti_rt_test_running` is in `src/rt/assert.c`, and `anti_rt_assert_failed` in `src/rt/check.c`.

### What it costs

A build without `--tests` pays nothing for the block. Compiled once as written and once without its block, the module `purse` gives the same bytes. That holds for the assembly of both modes and for the library file.

A test build holds what the excerpt and the runner show.

| Cost | Count |
|---|---|
| Code of a test | one function per test, as for any function of the module |
| An `assert` of a dev run | one compare, one branch and one text in the read-only data. The call of `anti_rt_assert_failed` runs on the failing path alone |
| An `assert` of a run with `--release` | nothing. The condition is removed with it |
| The runner, per test | one call of `anti_rt_test_running`, one call of the test and one `printf` |
| The runtime | two words, 16 bytes, for the name of the running test, and one lock of the runtime that guards them |
| Heap allocations of the runner | none of its own. `printf` belongs to the C library |
| Atomic operations and locks | one take and one release of that lock per test, and one more pair in a failed assertion |
| Processes | one per module that has a test |

The text of an assertion holds the condition or the message and the place. The one of the excerpt is 63 bytes and a terminator.

The work of `anti test` itself, and what it takes from an earlier run, stands under "What it costs" of the [next section](#anti-test).

The forms that check a program differ in where the check runs and what it reaches.

| Form | Runs in | Reaches | Costs the program that ships |
|---|---|---|---|
| A `tests` block | `anti test`, one process per module | every private item of its module | nothing |
| A program with `main` and an expected output | a run of the program, compared by the shell or a runner | what the program prints | nothing beyond the program |
| `assert(c)` in the code | every dev run of the program | the state at that place | nothing in release, a compare and a branch in dev |
| `if !c { fail "..."; }` | every run, in every build | the state at that place | a compare and a branch, and an error to handle |

A `tests` block is the form for a function whose result a test computes and compares. Private helpers are in its reach. A run against an expected output is the form for what the program prints, and it tests the build that ships. An `assert` states a fact of the code that every dev run of the program checks, at no cost in release. A condition that the input can break is a `fail`, since a release build drops the assertion.

### Pitfalls

For a Java programmer:

- No annotation marks a test and no reflection finds one. Every function of `tests` is a test, and the runner calls each by its name in the order written.
- A failed assertion ends the process of its module. The later tests of that module do not run.
- `assert` prints the text of its condition and not the two values. `assert(n == 4)` reports `n == 4`, without what `n` held.
- A test reaches every private member of its module without a second class in the same package.

For a C programmer:

- A test calls a function that is private to its module without including a source file, since the block is part of the module.
- An assertion with a call in its condition is a warning, and the page of a test binds the result first. Under `--release` the assertion is gone, as under `NDEBUG`.
- No test is linked into a program by accident. A build that is not a test build holds none of the code.
- With `-I`, an import that the command line does not name is found in the library file of an earlier run. That file may be older than its source.

For a C++ programmer:

- No fixture class exists. Two tests share state through a private function that makes it, or through a module-level variable.
- No `friend` declaration is needed for a private member of a class of the same module.
- Nothing unwinds when an assertion fails. A `defer` and a `destruct` of the test do not run.

## anti test

### In short

`anti test` runs every test of a project. It prints a line for each test that passed, then the totals. When a test fails it prints the name, the condition and the line.

```text
ok com.example.shop.greets
ok com.example.vat.a_round_amount
FAIL com.example.vat.half_a_cent_goes_up
trap: assertion failed: tax == 11 at com/example/vat.anti:18:10
anti test: 3 tests in 2 modules, 1 module failed
```

The run above is of the function `vat` with `+ 49` in place of `+ 50`. The addresses that stand after the trap are left out here. Go to line 18 of the file, see what the test expects, and correct the code or the test.

Name one file, as in `anti test src/com/example/vat.anti`, while you work on it. Run all of them before you commit. The exit status is 0 when every module passed, so a script can test it.

Cost: one process per module with tests. A run after no change compiles nothing and only runs the tests.

### The command

In the directory of a project, `anti test` tests every module of the source directory that declares a test. With files on the command line it tests those modules alone. It still checks every module of the project, so an error in another file ends the run.

```sh
anti test
anti test src/com/example/purse.anti
```

| Argument | Meaning |
|---|---|
| `<file.anti>...` | the modules of the run. Outside a project a run without a file ends with status 2 |
| `--release` | builds each runner as a whole program with the assertions, the dev checks and the memory checks off |
| `--no-memory-checks` | builds every module without the memory checks, which a dev run has |
| `--memory-checks` | names the default of a dev run. With `--release` it is refused |
| `-I <dir>` | a root, for files outside a project. The module path of a file is its path under the root, so `src/com/example/purse.anti` under `-I src` is `com.example.purse` |
| `--work <dir>` | the directory of the files of the run, `build/tests` by default |
| `--runtime <dir>` | the runtime archive, for a build of Anti itself |

A module that imports another module of the project finds it, whether the command line names it or not. With `-I` the run looks for a library file under the roots and the work directory alone, so it names every module it needs. The work directory keeps the library files of earlier runs.

### A failed assertion

The module `src/com/example/change.anti` holds three tests, and the second one states a wrong result.

```anti
fn coins(amount: int, coin: int) -> int
{
	return amount / coin;
}

tests
{
	fn ten_is_two_fives()
	{
		let n = coins(10, 5);
		assert(n == 2);
	}

	fn seven_is_three_twos()
	{
		let n = coins(7, 2);
		assert(n == 4);
	}

	fn nine_is_three_threes()
	{
		let n = coins(9, 3);
		assert(n == 3);
	}
}
```

```sh
anti test src/com/example/change.anti
```

The standard output of the run holds two lines.

```text
ok com.example.change.ten_is_two_fives
anti test: 3 tests in 1 modules, 1 module failed
```

The standard error holds three lines, and the raw frames of the stack stand between the second and the third.

```text
FAIL com.example.change.seven_is_three_twos
trap: assertion failed: n == 4 at com/example/change.anti:17:10
anti: ./build/macos-arm64/dev-memory-checks/obj/com/example/change.runner ended by signal 6
```

The first line names the test and the second the condition and its place. The file is the path under the root. The third line reports the `abort` of the runner. The third test did not run. The totals count the tests the modules declare, three here, and not the tests that ran.

A run of two modules starts one process per module, so the failure of one module leaves the tests of the other running. The run below reports the failure of `change` and all three tests of `purse`.

```sh
anti test src/com/example/change.anti src/com/example/purse.anti
```

```text
anti test: 6 tests in 2 modules, 1 module failed
```

### Other ends of a test

A trap of a dev check and an error that reaches `fatal` end a module as a failed assertion does. The module `src/com/example/shelf.anti` shows both.

```anti
import anti.lang;

fn pick(items: []int, i: int) -> int
{
	return items[i];
}

fn half(n: int) -> int may fail
{
	if n % 2 != 0 {
		fail "odd";
	}
	return n / 2;
}

tests
{
	fn half_of_four()
	{
		let h = half(4) catch fatal;
		assert(h == 2);
	}

	fn fourth_of_three()
	{
		let a: [3]int = [1, 2, 3];
		let v = pick(a[0..3], 3);
		assert(v == 0);
	}
}
```

The dev run stops at the bounds check of `pick`. The standard error names the test first, as for an assertion. The frames stand after the trap again.

```text
FAIL com.example.shelf.fourth_of_three
trap: index out of bounds: index 3, length 3 at com/example/shelf.anti:5:15
anti: ./build/macos-arm64/dev-memory-checks/obj/com/example/shelf.runner ended by signal 6
```

With `half(3)` in the first test, the error reaches `fatal`. The run prints the text of the error, `odd`. A dev run adds the raw frames of the stack trace, which `anti symbols resolve` of [chapter 18]({{% relref "18-the-tool" %}}) reads. The runner exits with a status other than 0, and the module counts as failed.

| End of a test | Standard error of a dev run | Later tests of the module |
|---|---|---|
| It returns | nothing | run |
| A failed `assert` | `FAIL <module>.<test>`, then the trap and the raw frames | do not run |
| A trap of a dev check | the same | do not run |
| An error that reaches `fatal` | the text of the error, then the raw frames | do not run |

### Runs with --release

`anti test --release` builds each runner as a whole program and drops the assertions and the dev checks. Both modules above pass.

```sh
anti test --release src/com/example/change.anti src/com/example/shelf.anti
```

```text
ok com.example.change.ten_is_two_fives
ok com.example.change.seven_is_three_twos
ok com.example.change.nine_is_three_threes
ok com.example.shelf.half_of_four
ok com.example.shelf.fourth_of_three
anti test: 5 tests in 2 modules, 0 modules failed
```

`seven_is_three_twos` passes because its assertion is removed. `fourth_of_three` reads the word after its array, since the bounds check is removed as well. A release run therefore shows that the optimized code of every test runs to its end, and it checks no assertion. An error that reaches `fatal` still fails the module.

### What it costs

The counts are for a project of two modules on macos-arm64, each with tests. Both reach four modules of the standard library.

| Run | Runs of the LLVM tools |
|---|---|
| The first run | `llc` once per module, once per module of the standard library and once per runner, 8 in all. `lld` once per runner |
| A run after no change | none |
| After a comment at the end of a line | `llc` once, for the object of that module |
| After a comment on a line of its own | the same runs as after a change of the code, since the lines behind it move |
| After a change of the code of a module that no other imports | `llc` for the module and its runner. `lld` once |
| After a change of the code of a module that the other imports | `llc` for both modules and both runners. `lld` twice |
| The first run with `--release` | `opt` and `lld` once per runner, each over a whole program |

| Cost | Count |
|---|---|
| Processes | one runner per module with tests, one after the other. The tests run in every call of `anti test`, changed or not |
| Files | the library files, objects and runners stand in `obj/` of the build. That is `build/<target>/dev-memory-checks/obj/` for a dev run. The sources of the runners stand in `build/tests` |
| Shared with `anti run` | the objects of the standard library, and of a module that the run does not test. A module under test has an object of its own, since that one holds its tests |
| Files outside a project | everything is compiled again on each run, into the work directory |

`anti run` shows that a program works for one input that you type. `anti test` shows it for every case you wrote down, on each change. A run with `--release` checks no assertion, so it adds to a dev run and never replaces it.

Where it lives: `test_command` of `src/anti/main.c` reads the command line, and `test_run` of `src/anti/test.c` drives the run. `unit_read` of `src/anti/units.c` gives each file its module path through `modpath_of_source` of `src/antic/modpath.c`.

## Expected output

### In short

Compare a text with `==`, as you compare a number. A function that prints gives its text to nobody, so split it. Let one function make the text and another print it, and test the first.

```anti tested
//! name: receipt
import anti.io;
import anti.text;

fn line(name: str, cents: int) -> str
{
	return text.format(f"{name:<8}{cents / 100:>4}.{cents % 100:02}");
}

pub fn print_line(name: str, cents: int)
{
	let made = line(name, cents);
	defer delete(made);
	io.println(made);
}

tests
{
	fn cents_have_two_digits()
	{
		let made = line("tea", 305);
		defer delete(made);
		assert(made == "tea        3.05");
	}
}
```

```text output
ok receipt.cents_have_two_digits
anti test: 1 tests in 1 modules, 0 modules failed
```

`:<8` fills the name up to eight places, `:>4` sets the euros to the right, and `:02` writes two digits. The test counts the blanks as well.

Compare the output of the whole program with a file when the order of the lines matters. Do the same to test the build that you deliver.

Cost: a comparison of two texts is a call that compares their bytes. The text that `text.format` makes is one heap block, which the test deletes.

### Texts and programs

`anti test` compares no output. A test states an expected value with `assert`, and a text is a value. `==` on two `str` compares their bytes.

```anti tested
//! name: labels
fn label(total: int) -> str
{
	if total > 10 {
		return "full";
	}
	return "light";
}

tests
{
	fn label_of_ten_is_light()
	{
		let same = label(10) == "light";
		assert(same);
	}
}
```

```text output
ok labels.label_of_ten_is_light
anti test: 1 tests in 1 modules, 0 modules failed
```

The test of a function that prints is a run of the program. `anti run` writes the standard output of the program and nothing else to its own standard output, so a shell compares it with a file.

```sh
anti run > out.txt
cmp out.txt expected.txt
```

## Memory checks in tests

### In short

A test also finds memory mistakes, without a line of code for it. `anti test` reports a heap block that was lost, used after its end, freed twice or read past its end. A test that gives the right answer and loses memory fails its module.

A report names the function and the line of the `alloc`. Read it from the top, and look for the first line that is yours. The usual repair is a `defer delete(x);` right after the line that made the block, in the test or in the code.

Leave the checks on. Turn them off with `--no-memory-checks` to see whether a slow test is slow because of them.

Cost: a call before every load and store through a pointer, and the allocator of AddressSanitizer behind `alloc` and `delete`, in the test build alone. [Chapter 12]({{% relref "12-memory#--memory-checks" %}}) has the counts. The program that you deliver has none of it.

### A lost block

`anti test` compiles every module of the run with the memory checks of [chapter 12]({{% relref "12-memory" %}}) and with the lines of `-g`. Each runner then reports a use after free, a double free, an access outside a heap block and, at its exit, the blocks it lost. The module `src/com/example/squares.anti` loses one block.

```anti
import anti.io;

fn squares(n: int) -> []int
{
	let p = alloc [n]int;
	for i in 0..n {
		p[i] = i * i;
	}
	return p;
}

tests
{
	fn last_square_is_nine()
	{
		let p = squares(4);
		let v = p[3];
		assert(v == 9);
	}

	fn first_square_is_zero()
	{
		let p = squares(4);
		let v = p[0];
		delete(p);
		assert(v == 0);
	}
}
```

The run prints both `ok` lines, and the totals name one failed module. With `--no-memory-checks` both tests pass and the run exits with 0.

```sh
anti test src/com/example/squares.anti
```

```text
ok com.example.squares.last_square_is_nine
ok com.example.squares.first_square_is_zero
anti test: 2 tests in 1 modules, 1 module failed
```

The standard error holds the report of the leak checker. The addresses differ from run to run, and the page leaves out the frames of the allocator, the runtime and the system.

```text
==75990==ERROR: LeakSanitizer: detected memory leaks

Direct leak of 32 byte(s) in 1 object(s) allocated from:
    #2 0x000102bb0f04 in com.example.squares.squares squares.anti:5
    #3 0x000102bb1068 in com.example.squares.last_square_is_nine squares.anti:16
    #4 0x000102bb0930 in com_example_squares.main com_example_squares.anti:11

SUMMARY: AddressSanitizer: 32 byte(s) leaked in 1 allocation(s).
```

The report comes at the exit of the runner, after every test of the module. It carries no `FAIL` line. The frames name the test: frame 3 is `last_square_is_nine` at the line of its call of `squares`, and frame 2 is the `alloc`. Frame 4 is the runner.

### Rules of a checked run

The facts of a checked run follow.

- A use after free and a double free end the runner at the access. The report holds the frames of the access, of the `delete` and of the `alloc`. The later tests of the module do not run.
- The leak check runs once per runner, so it reports the leaks of all tests of a module together.
- `anti test --release` runs the optimized code without the memory checks.
- A dev run keeps its bounds checks and its assertions beside the memory checks.
- The limits of the checks hold: antic refuses them for windows-arm64, where a run needs `--no-memory-checks`, and the Windows runtime reports no leaks. [Chapter 12]({{% relref "12-memory" %}}) gives their cost.

Where it lives: `base_options` of `src/anti/test.c` sets the option and `-g` for every compile, and `run_unit` runs the program through `memreport_run` of `src/anti/memreport.c`. The instrumentation is in `src/antic/memcheck.c`.
