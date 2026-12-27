---
title: "A program from start to end"
description: "One useful command line program in several modules, from the idea to the release build, with the mistakes that are made along the way."
summary: "A program that adds up a bank statement for each month and category. You write it in nine stages: a first version, tests, types, files, the command line, a refactoring, a memory leak, a slow part and the release build. Every stage shows the output of the program and the mistakes that were made."
date: 2026-12-26T12:00:00+01:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 290
tags: [compilers, programming-languages]
keywords: ["anti", "project", "command line", "tests", "refactoring", "leak", "profiling", "release"]
---

When you read a finished program, you do not see how it was written. It can look as if somebody wrote six files from top to bottom without a mistake. In practice nobody works like that. This chapter builds one program in the way it really happens. The first version does too little and has mistakes. You then find the mistakes and improve the program step by step.

It is best to read this chapter at your computer and to type the program yourself. The chapter shows every line of it, in the order in which you need it. The line before each block of code tells you what to do:

- "This is `file`:" means that the whole file follows. Create the file, or replace everything in it.
- "In `file`, `name` becomes:" means that a new version of one function or class follows. Replace the old version, together with the comment above it.
- "In `file`, the imports become:" means that the new imports follow. Replace all the old ones.
- A block with `$` shows a command that you type, and what it prints. Where you see `...`, some lines of the output are left out.

| Stage | What it shows |
|---|---|
| [The idea](#the-idea) | what the program must do, written down before any code |
| [A first version that works](#a-first-version-that-works) | one file that prints one number, and two problems in it |
| [Amounts of money, starting with the tests](#amounts-of-money-starting-with-the-tests) | a mistake that a test finds |
| [Entries, and a memory mistake](#entries-and-a-memory-mistake) | which object owns the text of a file |
| [Rules and the report](#rules-and-the-report) | the first version that does the whole job |
| [The command line, and what users do wrong](#the-command-line-and-what-users-do-wrong) | options, error messages, and a mistake that the compiler finds |
| [A refactoring](#a-refactoring) | the same code in two places moves into one module |
| [Looking for a leak](#looking-for-a-leak) | what the memory checks report |
| [Looking at speed](#looking-at-speed) | how to measure a program, and why a guess can be wrong |
| [The release build](#the-release-build) | the program that you give to others |

## The idea

A bank lets you download a statement, which is a list of all the money that went into and out of an account. It does not tell you what you spend your money on. The program in this chapter does, and its name is `spend`. It calculates totals for each month and for each category, such as food.

You start with a project. A project is a directory that contains everything `anti` needs to build the program:

```text
$ anti new com.example.spend
anti: spend holds the project com.example.spend
$ cd spend
```

Before you write code, write down what the program reads and what it must print. Each line of the statement has a date, the name of the other party (the payee) and an amount. This is `november.txt`:

```text
# Account 1234
2026-11-02;Green Grocer;-42.50
2026-11-03;City Power;-88.00
2026-11-05;Mill & Sons, salary;2400.00
2026-11-09;Green Grocer;-31.10
2026-11-14;Kiosk 21;-0.50
2026-11-20;Bakery Oven;-7.80
2026-12-01;City Power;-88.00
2026-12-02;Green Grocer;-12.25
```

The bank does not know that a grocer sells food. The user therefore writes a second file with rules. On the left is a part of a name, and on the right is the category. This is `rules.txt`:

```text
# part of the name = category
Grocer = food
Bakery = food
Power = home
salary = income
```

Put both files in the project directory, next to `anti.toml`. The report must show each month with its categories and a total.

You must also decide what happens to a payee that has no rule. In this program the category is then `other`. The program also prints the name of the payee, so that the user can add a rule. It takes ten minutes to answer such questions on paper, before you start to program.

## A first version that works

The first version should be the smallest program that does something real with real input. Here it is enough to read the statement and to add up the amounts. The program reads the statement from the standard input, so it does not need a command line yet. This is `src/com/example/spend.anti`:

```anti not-built
//! Adds up a bank statement.

import anti.io;
import anti.text;

fn main() -> int
{
	let data = io.read_all() catch fatal;
	defer delete(data);
	let all = text.from_bytes(data) catch fatal;
	let lines = text.split(all, "\n");
	defer delete(lines);
	let sum = 0.0;
	for line in lines {
		if line.len == 0 || text.starts_with(line, "#") {
			continue;
		}
		let parts = text.split(line, ";");
		defer delete(parts);
		let amount = text.parse_float(parts[2]) catch fatal;
		sum += amount;
	}
	io.println(f"total {sum}");
	return 0;
}
```

```text
$ anti run < november.txt
total 2129.85
```

The program reads all the input as bytes, changes them into a text and splits the text into lines. It skips empty lines and lines that start with `#`. It splits every other line at each `;`, and adds the third part to `sum`.

The number is correct. You now know that the project builds, that the program can read the file, and that the file has the form you expected. From now on you only change a program that already works.

Next you try to make it fail, with two more files. In the first one, a part of the line is missing. This is `short.txt`:

```text
2026-11-02;Kiosk
```

The second one contains two small amounts. This is `coins.txt`:

```text
2026-11-02;Kiosk;-0.10
2026-11-03;Kiosk;-0.20
```

```text
$ anti run < short.txt
trap: index out of bounds: index 2, length 2 at com/example/spend.anti:20:39
...
$ anti run < coins.txt
total -0.30000000000000004
```

With `short.txt` the program stops, because `parts[2]` does not exist. A user can cause this error, so the program should print a better message. You will solve that later.

The second result is a bigger problem, because the program prints a wrong number without any warning. The type `f64` stores a number as a sum of fractions such as 1/2, 1/4 and 1/8. The number 0.10 cannot be written exactly in that way, in Anti or in any other language. For money, use an `int` and count in cents.

## Amounts of money, starting with the tests

You put the code for amounts in its own module, with two functions. `parse_cents` reads an amount and `write_cents` writes one. The module does not need any other part of the program, so you can test it first.

A lot can go wrong when you read a text such as `-42.50`. For that reason you write the tests before the function, while you only think about the result you expect. The tests are in the block `tests` at the end of the file. First make the directory `src/com/example/spend`. This is `src/com/example/spend/money.anti`:

```anti not-built
//! Amounts of money in whole cents.

import anti.text;

/// The cents that `typed` spells, such as `-42.50`, which may fail.
pub fn parse_cents(typed: str) -> int may fail
{
	if re"^-?\d{1,12}\.\d\d\z".find(typed) == none {
		fail f"`{typed}` is no amount, write it with two decimals, as in 12.50";
	}
	let point = typed.len - 3;
	let whole = try text.parse_int(typed[0..point]);
	let part = try text.parse_int(typed[point + 1..typed.len]);
	return whole * 100 + part;
}

/// Write `cents` to the end of `out`, as in `-42.50`.
pub fn write_cents(out: *text.Builder, cents: int)
{
	let size = cents;
	if size < 0 {
		out.add("-");
		size = -size;
	}
	out.add(f"{size / 100}.{size % 100:02}");
}

/// Whether `parse_cents` refuses `typed`.
fn refuses(typed: str) -> bool
{
	parse_cents(typed) catch e { return true; };
	return false;
}

tests
{
	fn reads_amounts()
	{
		let salary = parse_cents("2400.00") catch fatal;
		assert(salary == 240000);
		let food = parse_cents("-42.50") catch fatal;
		assert(food == -4250);
	}

	fn keeps_the_sign_of_less_than_one()
	{
		let coins = parse_cents("-0.50") catch fatal;
		assert(coins == -50);
	}

	fn refuses_other_texts()
	{
		for typed in ["", "12", "12.5", "x.50", "1.x0", ".50", "1.500"] {
			let refused = refuses(typed);
			assert(refused);
		}
	}

	fn writes_two_decimals()
	{
		let out = text.Builder { };
		write_cents(&out, -5);
		let written = out.text();
		assert(written == "-0.05");
	}
}
```

- The text after `re` is a pattern, which describes the texts that are allowed. Here that is an optional minus, 1 to 12 digits, a point and 2 digits. The `^` stands for the start of the text and the `\z` for its end, so nothing else may be in the text. [Chapter 3]({{% relref "03-values#pattern-literals" %}}) explains patterns.
- `parse_cents` refuses every other text with one message, so the lines after the check know what the text looks like. No account has an amount of more than twelve digits. A hundred times such a number still fits in an `int`.
- A test must not fail with an error. In a test, you therefore write `catch fatal` after a call that can fail. If there is an error, it stops the tests and prints the message.
- Each result is first stored with `let`, and `assert` then checks the variable. A release build leaves out every `assert`, including the calls that are written in it. The compiler therefore gives a warning if you call a function inside an `assert`.
- `refuses` returns `true` if `parse_cents` fails, so that a test can check it. The function is outside the block `tests`, because that block may only contain tests.

```text
$ anti test src/com/example/spend/money.anti
FAIL com.example.spend.money.reads_amounts
trap: assertion failed: food == -4250 at com/example/spend/money.anti:42:10
...
```

The test found a mistake. For `-42.50`, `whole` is -42 and `part` is 50. The function calculates -4200 + 50, which is -4150. The cents must have the same sign as the whole number. In `src/com/example/spend/money.anti`, `parse_cents` becomes:

```anti not-built
/// The cents that `typed` spells, such as `-42.50`, which may fail.
pub fn parse_cents(typed: str) -> int may fail
{
	if re"^-?\d{1,12}\.\d\d\z".find(typed) == none {
		fail f"`{typed}` is no amount, write it with two decimals, as in 12.50";
	}
	let point = typed.len - 3;
	let whole = try text.parse_int(typed[0..point]);
	let part = try text.parse_int(typed[point + 1..typed.len]);
	if whole < 0 {
		part = -part;
	}
	return whole * 100 + part;
}
```

```text
$ anti test src/com/example/spend/money.anti
ok com.example.spend.money.reads_amounts
FAIL com.example.spend.money.keeps_the_sign_of_less_than_one
trap: assertion failed: coins == -50 at com/example/spend/money.anti:51:10
...
```

The first test now passes, but the second one finds another mistake. In `-0.50` the text before the point is `-0`, and as a number that is 0. Because 0 is not less than 0, the function does not change the sign of `part`. The program would count 50 cents that you spent as 50 cents that you received. In a list with hundreds of lines nobody would notice this, so the test is worth the work.

The function must look for the minus in the text, and not at the number. In `src/com/example/spend/money.anti`, `parse_cents` becomes:

```anti not-built
/// The cents that `typed` spells, such as `-42.50`, which may fail.
pub fn parse_cents(typed: str) -> int may fail
{
	if re"^-?\d{1,12}\.\d\d\z".find(typed) == none {
		fail f"`{typed}` is no amount, write it with two decimals, as in 12.50";
	}
	let point = typed.len - 3;
	let whole = try text.parse_int(typed[0..point]);
	let part = try text.parse_int(typed[point + 1..typed.len]);
	if text.starts_with(typed, "-") {
		part = -part;
	}
	return whole * 100 + part;
}
```

```text
$ anti test src/com/example/spend/money.anti
ok com.example.spend.money.reads_amounts
ok com.example.spend.money.keeps_the_sign_of_less_than_one
ok com.example.spend.money.refuses_other_texts
ok com.example.spend.money.writes_two_decimals
anti test: 4 tests in 1 modules, 0 modules failed
```

All four tests pass.

## Entries, and a memory mistake

Next, each line of the statement becomes a struct `Entry`. The report needs the month and never the day, so an entry only contains the month. The function `parse_entry` reads one line and can fail. This solves the problem with the line that is too short. The function `load` reads the whole file. This is `src/com/example/spend/statement.anti`:

```anti not-built
//! The statement of a bank account.

import anti.collection.{List};
import anti.fs;
import anti.text;
import com.example.spend.money;

/// One line of a statement.
pub struct Entry
{
	/// Year and month, such as `2026-11`.
	month: str,
	payee: str,
	cents: int,
}

/// The entry that `line` describes, which may fail. Its texts are views of
/// `line`.
fn parse_entry(line: str) -> Entry may fail
{
	let parts = text.split(line, ";");
	defer delete(parts);
	if parts.len != 3 {
		fail f"expected `date;payee;amount`, found `{line}`";
	}
	if re"^\d{4}-(0[1-9]|1[0-2])-(0[1-9]|[12]\d|3[01])\z".find(parts[0]) == none {
		fail f"`{parts[0]}` is no date, write it as in 2026-11-02";
	}
	let cents = try money.parse_cents(parts[2]);
	return Entry { month: parts[0][0..7], payee: parts[1], cents: cents };
}

/// Add the entries of the file `path` to `entries`, which may fail.
pub fn load(path: str, entries: *List<Entry>) may fail
{
	let data = try fs.read_file(path);
	defer delete(data);
	let all = try text.from_bytes(data);
	let lines = text.split(all, "\n");
	defer delete(lines);
	for i, line in lines {
		if line.len == 0 || text.starts_with(line, "#") {
			continue;
		}
		let entry = parse_entry(line) catch e {
			fail f"{path}, line {i + 1}: {e.message}";
		};
		entries.push(entry);
	}
}

/// Whether `parse_entry` refuses `line`.
fn refuses(line: str) -> bool
{
	parse_entry(line) catch e { return true; };
	return false;
}

tests
{
	fn reads_an_entry()
	{
		let entry = parse_entry("2026-11-02;Green Grocer;-42.50") catch fatal;
		assert(entry.month == "2026-11");
		assert(entry.payee == "Green Grocer");
		assert(entry.cents == -4250);
	}

	fn refuses_bad_lines()
	{
		for line in ["2026-11-02;Kiosk", "2.11.2026;Kiosk;-1.00", "2026-13-02;Kiosk;-1.00"] {
			let refused = refuses(line);
			assert(refused);
		}
	}
}
```

The main program prints the entries that were loaded. This is `src/com/example/spend.anti`:

```anti not-built
//! Prints the entries of a bank statement.

import anti.collection.{List};
import anti.io;
import com.example.spend.statement;

fn main() -> int
{
	let entries = List<statement.Entry> { };
	statement.load("november.txt", &entries) catch fatal;
	for entry in entries {
		io.println(f"{entry.month} {entry.payee}");
	}
	return 0;
}
```

The program compiles, and the tests of the new module pass. But when you run it, it stops:

```text
$ anti test src/com/example/spend/statement.anti
ok com.example.spend.statement.reads_an_entry
ok com.example.spend.statement.refuses_bad_lines
anti test: 2 tests in 1 modules, 0 modules failed
$ anti run
...
==25823==ERROR: AddressSanitizer: heap-use-after-free on address 0x62100000010f
...
    #6 0x000102cecb74 in com.example.spend.main com/example/spend.anti:12
...
freed by thread T0 here:
...
    #1 0x000102cf3bf0 in com.example.spend.statement.load com/example/spend/statement.anti:37
...
previously allocated by thread T0 here:
...
    #3 0x000102cf397c in com.example.spend.statement.load com/example/spend/statement.anti:36
...
```

This is a report of the memory checks. The words `heap-use-after-free` say that the program used memory after it was freed. The heap is the memory that a program reserves while it runs, for example for the bytes of a file. Read the report from top to bottom and look for lines that name one of your own files:

- Line 12 of `spend.anti` reads the memory that was freed.
- Line 37 of `statement.anti` freed it. That line is `defer delete(data);`.
- Line 36 of `statement.anti` reserved it. That line reads the file.

The cause is that `parse_entry` does not copy any text. The field `payee` of an entry only contains an address inside the bytes of the file, and a length. This is called a view. When `load` returns, the `defer` frees the bytes of the file. After that, the texts of all entries refer to memory that is no longer theirs.

```text
data:  2026-11-02;Green Grocer;-42.50 ...
       ^          ^
       month      payee          both point into data
```

You can solve this in two ways. Each entry can have its own copies of its texts, but then the program reserves memory for every text. Or you can keep the bytes of the file as long as the entries. The second way costs less. It also fits the program well, because the entries and the bytes of the file belong together. So you write a class that contains both. In `src/com/example/spend/statement.anti`, `load` becomes:

```anti not-built
/// A statement and the bytes of its file, which hold the texts of the entries.
pub class Statement
{
	pub entries: List<Entry>,
	path: str,
	own data: []byte,

	/// Read the statement `path`, which may fail.
	pub fn construct(self, keep path: str) may fail
	{
		self.path = path;
		self.data = try fs.read_file(path);
		let all = text.from_bytes(self.data) catch e { fail f"{path}: {e.message}"; };
		let lines = text.split(all, "\n");
		defer delete(lines);
		for i, line in lines {
			if line.len == 0 || text.starts_with(line, "#") {
				continue;
			}
			let entry = parse_entry(line) catch e {
				fail f"{path}, line {i + 1}: {e.message}";
			};
			self.entries.push(entry);
		}
	}
}
```

The main program now makes an object of that class. This is `src/com/example/spend.anti`:

```anti not-built
//! Prints the entries of a bank statement.

import anti.io;
import com.example.spend.statement.{Statement};

fn main() -> int
{
	let statement = Statement("november.txt") catch fatal;
	for entry in statement.entries {
		io.println(f"{entry.month} {entry.payee}");
	}
	return 0;
}
```

```text
$ anti run
2026-11 Green Grocer
2026-11 City Power
2026-11 Mill & Sons, salary
2026-11 Green Grocer
2026-11 Kiosk 21
2026-11 Bakery Oven
2026-12 City Power
2026-12 Green Grocer
```

As long as you have a `Statement`, the texts of its entries are valid. The field `own data` keeps the bytes until the object is destroyed.

The compiler did not find this mistake. The memory checks found it the first time the program ran. These checks are part of every `anti run` and `anti test`, so run your program early and often. [Chapter 25]({{% relref "25-memory-model" %}}) explains views and owners in full.

## Rules and the report

A rule contains a part of a name and a category. If more than one rule fits a payee, the program uses the first one. The function `first_match` finds that rule. It needs only a slice of rules and a text, so you can test it without a file.

The class `Rules` reads its file in the same way as `Statement`. That code was copied from there, and you will improve it later in this chapter. This is `src/com/example/spend/rules.anti`:

```anti not-built
//! The rules that give a payee its category.

import anti.collection.{List};
import anti.fs;
import anti.text;

/// A payee whose name holds `part` belongs to `category`.
struct Rule
{
	part: str,
	category: str,
}

/// The rule that `line` describes, which may fail. Its texts are views of
/// `line`.
fn parse_rule(line: str) -> Rule may fail
{
	let at = text.find(line, "=") else {
		fail f"expected `part of a name = category`, found `{line}`";
	};
	let rule = Rule { part: text.trim(line[0..at]), category: text.trim(line[at + 1..line.len]) };
	if rule.part.len == 0 || rule.category.len == 0 {
		fail f"expected `part of a name = category`, found `{line}`";
	}
	return rule;
}

/// The category of the first rule that fits `payee`, or `none`.
fn first_match(rules: []Rule, payee: str) -> ?str
{
	for rule in rules {
		if text.find(payee, rule.part) != none {
			return rule.category;
		}
	}
	return none;
}

/// The rules of a file, in its order.
pub class Rules
{
	rules: List<Rule>,
	own data: []byte,

	/// Read the rules in `path`, which may fail.
	pub fn construct(self, path: str) may fail
	{
		self.data = try fs.read_file(path);
		let all = text.from_bytes(self.data) catch e { fail f"{path}: {e.message}"; };
		let lines = text.split(all, "\n");
		defer delete(lines);
		for i, line in lines {
			if line.len == 0 || text.starts_with(line, "#") {
				continue;
			}
			let rule = parse_rule(line) catch e {
				fail f"{path}, line {i + 1}: {e.message}";
			};
			self.rules.push(rule);
		}
	}

	/// The category of `payee`, or `none` when no rule fits.
	pub fn category_of(self, payee: str) -> ?str
	{
		return first_match(self.rules.items(), payee);
	}
}

tests
{
	fn the_first_rule_that_fits_wins()
	{
		let table = [
			Rule { part: "Grocer", category: "food" },
			Rule { part: "Green", category: "garden" },
		];
		let rules = table[0..table.len];
		let both = first_match(rules, "Green Grocer") ?? "none";
		assert(both == "food");
		let missing = first_match(rules, "Kiosk 21");
		assert(missing == none);
	}
}
```

The report calculates a total for each month and category. It keeps the totals in a map. The key of the map is a struct with the month and the category. To print the totals in order, the report uses the pattern [Sort and group]({{% relref "28-patterns#sort-and-group" %}}) from chapter 28. This is `src/com/example/spend/report.anti`:

```anti not-built
//! The totals per month and category.

import anti.collection.{List, Map};
import anti.text;
import com.example.spend.money;

/// The month and the category that one sum belongs to.
struct Group
{
	month: str,
	category: str,
}

/// One line of the report.
struct Row
{
	month: str,
	category: str,
	cents: int,
}

/// Sums per month and category. It borrows every text it is given.
pub class Report
{
	sums: Map<Group, int>,

	/// Add `cents` to the sum of `category` in `month`.
	pub fn add(self, keep month: str, keep category: str, cents: int)
	{
		let group = Group { month: month, category: category };
		self.sums.set(group, (self.sums.get(group) ?? 0) + cents);
	}

	/// The number of sums.
	pub fn len(self) -> int { return self.sums.len(); }

	/// Write the sums, by month and then by category, with a total per month.
	pub fn write(self, out: *text.Builder)
	{
		let rows = List<Row> { };
		for (group, cents) in self.sums {
			rows.push(Row { month: group.month, category: group.category, cents: cents });
		}
		collection.sort_by(rows.items(), fn(a, b) {
			if a.month != b.month {
				return a.month < b.month;
			}
			return a.category < b.category;
		});
		let first = 0;
		while first < rows.len() do {
			let month = rows[first].month;
			out.add(f"{month}\n");
			let total = 0;
			while first < rows.len() && rows[first].month == month do {
				write_line(out, rows[first].category, rows[first].cents);
				total += rows[first].cents;
				first += 1;
			}
			write_line(out, "total", total);
		}
	}
}

/// Write one line of the report, with the amount to the right.
fn write_line(out: *text.Builder, name: str, cents: int)
{
	let amount = text.Builder { };
	money.write_cents(&amount, cents);
	out.add(f"  {name:<12}{amount.text():>10}\n");
}

tests
{
	fn sums_per_month_and_category()
	{
		let report = Report { };
		report.add("2026-12", "food", -100);
		report.add("2026-11", "home", -8800);
		report.add("2026-11", "food", -4250);
		report.add("2026-11", "food", -50);
		let out = text.Builder { };
		report.write(&out);
		let written = out.text();
		assert(written == "2026-11\n  food            -43.00\n  home            -88.00\n  total          -131.00\n2026-12\n  food             -1.00\n  total            -1.00\n");
	}
}
```

The function `write` does not print anything. It writes into a `text.Builder`, which is a text that grows. The test can therefore compare the whole report with the text it expects, and the main program prints it.

The main program can now use all these parts together. This is `src/com/example/spend.anti`:

```anti not-built
//! Adds up a bank statement per month and category.

import anti.collection.{Set};
import anti.io;
import anti.text;
import com.example.spend.report.{Report};
import com.example.spend.rules.{Rules};
import com.example.spend.statement.{Statement};

/// Add the entries of `statement` to `report`. The payees without a rule go
/// into `unknown`.
fn add_all(report: *Report, statement: *Statement, rules: *Rules, unknown: *Set<str>)
{
	for entry in statement.entries {
		let category = rules.category_of(entry.payee);
		if category == none {
			unknown.add(entry.payee);
		}
		report.add(entry.month, category ?? "other", entry.cents);
	}
}

fn main() -> int
{
	let rules = Rules("rules.txt") catch fatal;
	let statement = Statement("november.txt") catch fatal;
	let report = Report { };
	let unknown = Set<str> { };
	add_all(&report, &statement, &rules, &unknown);
	let out = text.Builder { };
	report.write(&out);
	io.print(out.text());
	for payee in unknown {
		io.println(f"no rule for `{payee}`");
	}
	return 0;
}
```

```text
$ anti run
2026-11
  food            -81.40
  home            -88.00
  income         2400.00
  other            -0.50
  total          2230.10
2026-12
  food            -12.25
  home            -88.00
  total          -100.25
no rule for `Kiosk 21`
```

This is the report that you planned at the start. `Kiosk 21` has no rule, so its amount is in the category `other`, and the last line names it. If you use git, this is a good moment for a commit.

## The command line, and what users do wrong

The names of the two files are still written in the source code. They belong on the command line, where the user can choose them. The module `anti.args` reads the options of a command line. It also makes the help text from the options that you declare.

You move most of the code from `main` to a new function `run`, which may fail. `main` only prints the error, if there is one, and returns the exit status. That is the number that tells the shell whether a program succeeded, and 0 means success.

There is also a new option `--month`, with which the user chooses one month. The function `add_all` therefore gets a fifth parameter. This is `src/com/example/spend.anti`:

```anti not-built
//! Adds up a bank statement per month and category.

import anti.args;
import anti.collection.{Set};
import anti.io;
import anti.text;
import com.example.spend.report.{Report};
import com.example.spend.rules.{Rules};
import com.example.spend.statement.{Statement};

/// Add the entries of `month` to `report`, or all of them when it is empty. The
/// payees without a rule go into `unknown`.
fn add_all(report: *Report, statement: *Statement, rules: *Rules, unknown: *Set<str>, month: str)
{
	for entry in statement.entries {
		if month.len != 0 && entry.month != month {
			continue;
		}
		let category = rules.category_of(entry.payee);
		if category == none {
			unknown.add(entry.payee);
		}
		report.add(entry.month, category ?? "other", entry.cents);
	}
}

/// Do what the command line asks, which may fail.
fn run(argv: []str) may fail
{
	let options = args.Parser("spend <statement>", "Adds up a bank statement per month and category.");
	options.value("rules", b"r"[0], "the file with the rules", "rules.txt");
	options.value("month", b"m"[0], "this month alone, such as 2026-11", "");
	try options.parse(argv);
	if options.given("help") {
		options.help(io.out());
		return;
	}
	let path = options.at(0) else { fail "expected the file of a statement, see `spend --help`"; };
	if options.len() > 1 {
		fail "expected one statement, see `spend --help`";
	}
	let month = options.text_of("month") ?? "";
	if month.len != 0 && re"^\d{4}-(0[1-9]|1[0-2])\z".find(month) == none {
		fail f"`--month` takes a year and a month, as in 2026-11, found `{month}`";
	}

	let rules = try Rules(options.text_of("rules") ?? "");
	let statement = try Statement(path);
	let report = Report { };
	let unknown = Set<str> { };
	add_all(&report, &statement, &rules, &unknown, month);
	if report.len() == 0 {
		fail f"`{path}` has no entry to report";
	}
	let out = text.Builder { };
	report.write(&out);
	io.print(out.text());
	for payee in unknown {
		io.println(f"no rule for `{payee}`");
	}
}

fn main(args: []str) -> int
{
	run(args) catch e {
		io.eprintln(f"spend: {e.message}");
		return 1;
	};
	return 0;
}
```

`options.value` declares an option. You pass its name, its short form of one letter, its help text and the value to use if the user does not give the option. `text_of` returns the value of an option. Its result is a `?str`, because you could ask for a name that you never declared. For that case, `??` gives an empty text.

Now run the program. Everything after `--` is passed to your program and not to `anti`. The code looks correct, but the compiler refuses it:

```text
$ anti run -- november.txt
./src/com/example/spend.anti:48:32: error: `path` may hold `&options`, which a call was given, and the local `options` ends at line 61, `text.copy` gives a text of its own [escaping-local]
```

The object `options` contains the texts of the command line, and `at(0)` returns a view of one of them. The text `path` may therefore refer to memory of `options`. The compiler says that `Statement(path)` could store this text and still have it after `options` is destroyed.

Why would a statement store its path? Look at the class again. It has a field `path: str`, and its `construct` is declared with `keep path`, which says that the text is stored. The field was meant for error messages. But all error messages are made inside `construct`, which has the parameter `path` anyway. Nothing ever reads the field.

The compiler suggests `text.copy`. That would work, but there is a better solution here. When the compiler says that something does not exist long enough, first ask whether you need to store it at all. In this case you do not, so you remove the field and the `keep`. In `src/com/example/spend/statement.anti`, `Statement` becomes:

```anti not-built
/// A statement and the bytes of its file, which hold the texts of the entries.
pub class Statement
{
	pub entries: List<Entry>,
	own data: []byte,

	/// Read the statement `path`, which may fail.
	pub fn construct(self, path: str) may fail
	{
		self.data = try fs.read_file(path);
		let all = text.from_bytes(self.data) catch e { fail f"{path}: {e.message}"; };
		let lines = text.split(all, "\n");
		defer delete(lines);
		for i, line in lines {
			if line.len == 0 || text.starts_with(line, "#") {
				continue;
			}
			let entry = parse_entry(line) catch e {
				fail f"{path}, line {i + 1}: {e.message}";
			};
			self.entries.push(entry);
		}
	}
}
```

Next, use the program as a user who makes mistakes:

```text
$ anti run -- --month 2026-12 november.txt
2026-12
  food            -12.25
  home            -88.00
  total          -100.25
$ anti run --
spend: expected the file of a statement, see `spend --help`
$ anti run -- nofile.txt
spend: nofile.txt: No such file or directory
$ anti run -- --moth 3 november.txt
spend: unknown option: --moth
$ anti run -- short.txt
spend: short.txt, line 1: expected `date;payee;amount`, found `2026-11-02;Kiosk`
$ anti run -- --month november november.txt
spend: `--month` takes a year and a month, as in 2026-11, found `november`
$ anti run -- --month 2026-10 november.txt
spend: `november.txt` has no entry to report
```

Each message says what the program found or what the user must do. Every run that fails ends with the exit status 1.

The checks for the last two messages were missing when this program was first written. Without them, both runs print nothing and end with the status 0. A user would think that no money was spent. If your program has nothing to print, let it say so.

If the statement contains a wrong line, the program stops, although it could also skip that line. This is a choice. A report about money that silently leaves something out is worse than no report. In another program, skipping the line may be the better choice.

## A refactoring

The program now does what it must do, and the tests pass. This is a good time to improve the structure of the code. Changing the structure without changing what the program does is called refactoring.

The classes `Statement` and `Rules` contain the same steps. Both read a file, check that it is valid UTF-8, split it into lines, skip some of the lines and count them. UTF-8 is the form in which Anti stores text. If you add a third kind of file, you would have to copy this code again.

What the two have in common is a text file in which some lines are useful, and each of these lines has a number. You can make a type for that. This is `src/com/example/spend/lines.anti`:

```anti not-built
//! The lines of a text file that hold something.

import anti.collection.{List};
import anti.fs;
import anti.text;

/// A line without the spaces around it, and its number from 1.
pub struct Line
{
	number: int,
	words: str,
}

/// A file in memory. Its lines are views of that memory and end with it.
pub class TextFile
{
	pub lines: List<Line>,
	own data: []byte,

	/// Read the file `path`, which may fail. Empty lines and lines that start
	/// with `#` are left out.
	pub fn construct(self, path: str) may fail
	{
		self.data = try fs.read_file(path);
		let all = text.from_bytes(self.data) catch e { fail f"{path}: {e.message}"; };
		let parts = text.split(all, "\n");
		for i, part in parts {
			let words = text.trim(part);
			if words.len != 0 && !text.starts_with(words, "#") {
				self.lines.push(Line { number: i + 1, words: words });
			}
		}
	}
}
```

The class `TextFile` owns the bytes of the file, and its lines are views of these bytes. This is the solution for the memory mistake from before, but now you only need it in one place. The two other classes keep only the code that is different for each of them. In `src/com/example/spend/statement.anti`, the imports become:

```anti not-built
import anti.collection.{List};
import anti.text;
import com.example.spend.lines;
import com.example.spend.money;
```

In `src/com/example/spend/statement.anti`, `Statement` becomes:

```anti not-built
/// A statement and the file it came from, which holds its texts.
pub class Statement
{
	pub entries: List<Entry>,
	own file: *lines.TextFile,

	/// Read the statement `path`, which may fail.
	pub fn construct(self, path: str) may fail
	{
		self.file = try alloc lines.TextFile(path);
		for line in self.file.lines {
			let entry = parse_entry(line.words) catch e {
				fail f"{path}, line {line.number}: {e.message}";
			};
			self.entries.push(entry);
		}
	}
}
```

The field `file` is a pointer to an object that was made with `alloc`. A `TextFile` is an object of a class, and you cannot assign such an object to a field with `=`. In `src/com/example/spend/rules.anti`, the imports become:

```anti not-built
import anti.collection.{List};
import anti.text;
import com.example.spend.lines;
```

In `src/com/example/spend/rules.anti`, `Rules` becomes:

```anti not-built
/// The rules of a file, in its order.
pub class Rules
{
	rules: List<Rule>,
	own file: *lines.TextFile,

	/// Read the rules in `path`, which may fail.
	pub fn construct(self, path: str) may fail
	{
		self.file = try alloc lines.TextFile(path);
		for line in self.file.lines {
			let rule = parse_rule(line.words) catch e {
				fail f"{path}, line {line.number}: {e.message}";
			};
			self.rules.push(rule);
		}
	}

	/// The category of `payee`, or `none` when no rule fits.
	pub fn category_of(self, payee: str) -> ?str
	{
		return first_match(self.rules.items(), payee);
	}
}
```

One thing in the behaviour did change, on purpose. The function `trim` removes the spaces around a line. It also removes the character `\r`, which files from Windows have at the end of each line. The old program refused such a statement. Everything else must work as before. Without tests you could not be sure of that. With tests you need one command to check it:

```text
$ anti test
ok com.example.spend.money.reads_amounts
ok com.example.spend.money.keeps_the_sign_of_less_than_one
ok com.example.spend.money.refuses_other_texts
ok com.example.spend.money.writes_two_decimals
ok com.example.spend.report.sums_per_month_and_category
ok com.example.spend.rules.the_first_rule_that_fits_wins
ok com.example.spend.statement.reads_an_entry
ok com.example.spend.statement.refuses_bad_lines
anti test: 8 tests in 4 modules, 0 modules failed
```

## Looking for a leak

All tests pass, but the refactoring added a new mistake. When you run the program, it prints the correct report and also this:

```text
$ anti run -- november.txt
...
==25976==ERROR: LeakSanitizer: detected memory leaks
...
    #2 0x000104b29864 in anti.text.split anti/text.anti:241
    #3 0x000104b136cc in com.example.spend.lines.TextFile.construct com/example/spend/lines.anti:26
...
SUMMARY: AddressSanitizer: 256 byte(s) leaked in 2 allocation(s).
```

A leak is memory that was reserved and never freed. To find it, read the lines from the top and stop at the first one with a file of your own. Here that is `lines.anti:26`, which calls `split`. The slice that `split` returns is in heap memory, and the caller must delete it. The old code did this with `defer delete(lines);`. That line was forgotten when the code moved to the new file. In `src/com/example/spend/lines.anti`, `TextFile` becomes:

```anti not-built
/// A file in memory. Its lines are views of that memory and end with it.
pub class TextFile
{
	pub lines: List<Line>,
	own data: []byte,

	/// Read the file `path`, which may fail. Empty lines and lines that start
	/// with `#` are left out.
	pub fn construct(self, path: str) may fail
	{
		self.data = try fs.read_file(path);
		let all = text.from_bytes(self.data) catch e { fail f"{path}: {e.message}"; };
		let parts = text.split(all, "\n");
		defer delete(parts);
		for i, part in parts {
			let words = text.trim(part);
			if words.len != 0 && !text.starts_with(words, "#") {
				self.lines.push(Line { number: i + 1, words: words });
			}
		}
	}
}
```

```text
$ anti run -- --month 2026-12 november.txt
2026-12
  food            -12.25
  home            -88.00
  total          -100.25
```

For a program that runs only a moment, a leak of 256 bytes is no problem. In a program that reads a file every second, the lost memory grows all the time. There is a second reason to repair every leak. If the report always shows ten old leaks, nobody will notice a new one.

The tests did not find the leak, because no test reads a file. The memory checks can only check code that runs. So also run the program itself, with real input.

## Looking at speed

If a statement has a few hundred lines, you do not have to think about the speed of this program. To learn how to measure, you now give it a large statement. The two commands below write two files. The first is a statement with 500,000 lines. The second contains 210 rules, and the rules that fit are at the end:

```sh
awk 'BEGIN { for (i = 0; i < 500000; i++)
    printf "2026-%02d-%02d;Shop %d;-%d.%02d\n",
        i % 12 + 1, i % 28 + 1, i % 50, i % 90 + 1, i % 100 }' > big.txt
awk 'BEGIN { for (i = 0; i < 200; i++) printf "Company %d = work\n", i
    for (i = 9; i >= 0; i--) printf "Shop %d = group %d\n", i, i }' > many.txt
```

Which part of the program will take the most time? You would probably guess the function `category_of`. For each of the 500,000 entries, it compares the name with up to 210 rules. There are only 50 different payees. A [cache]({{% relref "28-patterns#a-cache" %}}), which stores the answers to use them again, would avoid nearly all of that work. You may want to write the cache immediately.

Measure first. Build the program with `--release`, because a dev build spends a part of its time on checks. The option `--month` helps you to measure one part of the program. If you choose a month that is not in the file, the program reads everything but looks up no category:

```sh
anti build --release
time dist/macos-arm64/release/spend --rules many.txt big.txt
time dist/macos-arm64/release/spend --rules many.txt --month 2025-01 big.txt
```

The second command ends with the message that the file has no entry to report. That is what you expect here.

The directory after `dist/` has the name of your system. `time` is a command of the shell that prints how long another command took. The table compares the runs on one computer. The time of the first run is written as 100, and a lower number is faster:

| Run | Time |
|---|---:|
| the program as it is | 100 |
| only reading, with `--month 2025-01` | 76 |
| with a cache for the categories | 86 |
| without the pattern for the date | 85 |
| without `text.split` | 61 |

For each of the last three rows, one thing in the program was changed and measured.

The guess was wrong. Reading the file takes three quarters of the time, and a cache for the categories does not change that part. For each line, the program checks two patterns and calls `text.split`. You might expect the patterns to be slow, but the table shows that `text.split` costs more.

The reason is that `split` returns a slice in heap memory. The program therefore reserves memory and frees it again for each line. It does this 500,000 times, for three parts that it only needs for a moment. The function `text.find` reserves no memory, so you use that instead. In `src/com/example/spend/statement.anti`, `parse_entry` becomes:

```anti not-built
/// The three parts of `line` between its `;`, or `none` when it has fewer. A
/// further `;` stays in the third part, where the amount refuses it.
fn three_parts(line: str) -> ?(str, str, str)
{
	let first = text.find(line, ";") else { return none; };
	let rest = line[first + 1..line.len];
	let second = text.find(rest, ";") else { return none; };
	return (line[0..first], rest[0..second], rest[second + 1..rest.len]);
}

/// The entry that `line` describes, which may fail. Its texts are views of
/// `line`.
fn parse_entry(line: str) -> Entry may fail
{
	let parts = three_parts(line) else {
		fail f"expected `date;payee;amount`, found `{line}`";
	};
	let (date, payee, amount) = parts;
	if re"^\d{4}-(0[1-9]|1[0-2])-(0[1-9]|[12]\d|3[01])\z".find(date) == none {
		fail f"`{date}` is no date, write it as in 2026-11-02";
	}
	let cents = try money.parse_cents(amount);
	return Entry { month: date[0..7], payee: payee, cents: cents };
}
```

```text
$ anti test src/com/example/spend/statement.anti
ok com.example.spend.statement.reads_an_entry
ok com.example.spend.statement.refuses_bad_lines
anti test: 2 tests in 1 modules, 0 modules failed
```

The new function `three_parts` looks for the first two `;` and returns the three parts together as a tuple. If the line has fewer parts, it returns `none`, and `parse_entry` fails with the same message as before.

The tests still pass, also the test with the wrong lines. This is another reason to have tests: you can change a function that works, and check that it still works.

The program keeps this change. The time of the new version is the last row of the table. The program does not get the cache. A cache needs a new field, a parameter with `keep`, and a rule about how long the names of the payees must exist. It only helps if there are hundreds of rules, and a real file has about twenty. [Chapter 21]({{% relref "21-performance#finding-what-is-slow" %}}) explains step by step how to find a slow part, and has a table with the usual causes.

## The release build

Before you make the final build, run `anti check`. It compiles everything and treats each warning as an error. It also checks that the files are formatted in the way `anti fmt` writes them. After that, you build the program that you give to others, and you try it once more:

```text
$ anti check
anti check: front end: 6 files, 1 target, 0 warnings
anti check: formatting: 6 files
$ anti build --release
$ dist/macos-arm64/release/spend --month 2026-12 november.txt
2026-12
  food            -12.25
  home            -88.00
  total          -100.25
```

The directory `dist/macos-arm64/release` now contains three files:

| File | What it is for |
|---|---|
| `spend` | The program, about 480 KB. It needs no other files, and Anti does not have to be installed on the computer where it runs. |
| `NOTICE.txt` | The licences of the parts that the program contains. Give it to the users together with the program. |
| `spend-symbols.zip` | The names and line numbers for a stack trace. Keep it yourself. |

A stack trace is the list of active function calls that you see when a program stops with an error.

A release build leaves out the checks of a dev build. It does not run an `assert`, it does not check an index, and it has no memory checks. For that reason this program uses `fail` for the errors of users, and never `assert`.

## What you have now

The program has six files. In the drawing, each file uses only files that are below it:

```text
spend.anti              the command line, and the loop that joins the parts
   |
   +-- report.anti      sums per month and category, and their layout
   +-- rules.anti       from a payee to a category
   +-- statement.anti   from a line of the bank to an entry
          |
          +-- lines.anti    the useful lines of a file (rules.anti uses it too)
          +-- money.anti    cents, and how they are written (report.anti too)
```

- Each stage started with a program that worked, and ended with one.
- The order of the work was: first make it work, then make it correct, then make it easy to change. Making it fast came last.
- The functions that contain the rules, such as `parse_cents` and `first_match`, use no file and no screen. You could therefore test them without extra work.
- Three different helpers found the mistakes: a test, the compiler and the memory checks. You need all three, because each one finds mistakes that the others miss.

### What to try next

- Add an option `--category food` that lists the entries of one category. Which module should select them?
- Many banks write `-42,50`. Change `parse_cents` so that it also accepts a comma, and write the test first.
- Read more than one statement in one run. The report does not copy its texts, so they still belong to the statements. How long must each `Statement` exist, and where do you store them? [Chapter 26]({{% relref "26-choosing-memory" %}}) helps you to answer this.
