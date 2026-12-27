---
title: "Tests"
description: "How to write tests in a tests block, run them with anti test, check what a program prints, and find memory mistakes."
summary: "How to write tests beside your code in a `tests` block, run them with `anti test` and read the report. How to test a function that makes or prints text, and how a test run finds memory mistakes. Also how antic builds the tests and what they cost."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 190
tags: [compilers, programming-languages]
keywords: [unit tests, test runner, expected output, memory checks]
---

A test is a small function that calls your code and compares the result with what you expect. You run all tests after each change. If a test fails, it tells you what your change has broken. Tests are a part of the Anti language, so you need no library and no separate project for them.

Each section starts with a part called "In short". It says what the feature is for, shows an example and gives the cost. Read these parts of all four sections first. The parts after them contain all the rules, how a test is built and what it costs.

| What you want to do | Section |
|---|---|
| write a test | [Writing tests](#writing-tests) |
| run the tests and read the report | [anti test](#anti-test) |
| test a function that prints or returns a text | [Expected output](#expected-output) |
| find memory that a test forgets to free, or uses after it is freed | [Memory checks in tests](#memory-checks-in-tests) |

Three facts are useful in the whole chapter:

- You write the tests of a module in the same file as its code, in a `tests` block.
- `anti test` compiles the module together with this block. It also writes a small program, called the runner, that calls every test. It then builds the runner and runs it.
- Every other build removes the block immediately after reading the source. So your program and your library files contain nothing of the tests.

## Writing tests

### In short

Write `tests { }` at the end of a file and put functions in it. Each of these functions is a test. A test calculates something and then calls `assert` with a condition that must be true. If it is not true, the test fails.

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

The function `vat` rounds to the nearest cent. The first test checks an amount that needs no rounding. The second one checks an amount where the tax is exactly half a cent above a whole cent. Both pass, so the report has two `ok` lines and a line with the totals.

Some advice for writing tests:

- Choose a name that says what must be true, because the report prints the name.
- Call the function first, store the result in a variable, and use `assert` on that variable. The variable `tax` is an example. The compiler gives a warning if you call a function inside `assert`.
- Test the special cases: nothing, one, the largest value, and a value that must be rounded.
- Test one fact in each function. When an `assert` fails, the other tests of that module no longer run.
- When you find a bug, first write a test that shows it. Then repair the code.

Cost: your program pays nothing for tests. Only the build of `anti test` contains the code of a `tests` block.

### Compared with Java, C and C++

In Java with JUnit, a test is in a class of its own, in a second source directory. JUnit finds the methods marked with `@Test` by reflection, so it looks for them while the program runs. Such a test can use the package-private members of the class it tests, but not the private ones.

C has no tests in the language. A test is a second program that links your code. It can call a `static` function only by including the source file.

In C++, a test framework registers each test with a macro before `main` runs. A test can use a private member only through a `friend` declaration.

### All the rules

`tests { }` is a block at module level, outside every function. A module can have at most one such block, and the block can contain only functions. The next example tests a class and a private function.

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

`anti test` prints everything that a test itself prints, such as `four coins` here. It prints one `ok` line for each test that passed, and one line with the totals at the end. All of this goes to the standard output. The exit status is 0 if no module failed, and 1 otherwise.

These are the rules for a `tests` block:

- Every `fn` in the block is a test. It has no parameters and returns nothing. The report prints the name of the function. The tests of a module run in the order in which you wrote them.
- If your tests need a helper function, write it outside the block as a private function of the module. `fill` is an example. A helper can have any parameters and return any type.
- A test can use everything that is private in its module. `sum_stops_at_n` reads the private field `count` and calls the private function `sum` of `Purse`. `largest` is private in the module, and a test calls it too. The private members of a class in another module are not accessible.
- A test uses `assert` to say what it expects. If the condition calls a function, the compiler gives the warning `assert-call`. So store the result in a variable first, as the tests do with `t`, `first_two` and `m`.
- A test can call another test, in the same way as any function of the module.

The compiler gives an error for each of the following programs. A module cannot have a second block:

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

The block can contain only functions. If a test needs a type, declare it outside the block at module level.

```anti refused
//! error: `tests` holds functions and nothing else
tests
{
	struct Point { x: int, y: int }
}
```

A test has no parameters and returns nothing:

```anti refused
//! error: a `tests` function takes no parameters and returns nothing
tests
{
	fn adds(n: int)
	{
	}
}
```

A test marked `may fail` gets the same message, because such a function returns an error:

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

To test a function that can fail, handle the error in the test. For example, write `let h = half(4) catch fatal;`. If `half` fails, this prints the error and ends the run.

Code outside the block cannot call a test. `anti test` accepts the module below, because there the test exists. Every other build gives an error, because the block is removed before the compiler checks the names.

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

You cannot write a block inside a function. `tests` is a keyword, so this is a syntax error: "expected an expression".

### How the compiler implements it

The compiler treats a test as an ordinary function of its module. It puts the test in the same object file as the code that it tests. An object file contains the machine code of one module.

The runner is a second program, and each module has its own. Its `main` calls the tests one after the other, in the order of the block. So all tests of a module run in one process, in its main thread, and use the same module variables. If a test changes a module variable, the tests after it see the changed value.

A run goes as follows:

- Before each test, the runner tells the runtime the name of the test. The runtime is the code that is linked into every Anti program. It stores the address of the name and its length. When the test returns, the runner prints the `ok` line.
- An `assert` is a comparison and a branch, a jump to one of two places in the code. If the condition is true, the test continues. If it is false, the test calls `anti_rt_assert_failed` with a text that the compiler has prepared. This prints `FAIL <name>` and the message of the assertion, and then calls `abort`, which ends the process.
- Because the process has ended, the later tests of the module do not run. `anti test` looks at the status of the process and counts the module as failed.

Only `anti test` builds the block. The parser is the part of the compiler that reads the source. It makes an ordinary function of each test and marks it as a part of the block. Without the option `--tests`, the compiler removes the marked functions before it checks the program. It also removes their `allow` clauses, which turn off warnings. So no later step sees a test. With `--tests` it keeps them and makes them public, because the runner is another module and must be able to call them.

`anti test` uses `--tests` each time it calls the compiler. The excerpt below is the test `largest_takes_the_second` of the module `purse`, in a dev build. It is LLVM IR, the form in which antic passes a program to LLVM, the software that makes the machine code.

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

- The function is called `purse.largest_takes_the_second`, which is the path of the module and the name of the test. `hidden` says that the other object files of the program can call the function.
- `%v0` is the result of the call of `largest`. `%v2` is the result of the comparison with 7.
- `br` is the branch. It goes to `b2` if the assertion is true, and to `b1` if it is false.
- `b1` calls `anti_rt_assert_failed` with the text of the assertion and its length, which is 63 bytes. That function never returns, and `unreachable` says so.
- `b2` returns, so the test has passed.

The runner is a file with Anti source code that `anti test` writes, one for each module. The file below is the runner of the module `com.example.change` from the next section. Its name is `anti/test/com_example_change.anti`, in the work directory.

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

The module path of a runner is `anti.test.<module>`, where each dot in the name of the module is written as `_`. So a runner never has the same path as a library module of yours. Paths that start with `anti.` are reserved for the libraries of the language. If you write a library with such a path, the compiler gives an error.

`anti_rt_test_running` stores the address and the length of the name in the runtime. A lock protects the two together. This is needed because a test can start worker threads, and a worker may still run when its test has returned. If it fails at the moment when the runner stores the next name, it must read that name. Without the lock it could read the address of one name and the length of another.

`anti_rt_trap` is the function that stops a program with a message. It takes the same lock to read the name. If there is a name, it prints `FAIL <name>` and then the message to the standard error, and calls `abort`. In a program that is not a runner there is no name, so it prints only the message. If the test returns, the runner calls `printf`, which prints `ok <name>`.

A dev run and a run with `--release` build the runner in different ways:

| | Dev run | Run with `--release` |
|---|---|---|
| The module that is tested | its library file and its object file | its library file |
| The modules that it imports | one object file for each library file, also for the modules that those import | read from their library files |
| The runner | one object file, linked with the object files above | one whole program, built from the runner and every module that it needs |
| Assertions and the checks of a dev build | on | off |

In the source of the compiler: `test_block` and `parser_parse` of `src/antic/parser.c`, `drop_test_blocks` of `src/antic/driver.c`, and `sema_check_test_fn` of `src/antic/sema_stmt.c`. `write_runner`, `compile_imports` and `test_run` of `src/anti/test.c` build a run. `anti_rt_test_running` is in `src/rt/assert.c`, and `anti_rt_assert_failed` in `src/rt/check.c`.

### What it costs

A build without `--tests` contains nothing of the block. You can check this with the module `purse`. Compile it once as it is, and once with its block removed. The results are the same, byte for byte. This is true for the assembly code of a dev build and of a release build, and for the library file.

A test build contains what you saw in the excerpt and in the runner:

| Part | What it takes |
|---|---|
| The code of a test | one function for each test, as for every function of the module |
| An `assert` in a dev run | one comparison, one branch and one text in the part of the program that contains constants. `anti_rt_assert_failed` is called only if the assertion fails |
| An `assert` in a run with `--release` | nothing. The condition is removed too |
| The runner, for each test | one call of `anti_rt_test_running`, one call of the test and one `printf` |
| The runtime | two words, together 16 bytes, for the name of the running test, and one lock that protects them |
| Memory on the heap for the runner | none of its own. `printf` belongs to the C library |
| Atomic operations and locks | the lock is taken and released once for each test, once after the last test, and once more for a failed assertion |
| Processes | one for each module that has a test |

The text of an assertion contains the condition or your own message, and the place in the source. In the excerpt it has 63 bytes and one more byte that marks its end.

The [next section](#anti-test) has its own part "What it costs". It describes the work that `anti test` itself does, and what it uses again from an earlier run.

There are four ways to check a program. They differ in when the check runs and what it can see:

| Way to check | When it runs | What it can check | What it costs in the program you deliver |
|---|---|---|---|
| A `tests` block | with `anti test`, in one process for each module | everything in its module, also what is private | nothing |
| A program with `main` and an expected output | when you run the program and compare its output, with the shell or a runner | what the program prints | nothing extra |
| `assert(c)` in the code | in every dev run of the program | the state at that place | nothing in a release build. A comparison and a branch in a dev build |
| `if !c { fail "..."; }` | in every run of every build | the state at that place | a comparison and a branch, and an error to handle |

How to choose:

- Use a `tests` block for a function that returns a result which a test can compare. It can also test private helper functions.
- Compare with an expected output to check what the program prints. This tests the build that you deliver.
- Use `assert` in your code for something that must always be true if the code is right. Every dev run checks it, and a release build pays nothing for it.
- Use `fail` for a condition that wrong input can break. An `assert` is not enough there, because a release build removes it.

### What to watch out for

If you know Java:

- You do not mark a test with an annotation, and no reflection is used. Every function in `tests` is a test. The runner calls each one by its name, in the order in which you wrote them.
- A failed assertion ends the process of its module. The later tests of that module do not run.
- `assert` prints the text of its condition, but not the values. `assert(n == 4)` reports `n == 4` and does not say what `n` was.
- A test can use every private member of its module. You do not need a second class in the same package for this.

If you know C:

- A test can call a private function of its module without including a source file, because the block is a part of the module.
- An assertion that calls a function gives a warning. The tests in this manual therefore store the result first. With `--release` the assertion is removed, as with `NDEBUG` in C.
- A test cannot get into your program by accident. Only a test build contains its code.
- With `-I`, you may import a module that you did not name on the command line. It is then read from the library file of an earlier run, and that file may be older than its source.

If you know C++:

- There are no fixture classes. If two tests need the same objects, write a private function that makes them, or use a module variable.
- You need no `friend` declaration to use a private member of a class in the same module.
- When an assertion fails, the program does not leave its functions one by one. So the `defer` statements and the `destruct` functions of the test do not run.

## anti test

### In short

`anti test` runs all tests of a project. It prints a line for each test that passed, and then the totals. If a test fails, it prints the name of the test, the condition that was false, and its line.

```text
ok com.example.shop.greets
ok com.example.vat.a_round_amount
FAIL com.example.vat.half_a_cent_goes_up
trap: assertion failed: tax == 11 at com/example/vat.anti:18:10
anti test: 3 tests in 2 modules, 1 module failed
```

This is the report for the function `vat` from the first section, with a mistake in it: `+ 49` instead of `+ 50`. The addresses that follow after the line with `trap` are left out here. The report tells you to look at line 18 of `vat.anti`. See what the test expects, and then correct the code or the test.

While you work on one file, you can test only that file, as in `anti test src/com/example/vat.anti`. Run all tests before you commit your work. The exit status is 0 if every module passed, so a script can check it.

Cost: one process for each module that has tests. If nothing has changed since the last run, nothing is compiled, and `anti test` only runs the tests.

### The command

In the directory of a project, `anti test` tests every module of the source directory that has a test. If you name files on the command line, it tests only those modules. It still checks every module of the project, so an error in another file stops the run.

```sh
anti test
anti test src/com/example/purse.anti
```

| Argument | What it means |
|---|---|
| `<file.anti>...` | the modules to test. Outside a project you must name a file, or the run ends with status 2 |
| `--release` | builds each runner as a whole program. The assertions, the checks of a dev build and the memory checks are off |
| `--no-memory-checks` | builds every module without the memory checks, which are normally on in a dev run |
| `--memory-checks` | turns the memory checks on, which is already the default in a dev run. You cannot combine it with `--release` |
| `-I <dir>` | a root directory of the source, for files outside a project. The module path of a file is its path below this root. With `-I src`, the file `src/com/example/purse.anti` is the module `com.example.purse` |
| `--work <dir>` | the directory for the files that the run makes, `build/tests` by default |
| `--runtime <dir>` | the directory with the runtime and the tools that Anti uses. You need this only if you build Anti itself |

A module may import another module of the project. In a project that always works, whether or not you name the other module on the command line. With `-I` it is different. The run then looks for library files only below the roots and in the work directory. So you must name every module that is needed. The work directory keeps the library files of earlier runs.

### A failed assertion

The module `src/com/example/change.anti` has three tests. The second one expects a wrong result: 7 divided by 2 is 3 for whole numbers, and not 4.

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

The run writes two lines to the standard output.

```text
ok com.example.change.ten_is_two_fives
anti test: 3 tests in 1 modules, 1 module failed
```

It writes three lines to the standard error. Between the second and the third line are the stack frames, which are left out here. A stack frame shows a function that was running, and where it was called.

```text
FAIL com.example.change.seven_is_three_twos
trap: assertion failed: n == 4 at com/example/change.anti:17:10
anti: ./build/macos-arm64/dev-memory-checks/obj/com/example/change.runner ended by signal 6
```

The first line gives the name of the test. The second line gives the condition and its place in the source. The file name is the path below the root of the source. The third line says that the runner was ended by `abort`, which is signal 6.

The third test did not run, because it is in the same module. The totals count the tests that the modules contain, which is three, and not the tests that ran.

If you test two modules, each one gets its own process. If one module fails, the tests of the other still run. The run below reports the failure in `change`, and all three tests of `purse`.

```sh
anti test src/com/example/change.anti src/com/example/purse.anti
```

```text
anti test: 6 tests in 2 modules, 1 module failed
```

### Other ways a test can fail

A module can also fail without a false `assert`. This happens when a check of the dev build finds a mistake, or when an error reaches `catch fatal`. The module `src/com/example/shelf.anti` shows both.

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

`fourth_of_three` reads the element with index 3 from an array of three elements. The dev run stops at the bounds check in `pick`, which finds that this index does not exist. The standard error gives the name of the test first, as for an assertion. The stack frames after the second line are left out again.

```text
FAIL com.example.shelf.fourth_of_three
trap: index out of bounds: index 3, length 3 at com/example/shelf.anti:5:15
anti: ./build/macos-arm64/dev-memory-checks/obj/com/example/shelf.runner ended by signal 6
```

Now suppose that the first test calls `half(3)`. The function then fails, and the error reaches `fatal`. The run prints the text of the error, `odd`. A dev run also prints the stack trace, with one line for each call and the name of its function. The runner ends with a status other than 0, so the module counts as failed.

| How the test ends | What a dev run writes to the standard error | Later tests of the module |
|---|---|---|
| It returns | nothing | run |
| An `assert` fails | `FAIL <module>.<test>`, then the message and the stack frames with their functions | do not run |
| A check of the dev build fails | the same | do not run |
| An error reaches `fatal` | the text of the error, then the stack frames with their functions | do not run |

### Runs with --release

`anti test --release` builds each runner as a whole program, without assertions and without the checks of a dev build. Both modules above now pass, although each of them has a test that fails in a dev run.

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

`seven_is_three_twos` passes because its assertion has been removed. `fourth_of_three` passes because its bounds check and its assertion have been removed. It now reads the memory behind its array.

So what is a run with `--release` good for? It shows that the optimized code of every test runs to its end. It does not check any assertion. An error that reaches `fatal` still makes the module fail.

### What it costs

The first table shows how often the LLVM tools run. `llc` makes an object file, `opt` optimizes a whole program, and `lld` links a program. The numbers are for a project on macos-arm64. It has two modules with tests, and together they use four modules of the standard library.

| Run | How often the LLVM tools run |
|---|---|
| The first run | `llc` once for each module, once for each module of the standard library and once for each runner, 8 times in total. `lld` once for each runner |
| A run without any change | never |
| After a changed comment at the end of a line | `llc` once, for the object file of that module |
| After a changed comment on a line of its own | the same as after a change of the code, because the lines below it move |
| After a change in the code of a module that no other module imports | `llc` for the module and for its runner. `lld` once |
| After a change in the code of a module that the other one imports | `llc` for both modules and both runners. `lld` twice |
| The first run with `--release` | `opt` and `lld` once for each runner, each time for a whole program |

| Part | What it takes |
|---|---|
| Processes | one runner for each module with tests, one after the other. The tests run every time you call `anti test`, even if nothing changed |
| Files | the library files, object files and runners are in the directory `obj/` of the build. For a dev run that is `build/<target>/dev-memory-checks/obj/`. The source files of the runners are in `build/tests` |
| Shared with `anti run` | the object files of the standard library, and of the modules that the run does not test. A module that is tested has its own object file, because that one contains its tests |
| Files outside a project | everything is compiled again on each run, into the work directory |

`anti run` shows that your program works for the one input that you type. `anti test` checks every case that you have written down, each time you change something. A run with `--release` checks no assertion. Use it in addition to a dev run, and never instead of one.

In the source of the compiler: `test_command` of `src/anti/main.c` reads the command line, and `test_run` of `src/anti/test.c` controls the run. `unit_read` of `src/anti/units.c` finds the module path of each file with `modpath_of_source` of `src/antic/modpath.c`.

## Expected output

### In short

You compare a text with `==`, in the same way as a number. But a function that prints its text does not return it, so a test cannot compare it. Split such a function in two: one function makes the text, and another one prints it. Then test the first one.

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

`line` makes the text of one line on a receipt, and `print_line` prints it. In the format, `:<8` fills the name with spaces to eight characters. `:>4` puts the euros at the right side of a space of four characters, and `:02` writes the cents with two digits. The test compares the complete text, including the spaces.

If the order of the printed lines matters, compare the output of the whole program with a file. Do the same if you want to test the program that you deliver.

Cost: to compare two texts, the program calls a function that compares their bytes. The text that `text.format` makes is one block on the heap, which the test deletes.

### Texts and programs

`anti test` itself does not compare any output. A test says what it expects with `assert`, and it can do that for a text as for any other value. `==` between two `str` values compares their bytes.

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

To test a function that prints, run the program and compare its output. `anti run` writes only the output of your program to the standard output, and nothing of its own. So you can save it in a file and compare that with a file that contains the expected output.

```sh
anti run > out.txt
cmp out.txt expected.txt
```

## Memory checks in tests

### In short

A test also finds memory mistakes, and you do not have to write any code for that. `anti test` finds a block of memory on the heap that was:

- never freed
- used after it was freed
- freed twice
- read past its end

If a test gives the right answer but forgets to free memory, its module fails.

The report gives the function and the line of the `alloc` that made the block. Read the report from the top, and look for the first line that is in your own code. You usually repair the mistake by writing `defer delete(x);` directly after the line that made the block. That line can be in the test or in the code that it tests.

Leave the memory checks on. If a test is slow, you can use `--no-memory-checks` to find out whether the checks are the reason.

Cost: before every load, store and copy through a pointer, the program calls a check. `alloc` and `delete` use the allocator of AddressSanitizer, a tool that finds memory mistakes. This is only so in the test build. The program that you deliver has none of it. [Chapter 12]({{% relref "12-memory#--memory-checks" %}}) has the numbers.

### Memory that is never freed

`anti test` compiles every module of the run with the memory checks of [chapter 12]({{% relref "12-memory" %}}). It also adds the line numbers that the option `-g` gives. Each runner then reports a block that is used after it is freed, a block that is freed twice, and an access outside a block. When the runner ends, it also reports the blocks that were never freed.

The module `src/com/example/squares.anti` forgets to free one block. The function `squares` returns memory on the heap, and the first test does not delete it.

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

Both tests get the right answer, so the run prints two `ok` lines. The totals still say that one module failed. With `--no-memory-checks`, both tests pass and the run ends with status 0.

```sh
anti test src/com/example/squares.anti
```

```text
ok com.example.squares.last_square_is_nine
ok com.example.squares.first_square_is_zero
anti test: 2 tests in 1 modules, 1 module failed
```

The standard error contains the report about the lost memory. The addresses in it differ from run to run. The stack frames of the allocator, the runtime and the operating system are left out here.

```text
==75990==ERROR: LeakSanitizer: detected memory leaks

Direct leak of 32 byte(s) in 1 object(s) allocated from:
    #2 0x000102bb0f04 in com.example.squares.squares squares.anti:5
    #3 0x000102bb1068 in com.example.squares.last_square_is_nine squares.anti:16
    #4 0x000102bb0930 in com_example_squares.main com_example_squares.anti:11

SUMMARY: AddressSanitizer: 32 byte(s) leaked in 1 allocation(s).
```

The lost block has 32 bytes, which is four numbers of 8 bytes. The lines that start with `#` are the stack frames at the moment when the block was made:

- Frame 2 is the line in `squares` with the `alloc`.
- Frame 3 is the test `last_square_is_nine`, at the line where it calls `squares`. So this is the test that must delete the block.
- Frame 4 is the runner.

This report comes when the runner ends, after all tests of the module. That is why it has no line with `FAIL`.

### What the memory checks do in a test run

- If a test uses a block after it is freed, or frees it twice, the runner stops at that place. The report contains the stack frames of the access, of the `delete` and of the `alloc`. The later tests of the module do not run.
- The check for memory that was never freed runs once for each runner. So it reports the lost blocks of all tests of a module together.
- `anti test --release` runs the optimized code without the memory checks.
- A dev run has its bounds checks and assertions as well as the memory checks.
- The memory checks have limits. antic does not accept them for windows-arm64, so a run there needs `--no-memory-checks`. The runtime for Windows does not report memory that was never freed. [Chapter 12]({{% relref "12-memory" %}}) says what the checks cost.

In the source of the compiler: `base_options` of `src/anti/test.c` sets the option and `-g` each time it calls the compiler. `run_unit` runs the program through `memreport_run` of `src/anti/memreport.c`. The code that adds the checks to a program is in `src/antic/memcheck.c`.
