---
title: "A program from start to end"
description: "One useful command line program in several modules, from the idea to the release build, with the mistakes on the way."
summary: "A tool that adds up a bank statement per month and category, grown in nine stages: a first version, tests, types, files, the command line, a refactoring, a leak, a slow part and the release build. Each stage shows its output and its mistakes."
date: 2026-12-26T12:00:00+01:00
lastmod: 2026-12-26T12:00:00+01:00
draft: true
weight: 290
tags: [compilers, programming-languages]
keywords: ["anti", "project", "command line", "tests", "refactoring", "leak", "profiling", "release"]
---

A finished program hides how it came to be. It looks as if somebody wrote six files from top to bottom and was done. Nobody works like that. This chapter builds one program the way it goes in practice. It starts too small, gets things wrong, finds out, and improves.

Read it at a computer, and type along. The page shows every line of the program, in the order in which you need it:

- "This is `file`:" stands before a whole file. Make the file, or replace all of it.
- "In `file`, `name` becomes:" stands before a new text for one function or class. Replace the old one, with its comment.
- "In `file`, the imports become:" stands before the new imports. Replace all the old ones.
- A block with `$` shows a command and what it prints. `...` stands for lines that are left out.

| Stage | What it shows |
|---|---|
| [The idea](#the-idea) | what the program has to do, on paper |
| [A first version that works](#a-first-version-that-works) | one file, one number, and two problems |
| [Money, with the tests first](#money-with-the-tests-first) | a bug that a test catches |
| [Entries, and a memory mistake](#entries-and-a-memory-mistake) | who owns the text of a file |
| [Rules and the report](#rules-and-the-report) | the program does its job for the first time |
| [The command line, and what users do wrong](#the-command-line-and-what-users-do-wrong) | options, messages and the exit status |
| [A refactoring](#a-refactoring) | the same code twice becomes one module |
| [Looking for a leak](#looking-for-a-leak) | what the memory checks report |
| [Looking at speed](#looking-at-speed) | a guess, a measurement, and a wrong guess |
| [The release build](#the-release-build) | the program to give away |

## The idea

A bank lets you download a statement, a list of everything that went in and out of an account. The question it does not answer is: where does the money go? The program is called `spend`. It answers that per month and per category.

Start with a project, a directory with everything that `anti` needs:

```text
$ anti new com.example.spend
anti: spend holds the project com.example.spend
$ cd spend
```

Before any code, write down what goes in and what should come out. Each line of the statement has a date, the other party (the payee) and an amount. This is `november.txt`:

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

The bank does not know that a grocer is food. So the user writes a second file, with a part of a name on the left and a category on the right. This is `rules.txt`:

```text
# part of the name = category
Grocer = food
Bakery = food
Power = home
salary = income
```

Both files stand beside `anti.toml`. The report should list each month with its categories and a total. What happens to a payee without a rule? It counts as `other`, and the program names it, so the user can add the rule. Ten minutes on paper settle such questions.

## A first version that works

The first version should be the smallest program that does something real with real input. Reading the statement and adding up the amounts is enough. It takes the statement from the standard input, so it needs no command line yet. This is `src/com/example/spend.anti`:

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

The number is right, and that is worth a lot. The project builds, the file can be read, and the format is as expected. Everything after this is a change to a program that works.

Now try to break it, with two more files. The first has a line that is cut short. This is `short.txt`:

```text
2026-11-02;Kiosk
```

The second has two small amounts. This is `coins.txt`:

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

A short line is an error that a user can cause, and it deserves a better message. Put it on the list. The second result is worse, because the program is wrong and says nothing. An `f64` builds a number from halves, quarters, eighths and ever smaller parts of that kind. It cannot hold 0.10 exactly, in Anti as in any other language. For money, count in whole cents, with an `int`.

## Money, with the tests first

Amounts get a module of their own with two functions: `parse_cents` reads an amount and `write_cents` writes one. The module needs nothing else of the program, so it is the first thing that can be tested.

Reading `-42.50` has many ways to go wrong. So write the tests before the function, while you only know what you expect. They stand in the block at the end. Make the directory `src/com/example/spend` first. This is `src/com/example/spend/money.anti`:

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

- The text after `re` is a pattern: an optional minus, 1 to 12 digits, a point and 2 digits, from the start of the text to its end. [Chapter 3]({{% relref "03-values#pattern-literals" %}}) explains patterns. The check refuses everything else with one message, so the lines after it can rely on the form. Twelve digits are more than any account holds, and a hundred times such a number still fits into an `int`.
- A test must not fail with an error, so a failing call in it takes `catch fatal`. An error then ends the run of the tests and prints its text.
- Each result goes into a `let` before the `assert`. A release build drops an `assert` with all that stands in it. The compiler therefore warns about a call inside one.
- `refuses` turns "it failed" into a `bool` that a test can check. It is a function beside the tests, because the block holds tests alone.

```text
$ anti test src/com/example/spend/money.anti
FAIL com.example.spend.money.reads_amounts
trap: assertion failed: food == -4250 at com/example/spend/money.anti:42:10
...
```

In `-42.50` the whole is -42 and the part is 50, and -4200 + 50 is -4150. The part needs the sign of the whole. In `src/com/example/spend/money.anti`, `parse_cents` becomes:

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

This is the bug that a test is for. In `-0.50` the whole is `-0`, and that is 0, which is not below 0. The program would have counted 50 cents spent as 50 cents earned. In a list of hundreds of lines nobody would have seen it. The sign has to come from the text and not from the number. In `src/com/example/spend/money.anti`, `parse_cents` becomes:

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

## Entries, and a memory mistake

One line of the statement becomes an `Entry`. The report needs the month and never the day, so an entry keeps the month alone. `parse_entry` reads one line and may fail, which answers the short line on the list. `load` reads the file. This is `src/com/example/spend/statement.anti`:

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

The main program prints what was loaded. This is `src/com/example/spend.anti`:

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

It compiles, and the tests of the new module pass. The run does not:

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

Read the report from the top, and look for the lines that name a file of yours. Line 12 of `spend.anti` reads memory that was freed. Line 37 of `statement.anti` freed it, and line 36 had allocated it. Line 36 reads the file, and line 37 is `defer delete(data);`.

`parse_entry` copies no letters. The `payee` of an entry is a view, a pointer into the bytes of the file. When `load` returns, the `defer` frees those bytes, and every entry points at memory that is no longer there.

```text
data:  2026-11-02;Green Grocer;-42.50 ...
       ^          ^
       month      payee          both point into data
```

There are two ways out. Each entry could own a copy of its texts, with one allocation per text. Or the bytes could live as long as the entries. The second is cheaper, and it says something true: the entries and the file belong together. An object that holds both makes that a fact of the program. In `src/com/example/spend/statement.anti`, `load` becomes:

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

This is `src/com/example/spend.anti`:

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

Whoever has a `Statement` now has valid texts, because `own data` ends with the object and not before. The compiler did not find this mistake, and the first run with the memory checks did. They are on in every `anti run` and `anti test`, so run early and often. [Chapter 25]({{% relref "25-memory-model" %}}) explains views and owners in full.

## Rules and the report

A rule is a part of a name and a category, and the first rule that fits decides. That search is `first_match`. It takes a slice and a text, so a test needs no file. The class `Rules` reads its file in the same way as `Statement`. It was made with copy and paste, which will matter later. This is `src/com/example/spend/rules.anti`:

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

The report adds up per month and category. A map does the adding, and its key is a struct of the two. The writing is the pattern [Sort and group]({{% relref "28-patterns#sort-and-group" %}}) of chapter 28. This is `src/com/example/spend/report.anti`:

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

`write` takes a `text.Builder`, a text that grows, and prints nothing itself. So the test compares the whole report as one text, and the main program prints it.

Now the main program brings the parts together. This is `src/com/example/spend.anti`:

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

This is what the paper asked for. It is a good moment for a commit.

## The command line, and what users do wrong

The names of the two files are still in the source. They belong on the command line. The module `anti.args` reads options, and it writes the help from the same lines. `main` shrinks to the part that prints an error and gives the exit status. Everything else moves into `run`, which may fail. A new option `--month` picks one month, so `add_all` gets a fifth parameter. This is `src/com/example/spend.anti`:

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

`options.value` declares an option with its name, its letter, its help and the value that it has when nobody gives it. `text_of` gives a `?str`, since the name in the call could be one that was never declared. That is what the `??` is for.

Run it. What stands after `--` goes to the program. It looks right, and the compiler refuses it:

```text
$ anti run -- november.txt
./src/com/example/spend.anti:48:32: error: `path` may hold `&options`, which a call was given, and the local `options` ends at line 61, `text.copy` gives a text of its own [escaping-local]
```

`options` holds the texts of the command line, and `at(0)` gives a view of one. So `path` may point into `options`. The message says that `Statement(path)` could keep it for longer than `options` lives. Why would a statement keep its path? Look at its class again. It has a field `path: str`, and its `construct` says `keep path`. The field was meant for messages. But every message is made inside `construct`, where the parameter is at hand. Nothing ever read the field.

The message offers `text.copy`. That would work, and it would be the wrong answer here. When the compiler complains about a lifetime, first ask whether the thing has to be stored at all. This one does not. In `src/com/example/spend/statement.anti`, `Statement` becomes:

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

Now play the clumsy user:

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

Each message says what was found or what to do, and each failing run ends with the status 1. The two checks behind the last two messages were missing at first. Without them both runs print nothing at all and end with the status 0, which looks as if no money was spent. When there is nothing to print, say so.

A bad line in the statement ends the program, although it could be skipped. This is a decision. A report about money that leaves something out is worse than no report. For another program the other choice may be right.

## A refactoring

The program does what it should, and the tests pass. That is the time to look at its shape. `Statement` and `Rules` both read a file, check that it is UTF-8, split it into lines, skip some and count them. The third file format would bring a third copy.

What do they have in common? A text file, whose useful lines have a number. That is a thing, so it becomes a type. This is `src/com/example/spend/lines.anti`:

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

The file owns its bytes, and the lines are views of them. That is the lesson of the memory mistake, now in one place. The two classes keep the part that differs. In `src/com/example/spend/statement.anti`, the imports become:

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

The field is a pointer to an object from `alloc`, because an object of a class is never assigned with `=`. In `src/com/example/spend/rules.anti`, the imports become:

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

A refactoring changes the shape and not the behaviour. One thing is new here, and on purpose: `trim` takes away the spaces around a line, and the `\r` that files from Windows have at its end. The old program refused such a statement. Everything else should stay as it was. Without tests this step takes courage. With them it takes one command:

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

The tests pass. The program still has a new fault. A run prints the right report, and this beside it:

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

A leak is memory that nobody gave back. Go down the lines to the first one in a file of your own, here `lines.anti:26`. That is the call of `split`, which gives a slice from the heap. The caller deletes it, and the `defer delete` of the old code was lost on the way into the new file. In `src/com/example/spend/lines.anti`, `TextFile` becomes:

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

256 bytes do not matter to a program that runs for a moment. In a program that reads a file every second they add up. And the report is only useful while it is empty, because nobody finds the new leak among ten old ones.

No test found it, since none of them reads a file. The memory checks see only what runs. So run the program itself, too, with real input.

## Looking at speed

For a statement of some hundred lines this program needs no thought about speed. To learn something, give it a large one. These two commands write a statement with 500,000 lines, and 210 rules of which the right ones stand at the end:

```sh
awk 'BEGIN { for (i = 0; i < 500000; i++)
    printf "2026-%02d-%02d;Shop %d;-%d.%02d\n",
        i % 12 + 1, i % 28 + 1, i % 50, i % 90 + 1, i % 100 }' > big.txt
awk 'BEGIN { for (i = 0; i < 200; i++) printf "Company %d = work\n", i
    for (i = 9; i >= 0; i--) printf "Shop %d = group %d\n", i, i }' > many.txt
```

Where will the time go? The suspect is clear. For each of the 500,000 entries, `category_of` searches the name in up to 210 rules. There are only 50 different payees, so a [cache]({{% relref "28-patterns#a-cache" %}}) of the answers would save nearly all of that. It is tempting to write it at once.

Measure first. Build with `--release`, because a dev build spends its time on checks. The option `--month` helps here. With a month that the file does not have, the program reads everything and looks up no category:

```sh
anti build --release
time dist/macos-arm64/release/spend --rules many.txt big.txt
time dist/macos-arm64/release/spend --rules many.txt --month 2025-01 big.txt
```

The second run ends with the message that the file has no entry to report, which is right here.

The directory after `dist/` is the name of your system. `time` is a command of the shell that prints how long another command took. The table compares the runs on one computer. The first run counts as 100, and less is faster:

| Run | Time |
|---|---:|
| the program as it is | 100 |
| reading alone, with `--month 2025-01` | 76 |
| with a cache of the answers | 86 |
| without the pattern for the date | 85 |
| without `text.split` | 61 |

I built the last three to try one change at a time. The suspect was the wrong one: the reading takes three quarters of the time, and a cache leaves that as it is. For each line the program checks two patterns, and `text.split` cuts the line. The patterns look expensive, and the cut costs more.

`split` returns a slice from the heap. So each line costs one allocation and one `delete`, 500,000 of each, for three parts that are gone again a moment later. `text.find` allocates nothing. In `src/com/example/spend/statement.anti`, `parse_entry` becomes:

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

The tests pass, the bad lines among them. That is the other use of tests: they let you change a function that works.

The change stayed, and it is the last row of the table. The cache did not stay. It needs a field, a `keep`, and a rule about how long the payees must live. It pays off for hundreds of rules, and a real file has twenty. [Chapter 21]({{% relref "21-performance#finding-what-is-slow" %}}) has the steps of such a search, and a table of the usual causes.

## The release build

Before the last build, `anti check` compiles everything with each warning as an error, and looks whether the files are in the form of `anti fmt`. Then build the program to give away, and try it once more:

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

That directory now holds three files:

| File | What it is for |
|---|---|
| `spend` | the program, about 480 KB. It needs nothing else, and no Anti on the computer where it runs. |
| `NOTICE.txt` | the licences of the parts that the program contains. Give it along. |
| `spend-symbols.zip` | the names and lines for a stack trace. Keep it yourself. |

A release build has no checks of dev mode: no `assert`, no test of an index and no memory checks. That is why the errors of users are handled with `fail` in this program, and never with `assert`.

## What you have now

The program has six files, and each knows only the ones below it:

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

- Each stage began with a program that worked, and ended with one.
- The order was: make it work, make it right, make it easy to change, and only then make it fast.
- The parts that hold rules, such as `parse_cents` and `first_match`, touch no file and no screen. So the tests came at no extra cost.
- Three mistakes were found by three different helpers: a test, the compiler and the memory checks. None of them replaces the other two.

### What to try next

- Add an option `--category food` that lists the entries of one category. Which module should filter?
- Many banks write `-42,50`. Let `parse_cents` take a comma as well, and write the test first.
- Read more than one statement in one run. The report borrows its texts from every statement. How long does each `Statement` have to live, and where do you keep them? [Chapter 26]({{% relref "26-choosing-memory" %}}) helps with the answer.
