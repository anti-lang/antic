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

Read it at a computer, and type along. Every message below comes from a real run of the stage it stands in.

| Stage | What it shows |
|---|---|
| [The idea](#the-idea) | what the program has to do, on paper |
| [A first version that works](#a-first-version-that-works) | one file, one number, and two problems |
| [Money, with the tests first](#money-with-the-tests-first) | a type of its own, and a bug that a test catches |
| [Entries, and a memory mistake](#entries-and-a-memory-mistake) | who owns the text of a file |
| [Rules and the report](#rules-and-the-report) | the program does its job for the first time |
| [The command line, and what users do wrong](#the-command-line-and-what-users-do-wrong) | options, messages and the exit status |
| [A refactoring](#a-refactoring) | the same code twice becomes one module |
| [Looking for a leak](#looking-for-a-leak) | what the memory checks report |
| [Looking at speed](#looking-at-speed) | a guess, a measurement, and a wrong guess |
| [The release build](#the-release-build) | the program to give away |
| [The whole program](#the-whole-program) | the files as they are at the end |

## The idea

A bank lets you download a statement, a list of everything that went in and out of an account. The question it does not answer is: where does the money go? The program is called `spend`. It answers that per month and per category.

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

And this is what `anti run -- november.txt` should print in the end:

```text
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

Ten minutes on paper have already settled a question. What happens to a payee without a rule? It counts as `other`, and the program names it, so the user can add the rule.

## A first version that works

`anti new` makes a project, a directory with everything `anti` needs:

```sh
anti new com.example.spend
cd spend
```

It holds `anti.toml` and one module, `src/com/example/spend.anti`. Put `november.txt` and `rules.txt` beside `anti.toml`.

The first version should be the smallest program that does something real with real input. Reading the statement and adding up the amounts is enough. It takes the statement from the standard input, so it needs no command line yet. The program replaces everything in `spend.anti`:

```anti
//! name: spend_first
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

```text input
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

```text output
total 2129.85
```

Run it with the file as its input:

```sh
anti run < november.txt
```

It prints one number, and the number is right. That is worth a lot. The project builds, the file can be read, and the format is as expected. Everything after this is a change to a program that works.

Now try to break it. A line that is cut short, `2026-11-02;Kiosk`, stops the program:

```text
trap: index out of bounds: index 2, length 2 at com/example/spend.anti:18:39
```

That is an error a user can cause, and it deserves a better message. Put it on the list. The second try is two small amounts, -0.10 and -0.20:

```text
total -0.30000000000000004
```

This one is worse, because the program is wrong and says nothing. An `f64` builds a number from halves, quarters, eighths and ever smaller parts of that kind. It cannot hold 0.10 exactly, in Anti as in any other language. For money, count in whole cents.

## Money, with the tests first

An amount becomes a type, `Money`, with one `int` of cents. A bare `int` would do the arithmetic as well. But then a sum of cents could be added to a count of lines, and nobody would notice. The type also gives the printing with two decimals one home.

The type goes into a file of its own, `src/com/example/spend/money.anti`. It depends on nothing else in the program, so it is the first thing that can be tested.

Reading `-42.50` has many ways to go wrong, so the tests come first. Write down what you expect, before you know how to do it:

```anti not-built
tests
{
	fn reads_amounts()
	{
		let salary = cents_of("2400.00");
		assert(salary == 240000);
		let spent = cents_of("-42.50");
		assert(spent == -4250);
	}

	fn keeps_the_sign_of_less_than_one()
	{
		let coins = cents_of("-0.50");
		assert(coins == -50);
	}

	fn refuses_other_texts()
	{
		for typed in ["", "12", "12.5", "x.50", "1.x0", ".50", "1.500"] {
			let cents = cents_of(typed);
			assert(cents == 999);
		}
	}
}
```

`cents_of` is a small helper for the tests. It parses, and gives 999 when the text is refused.

The first attempt takes the part before the point and the part after it, and returns `whole * 100 + part`. `anti test` runs the tests of a file:

```sh
anti test src/com/example/spend/money.anti
```

```text
FAIL com.example.spend.money.reads_amounts
trap: assertion failed: spent == -4250 at com/example/spend/money.anti:67:10
```

Of course. In `-42.50` the whole is -42 and the part is 50, and -4200 + 50 is -4150. The part needs the sign of the whole. So the second attempt adds `if whole < 0 { part = -part; }`:

```text
ok com.example.spend.money.reads_amounts
FAIL com.example.spend.money.keeps_the_sign_of_less_than_one
trap: assertion failed: coins == -50 at com/example/spend/money.anti:76:10
```

This is the bug that a test is for. In `-0.50` the whole is `-0`, and that is 0, which is not below 0. The program would have counted 50 cents spent as 50 cents earned. In a list of hundreds of lines nobody would have seen it. The sign has to come from the text and not from the number.

The third attempt passes. The output after it comes from the module on its own, so the names of its tests are shorter than in the project. This is `src/com/example/spend/money.anti`:

```anti tested
//! name: money

import anti.lang;
import anti.text;

/// An amount in whole cents, below zero for money that was spent.
pub struct Money implements lang.Text
{
	cents: int = 0,

	/// The amount that `typed` spells, such as `-42.50`, which may fail.
	pub fn parse(typed: str) -> Money may fail
	{
		if re"^-?\d{1,12}\.\d\d\z".find(typed) == none {
			fail f"`{typed}` is no amount, write it with two decimals, as in 12.50";
		}
		let point = typed.len - 3;
		let whole = try text.parse_int(typed[0..point]);
		let part = try text.parse_int(typed[point + 1..typed.len]);
		if typed[0] == b"-"[0] {
			part = -part;
		}
		return Money { cents: whole * 100 + part };
	}

	pub operator fn add(self, other: Money) -> Money
	{
		return Money { cents: self.cents + other.cents };
	}

	/// Write the amount with its sign and two decimals.
	pub fn to_text(self, out: *lang.Sink)
	{
		let size = self.cents;
		if size < 0 {
			put(out, "-");
			size = -size;
		}
		put(out, f"{size / 100}.{size % 100:02}");
	}
}

fn put(out: *lang.Sink, words: lang.Format)
{
	words.write(out);
}

/// The cents of `typed`, or 999 when it is refused.
fn cents_of(typed: str) -> int
{
	let amount = Money.parse(typed) catch e { yield Money { cents: 999 }; };
	return amount.cents;
}

/// Whether `cents` is written as `wanted`.
fn writes(cents: int, wanted: str) -> bool
{
	let out = text.Builder { };
	out.add(f"{Money { cents: cents }}");
	return out.text() == wanted;
}

tests
{
	fn reads_amounts()
	{
		let salary = cents_of("2400.00");
		assert(salary == 240000);
		let spent = cents_of("-42.50");
		assert(spent == -4250);
	}

	fn keeps_the_sign_of_less_than_one()
	{
		let coins = cents_of("-0.50");
		assert(coins == -50);
	}

	fn refuses_other_texts()
	{
		for typed in ["", "12", "12.5", "x.50", "1.x0", ".50", "1.500", "12.50\n"] {
			let cents = cents_of(typed);
			assert(cents == 999);
		}
	}

	fn writes_two_decimals()
	{
		let small = writes(-5, "-0.05");
		assert(small);
		let large = writes(240000, "2400.00");
		assert(large);
	}
}
```

```text output
ok money.reads_amounts
ok money.keeps_the_sign_of_less_than_one
ok money.refuses_other_texts
ok money.writes_two_decimals
anti test: 4 tests in 1 modules, 0 modules failed
```

Two decisions in it are worth a word:

- The pattern `re"^-?\d{1,12}\.\d\d\z"` describes a whole amount: an optional minus, 1 to 12 digits, a point and 2 digits. `^` stands for the start of the text and `\z` for its end. One check at the start refuses everything else with one message. The lines after it can then rely on the form.
- `Money` implements `lang.Text`, so `f"{amount}"` prints it with two decimals wherever it stands. `operator fn add` gives it a `+`.

## Entries, and a memory mistake

One line of the statement becomes an `Entry`. Its module is `src/com/example/spend/statement.anti`. The function that reads one line may fail, and it answers the first problem on the list:

```anti not-built
/// One line of a statement.
pub struct Entry
{
	/// Year and month, such as `2026-11`.
	month: str,
	payee: str,
	amount: Money,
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
	let date = text.trim(parts[0]);
	if !is_date(date) {
		fail f"`{date}` is no date, write it as in 2026-11-02";
	}
	let amount = try Money.parse(text.trim(parts[2]));
	return Entry { month: date[0..7], payee: text.trim(parts[1]), amount: amount };
}
```

The report needs the month and never the day, so an entry keeps the month alone. `is_date` is one line with a pattern, and you find it [at the end](#the-whole-program).

Next comes a function that reads the file and collects the entries. The first attempt looked reasonable:

```anti not-built
/// Read the entries of the file `path`, which may fail.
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
```

It compiles. The tests of `parse_entry` pass. But `anti run`, with a loop in `main` that prints each entry, ends like this. The report is shortened here:

```text
==69382==ERROR: AddressSanitizer: heap-use-after-free on address 0x62100000010f
READ of size 1 at 0x62100000010f thread T0
    #6 0x00010091cb74 in com.example.spend.main com/example/spend.anti:10
freed by thread T0 here:
    #1 0x000100923ca0 in com.example.spend.statement.load com/example/spend/statement.anti:44
previously allocated by thread T0 here:
    #3 0x000100923a2c in com.example.spend.statement.load com/example/spend/statement.anti:43
```

Read it from the top. Line 10 of `spend.anti` reads memory that was freed. Line 44 of `statement.anti` freed it, and line 43 had allocated it. Lines 43 and 44 are these:

```text
let data = try fs.read_file(path);
defer delete(data);
```

`parse_entry` copies no letters. The `payee` of an entry is a view, a pointer into the bytes of the file. When `load` returns, the `defer` frees those bytes, and every entry points at memory that is no longer there.

```text
data:  2026-11-02;Green Grocer;-42.50 ...
       ^          ^
       month      payee          both point into data
```

There are two ways out. Each entry could own a copy of its texts, with one allocation per text. Or the bytes could live as long as the entries. The second is cheaper, and it says something true: the entries and the file belong together. An object that owns both makes that a fact of the program:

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
		let all = text.from_bytes(self.data) catch e {
			fail f"{path}: {e.message}";
		};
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

`own data` ends with the object, and so do the entries. Whoever has a `Statement` has valid texts. The compiler did not find this mistake, and the first run with the memory checks did. They are on in every `anti run` and `anti test`, so run early and often. [Chapter 25]({{% relref "25-memory-model" %}}) explains views and owners in full.

A `main` that prints the entries and their total now shows the same sum as the first version:

```text
2026-11 Green Grocer          -42.50
2026-11 City Power            -88.00
2026-11 Mill & Sons, salary   2400.00
2026-11 Green Grocer          -31.10
2026-11 Kiosk 21              -0.50
2026-11 Bakery Oven           -7.80
2026-12 City Power            -88.00
2026-12 Green Grocer          -12.25
total 2129.85
```

## Rules and the report

A rule is a part of a name and a category. The first rule that fits decides. That search takes a slice and a text and gives an optional text, so a test needs no file:

```anti not-built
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
```

```anti not-built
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
```

The class `Rules` around it reads its file in the same way as `Statement`. It was made with copy and paste, which will matter later.

The report adds up per month and category. A map does the adding, and its key is a struct of the two. The writing is the pattern [Sort and group]({{% relref "28-patterns#sort-and-group" %}}) of chapter 28. This is `src/com/example/spend/report.anti`:

```anti not-built
//! The totals per month and category.

import anti.collection.{List, Map};
import anti.lang;
import anti.text;
import com.example.spend.money.{Money};

/// One line of the report.
struct Row
{
	month: str,
	category: str,
	amount: Money,
}

fn put(out: *lang.Sink, words: lang.Format)
{
	words.write(out);
}

/// The month and the category that one sum belongs to.
struct Group
{
	month: str,
	category: str,
}

/// Sums per month and category. It borrows every text it is given.
pub class Report
{
	sums: Map<Group, Money>,

	/// Add `amount` to the sum of `category` in `month`.
	pub fn add(self, keep month: str, keep category: str, amount: Money)
	{
		let group = Group { month: month, category: category };
		let so_far = self.sums.get(group) ?? Money { };
		self.sums.set(group, so_far + amount);
	}

	/// The number of sums.
	pub fn len(self) -> int
	{
		return self.sums.len();
	}

	/// Write the sums, by month and then by category, with a total per month.
	pub fn write(self, out: *lang.Sink)
	{
		let rows = List<Row> { };
		for (group, amount) in self.sums {
			rows.push(Row { month: group.month, category: group.category, amount: amount });
		}
		collection.sort_by(rows.items(), fn(a, b) {
			if a.month != b.month {
				return a.month < b.month;
			}
			return a.category < b.category;
		});
		let cell = text.Builder { };
		let first = 0;
		while first < rows.len() do {
			let month = rows[first].month;
			put(out, f"{month}\n");
			let total = Money { };
			while first < rows.len() && rows[first].month == month do {
				let row = rows[first];
				write_line(out, &cell, row.category, row.amount);
				total = total + row.amount;
				first += 1;
			}
			write_line(out, &cell, "total", total);
		}
	}
}

/// Write one line with the amount to the right. `cell` is room to work in.
fn write_line(out: *lang.Sink, cell: *text.Builder, name: str, amount: Money)
{
	cell.clear();
	cell.add(f"{amount}");
	put(out, f"  {name:<12}{cell.text():>10}\n");
}

tests
{
	fn sums_per_month_and_category()
	{
		let report = Report { };
		report.add("2026-12", "food", Money { cents: -100 });
		report.add("2026-11", "home", Money { cents: -8800 });
		report.add("2026-11", "food", Money { cents: -4250 });
		report.add("2026-11", "food", Money { cents: -50 });
		let out = text.Builder { };
		report.write(&out);
		let written = out.text();
		assert(written == "2026-11\n  food            -43.00\n  home            -88.00\n  total          -131.00\n2026-12\n  food             -1.00\n  total            -1.00\n");
	}
}
```

- `write` takes a sink, a place that takes bytes. The program gives it the screen and the test a `text.Builder`, so the test can compare the whole output.
- A width such as `{x:>10}` works for numbers and texts, and not for a type of your own. So `write_line` first writes the amount into a builder, and then puts that text into its column.

Now `main` can bring the parts together:

```anti not-built
fn add_all(report: *Report, statement: *Statement, rules: *Rules, unknown: *Set<str>)
{
	for entry in statement.entries {
		let category = rules.category_of(entry.payee) else {
			unknown.add(entry.payee);
			report.add(entry.month, OTHER, entry.amount);
			continue;
		};
		report.add(entry.month, category, entry.amount);
	}
}

fn main() -> int
{
	let rules = Rules("rules.txt") catch fatal;
	let statement = Statement("november.txt") catch fatal;
	let report = Report { };
	let unknown = Set<str> { };
	add_all(&report, &statement, &rules, &unknown);
	report.write(io.out());
	for payee in unknown {
		io.println(f"no rule for `{payee}`");
	}
	return 0;
}
```

`anti run` prints exactly what the paper of the first section asked for. This is a good moment for a commit.

## The command line, and what users do wrong

The names of the two files are still in the source. The module `anti.args` reads options, and it also writes the help. `main` shrinks to the part that prints an error and gives the exit status. Everything else moves into `run`, which may fail:

```anti not-built
/// Do what the command line asks, which may fail.
fn run(argv: []str) may fail
{
	let options = args.Parser("spend", "Adds up a bank statement per month and category.");
	options.value("rules", b"r"[0], "the file with the rules", "rules.txt");
	options.value("month", b"m"[0], "this month alone, such as 2026-11", "");
	try options.parse(argv);
	if options.given("help") {
		options.help(io.out());
		return;
	}
	if options.len() > 1 {
		fail "expected one statement, see `spend --help`";
	}
	let path = options.at(0) else {
		fail "expected the file of a statement, see `spend --help`";
	};
	let month = options.text_of("month") ?? "";
	if month.len != 0 && re"^\d{4}-(0[1-9]|1[0-2])\z".find(month) == none {
		fail f"`--month` takes a year and a month, as in 2026-11, found `{month}`";
	}

	let rules = try Rules(options.text_of("rules") ?? "rules.txt");
	let statement = try Statement(path);
	let report = Report { };
	let unknown = Set<str> { };
	add_all(&report, &statement, &rules, month, &unknown);
	if report.len() == 0 {
		fail f"`{path}` has no entry to report";
	}
	report.write(io.out());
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

It looks right, and the compiler refuses it. This is the second of two messages, and the first says the same for `Rules`:

```text
./src/com/example/spend.anti:53:32: error: `path` may hold `&options`, which a call was given, and the local `options` ends at line 64, `text.copy` gives a text of its own [escaping-local]
```

The message says that `path` may point into `options`, and that `Statement(path)` could keep it for longer than `options` lives. Why would a statement keep its path? Look at its class again. It has a field `path: str`, and its `construct` says `keep path`. The field was meant for messages. But every message is made inside `construct`, where the parameter is at hand. Nothing ever read the field.

The message offers `text.copy`. That would work, and it would be the wrong answer here. The right one is to delete the field and the word `keep`, in `Statement` and in `Rules`. The program gets shorter, and the refusal is gone. When the compiler complains about a lifetime, first ask whether the thing has to be stored at all.

Now play the clumsy user. `anti run --` passes what follows to the program:

```text
$ anti run --
spend: expected the file of a statement, see `spend --help`

$ anti run -- nofile.txt
spend: nofile.txt: No such file or directory

$ anti run -- --moth 3 november.txt
spend: unknown option: --moth

$ anti run -- rules.txt
spend: rules.txt, line 2: expected `date;payee;amount`, found `Grocer = food`
```

Each message says what was found or what to do, and each run ends with the status 1. The last one is the user who gives the wrong file. It names the line, which is enough to see the mistake.

One mistake got past the first version of `run`. With `--month november` it printed nothing at all and ended with the status 0. No entry has the month `november`, so the report was empty, and that looks as if no money was spent. The check of the month and the check of an empty report came in after this:

```text
$ anti run -- --month november november.txt
spend: `--month` takes a year and a month, as in 2026-11, found `november`

$ anti run -- --month 2026-10 november.txt
spend: `november.txt` has no entry to report
```

The second is needed beside the first. October is a good month, and the file holds nothing for it. When there is nothing to print, say so.

A bad line in the statement ends the program, although it could be skipped. This is a decision. A report about money that leaves something out is worse than no report. For another program the other choice may be right.

## A refactoring

The program does what it should, and the tests pass. That is the time to look at its shape. `Statement` and `Rules` both hold this:

```text
read the file, check that it is UTF-8, split it into lines,
skip the empty ones and those with a #, count the lines
```

A dozen lines, twice. The two copies are also the reason that the field `path` had to be deleted in two places. The third file format would bring a third copy.

What do they have in common? A text file, whose useful lines have a number. That is a thing, so it becomes a type. This is `src/com/example/spend/lines.anti`:

```anti
//! name: lines

import anti.collection.{List};
import anti.fs;
import anti.text;

/// A line without the spaces around it, and its number from 1.
pub struct Line
{
	number: int,
	words: str,
}

/// A file read into memory. Its lines are views of that memory, so they end
/// with the object.
pub class TextFile
{
	pub lines: List<Line>,
	own data: []byte,

	/// Read the file `path`, which may fail. Empty lines and lines that start
	/// with `#` are left out.
	pub fn construct(self, path: str) may fail
	{
		self.data = try fs.read_file(path);
		let all = text.from_bytes(self.data) catch e {
			fail f"{path}: {e.message}";
		};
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

The file owns its bytes, and the lines are views of them. That is the lesson of the memory mistake, now in one place.

`Statement` gets a field for the file. The first attempt puts the object into the field directly, `file: lines.TextFile`, with this line in `construct`:

```text
self.file = try lines.TextFile(path);
```

```text
./src/com/example/spend/statement.anti:48:19: error: a class value is made in a `let`, a field, an element or by `alloc`
```

A class object is never assigned with `=`, so a `construct` cannot put one into a field of its own object. The field holds a pointer instead, and owns what it points to:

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

`construct` went from 19 lines to 10, and the one of `Rules` as well. A refactoring changes the shape and not the behaviour, so nothing new should happen now. The tests and a run confirm it, in seconds. Without tests this step takes courage, and so it is often not taken.

## Looking for a leak

Something new did happen. The report came out right, and the run still ended with the status 1. The first version of `lines.anti` had lacked one line. This stood below the report, shortened again:

```text
==73609==ERROR: LeakSanitizer: detected memory leaks

Direct leak of 160 byte(s) in 1 object(s) allocated from:
    #2 0x000100e64aa4 in anti.text.split anti/text.anti:241
    #3 0x000100e4734c in com.example.spend.lines.TextFile.construct com/example/spend/lines.anti:29

Direct leak of 96 byte(s) in 1 object(s) allocated from:
    #2 0x000100e64aa4 in anti.text.split anti/text.anti:241
    #3 0x000100e4734c in com.example.spend.lines.TextFile.construct com/example/spend/lines.anti:29

SUMMARY: AddressSanitizer: 256 byte(s) leaked in 2 allocation(s).
```

A leak is memory that nobody gave back. Go down the lines to the first one in a file of your own, here `lines.anti:29`. That is `let parts = text.split(all, "\n");`. `split` gives a slice from the heap, and the caller deletes it. The `defer delete(parts);` had been lost on the way into the new file. It shows twice, because two files were read.

256 bytes do not matter to a program that runs for a moment. In a program that reads a file every second they add up. And the report is only useful while it is empty, because nobody finds the new leak among ten old ones.

`anti test` had not found it. All nine tests passed, since none of them reads a file. The memory checks see only what runs. So run the program itself, too, with real input.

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

Measure first. A helper prints the time since the last call, and `run` calls it after each large part. It is there for this afternoon only:

```anti not-built
/// Print the time since `start` for `what`, and give the time now.
fn lap(what: str, start: int) -> int
{
	let now = time.now();
	io.eprintln(f"{what:<22}{time.Duration.between(start, now).as_milliseconds():>6} ms");
	return now;
}
```

Build with `--release`, because a dev build spends its time on checks. These are the shares of a few runs on one computer. Yours will differ:

| Part | Share of the time |
|---|---:|
| read both files | two thirds to three quarters |
| find the categories and add up | a quarter to a third |
| write the report | too little to measure |

The suspect was the wrong one. With a cache in place, the time for the categories shrank to less than half, and the whole program became about a seventh faster. The reading takes two to three times as long as the search, and nobody had looked at it.

What does reading do for each line? It looks for the date with a pattern, it checks the amount with a pattern, and `text.split` cuts the line. The patterns look expensive. Trying each change alone showed something else. Without the pattern for the date, the reading took about a fifth less. Without `split`, it took about half the time.

`split` returns a slice from the heap. So each line cost one allocation and one `delete`, 500,000 of each, for three parts that are gone again a moment later. `text.find` allocates nothing:

```anti not-built
/// The three parts of `line` between its `;`, or `none` when it has fewer.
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
	let date = text.trim(parts.0);
	if !is_date(date) {
		fail f"`{date}` is no date, write it as in 2026-11-02";
	}
	let amount = try Money.parse(text.trim(parts.2));
	return Entry { month: date[0..7], payee: text.trim(parts.1), amount: amount };
}
```

The tests passed at once, the bad lines among them. That is the other use of tests: they let you change a function that works.

Only this change stayed. The new cut makes every run faster, and it is as short as the old one. The cache was taken out again. It needed a field, a `keep`, and a rule about how long the payees must live. It pays off for hundreds of rules, and a real file has twenty. If somebody comes with hundreds, the measurement is written down here.

[Chapter 21]({{% relref "21-performance#finding-what-is-slow" %}}) has the steps of such a search, and a table of the usual causes.

## The release build

Before the last build, `anti check` compiles everything with each warning as an error, and looks whether the files are in the form of `anti fmt`:

```text
anti check: front end: 6 files, 1 target, 0 warnings
anti check: formatting: 6 files
```

`anti test` runs the tests of all modules:

```text
ok com.example.spend.money.reads_amounts
ok com.example.spend.money.keeps_the_sign_of_less_than_one
ok com.example.spend.money.refuses_other_texts
ok com.example.spend.money.writes_two_decimals
ok com.example.spend.report.sums_per_month_and_category
ok com.example.spend.rules.the_first_rule_that_fits_wins
ok com.example.spend.rules.a_rule_has_two_sides
ok com.example.spend.statement.reads_an_entry
ok com.example.spend.statement.refuses_bad_lines
anti test: 9 tests in 4 modules, 0 modules failed
```

Then build the program to give away:

```sh
anti build --release
```

On a Mac with an ARM processor, the directory `dist/macos-arm64/release/` now holds three files:

| File | What it is for |
|---|---|
| `spend` | the program, about 480 KB. It needs nothing else, and no Anti on the computer where it runs. |
| `NOTICE.txt` | the licences of the parts that the program contains. Give it along. |
| `spend-symbols.zip` | the names and lines for a stack trace. Keep it yourself. |

```text
$ dist/macos-arm64/release/spend --month 2026-12 november.txt
2026-12
  food            -12.25
  home            -88.00
  total          -100.25
```

A release build has no checks of dev mode: no `assert`, no test of an index and no memory checks. That is why the errors of users are handled with `fail` in this program, and never with `assert`.

## The whole program

The program has 481 lines in six files, and about 90 of them are tests.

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

The imports go downward only. `money.anti` and `lines.anti` know nothing about banks, and another program could take them as they are. You have seen those two and `report.anti` in full. These are the other three as they are at the end.

This is `src/com/example/spend.anti`:

```anti not-built
//! Adds up a bank statement per month and category.

import anti.args;
import anti.collection.{Set};
import anti.io;
import com.example.spend.report.{Report};
import com.example.spend.rules.{Rules};
import com.example.spend.statement.{Statement};

/// The category of a payee that no rule names.
const OTHER: str = "other";

/// Add the entries of `month` to `report`, or all of them when it is empty. The
/// payees without a rule go into `unknown`.
fn add_all(report: *Report, statement: *Statement, rules: *Rules, month: str, unknown: *Set<str>)
{
	for entry in statement.entries {
		if month.len != 0 && entry.month != month {
			continue;
		}
		let category = rules.category_of(entry.payee) else {
			unknown.add(entry.payee);
			report.add(entry.month, OTHER, entry.amount);
			continue;
		};
		report.add(entry.month, category, entry.amount);
	}
}

/// Do what the command line asks, which may fail.
fn run(argv: []str) may fail
{
	let options = args.Parser("spend", "Adds up a bank statement per month and category.");
	options.value("rules", b"r"[0], "the file with the rules", "rules.txt");
	options.value("month", b"m"[0], "this month alone, such as 2026-11", "");
	try options.parse(argv);
	if options.given("help") {
		options.help(io.out());
		return;
	}
	if options.len() > 1 {
		fail "expected one statement, see `spend --help`";
	}
	let path = options.at(0) else {
		fail "expected the file of a statement, see `spend --help`";
	};
	let month = options.text_of("month") ?? "";
	if month.len != 0 && re"^\d{4}-(0[1-9]|1[0-2])\z".find(month) == none {
		fail f"`--month` takes a year and a month, as in 2026-11, found `{month}`";
	}

	let rules = try Rules(options.text_of("rules") ?? "rules.txt");
	let statement = try Statement(path);
	let report = Report { };
	let unknown = Set<str> { };
	add_all(&report, &statement, &rules, month, &unknown);
	if report.len() == 0 {
		fail f"`{path}` has no entry to report";
	}
	report.write(io.out());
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

This is `src/com/example/spend/statement.anti`:

```anti not-built
//! The statement of a bank account.

import anti.collection.{List};
import anti.text;
import com.example.spend.lines;
import com.example.spend.money.{Money};

/// One line of a statement.
pub struct Entry
{
	/// Year and month, such as `2026-11`.
	month: str,
	payee: str,
	amount: Money,
}

/// Whether `date` has the form `2026-11-02`.
fn is_date(date: str) -> bool
{
	return re"^\d{4}-(0[1-9]|1[0-2])-(0[1-9]|[12]\d|3[01])\z".find(date) != none;
}

/// The three parts of `line` between its `;`, or `none` when it has fewer.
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
	let date = text.trim(parts.0);
	if !is_date(date) {
		fail f"`{date}` is no date, write it as in 2026-11-02";
	}
	let amount = try Money.parse(text.trim(parts.2));
	return Entry { month: date[0..7], payee: text.trim(parts.1), amount: amount };
}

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
		let entry = parse_entry("2026-11-02; Green Grocer ;-42.50") catch fatal;
		assert(entry.month == "2026-11");
		assert(entry.payee == "Green Grocer");
		assert(entry.amount.cents == -4250);
	}

	fn refuses_bad_lines()
	{
		for line in ["2026-11-02;Grocer", "2.11.2026;Grocer;-1.00", "2026-13-02;Grocer;-1.00", "2026-11-02;Grocer;one"] {
			let refused = refuses(line);
			assert(refused);
		}
	}
}
```

This is `src/com/example/spend/rules.anti`:

```anti not-built
//! The rules that give a payee its category.

import anti.collection.{List};
import anti.text;
import com.example.spend.lines;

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
		let second = first_match(rules, "Green Fingers") ?? "none";
		assert(second == "garden");
		let missing = first_match(rules, "Kiosk 21");
		assert(missing == none);
	}

	fn a_rule_has_two_sides()
	{
		let rule = parse_rule("City Power = home") catch fatal;
		assert(rule.part == "City Power");
		assert(rule.category == "home");
	}
}
```

### What the stages have in common

- Each stage began with a program that worked, and ended with one.
- The order was: make it work, make it right, make it easy to change, and only then make it fast.
- The parts that hold rules, such as `Money.parse` and `first_match`, touch no file and no screen. So the tests came at no extra cost.
- Three mistakes were found by three different helpers: a test, the compiler and the memory checks. None of them replaces the other two.

### What to try next

- Add an option `--category food` that lists the entries of one category. Which module should filter?
- Many banks write `-42,50`. Let `Money.parse` take a comma as well, and write the test first.
- Read more than one statement in one run. `Report` is ready for it. How long does each `Statement` have to live, and where do you keep them? [Chapter 26]({{% relref "26-choosing-memory" %}}) helps with the answer.
