---
title: "Runtime options"
description: "The options and the configuration file of the runtime of a program."
summary: "The options that the runtime of a program takes from its command line and from its configuration file, how the runtime reads them and what they cost."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-02T12:00:00+01:00
draft: true
weight: 150
tags: [compilers, programming-languages]
keywords: [runtime configuration, command line, options]
---

The runtime of a program reads options of its own before `main` runs.

## Runtime configuration

### What you know

Java reads `-D` properties and the environment, and each library adds a file of its own. A C or C++ program parses `argv` with `getopt` and calls `getenv`. The settings of the runtime of a language, such as the thread count of a pool, are scattered over environment variables.

### The feature

The runtime of a program has five keys, and three layers give a key its value.

| Key | Value | Read by |
|---|---|---|
| `backtrace` | `true` or `false` | the capture of the frames of an error, [chapter 6]({{% relref "06-errors" %}}) |
| `hash_seed` | a number | the hashing collections, [chapter 16]({{% relref "16-collections" %}}) |
| `logger` | a path | `anti.log`, the file of its sinks |
| `threads` | a count from 1 | the worker pool, [chapter 13]({{% relref "13-threads" %}}) |
| `trace` | a text | nothing |

The layers, the strongest first:

1. The command line of the program. `--anti.threads=4` sets the key `threads`. The runtime takes every argument that starts with `--anti.` before `main`, so `main` does not see it.
2. The configuration file. `--anti.conf=<path>` names it, or the environment variable `ANTI_CONF`, or a call of `rt.configure(path)` of `anti.runtime`.
3. The build. A key that no layer set has no value, and its reader keeps its own default.

The file is TOML with two parts.

```toml
include = ["base.toml"]

[runtime]
threads = 2
```

`include` names files that are read first, in order, relative to the file that names them. The including file wins per key. `[runtime]` holds the five keys.

Two more options are the runtime's own.

| Option | Effect |
|---|---|
| `--anti.help` | prints the options and ends the program |
| `--anti.inspect` | prints the value of each key with the layer it came from and ends |

`rt.get(key)` gives the effective value of a key as a `?str`, or `none` where no layer set it.

The runtime refuses each of the following with a message on standard error and the exit status 70.

- An option under `--anti.` that it does not know. The message lists the ones it has.
- A value a key does not take, such as `--anti.threads=many`.
- A key in the file outside `include` and `[runtime]`, and a key of `[runtime]` that is none of the five.
- A file that cannot be read, and a cycle of includes.

```anti
//! name: settings
import anti.io;
import anti.text;
import anti.runtime as rt;

fn show(key: str)
{
	let value = rt.get(key) ?? "(not set)";
	let line = f"{key}: {value}";
	io.println(line);
	free(line.ptr);
}

fn main() -> int
{
	show("threads");
	show("trace");
	show("backtrace");
	show("colour");
	let line = f"sizes: ?str {size_of(?str)}";
	io.println(line);
	free(line.ptr);
	return 0;
}
```

```text output
threads: (not set)
trace: (not set)
backtrace: (not set)
colour: (not set)
sizes: ?str 24
```

The test runs the program with no argument and no file, so no key has a value. `colour` is no key, and `rt.get` gives `none` for it as well.

The same program with two options prints the values the command line set.

```sh
./settings --anti.threads=4 --anti.trace=leaks
```

```text
threads: 4
trace: leaks
backtrace: (not set)
colour: (not set)
sizes: ?str 24
```

With the file `conf/app.toml` above, a `conf/base.toml` that sets `threads = 8` and `trace = "leaks"`, and one option, `--anti.inspect` prints where each value came from.

```sh
./settings --anti.conf=conf/app.toml --anti.threads=3 --anti.inspect
```

```text
anti runtime 0.2.0
backtrace =  (build)
hash_seed =  (build)
logger =  (build)
threads = 3 (command line)
trace = leaks (conf/base.toml)
```

`threads` is 3 from the command line, over the 2 of `app.toml` and the 8 of `base.toml`. `trace` comes from the included file, which the including file did not overrule.

### How antic builds it

The compiler builds nothing for the configuration. It is code of the runtime that runs before `main`, in every program.

The start of the runtime walks the arguments once. An argument that does not start with `--anti.` moves down into the slice `main` receives. Each other one goes to the table of the keys with its name and the text after the first `=`. The file of `--anti.conf` or of `ANTI_CONF` is read after the walk, with the TOML reader of the runtime, the includes depth first.

The table holds one entry per key: the value, the layer that set it and the file of a value from a file. A write is dropped when the entry already stands at a stronger layer. Two writes of the file layer overwrite each other, so a later include wins over an earlier one and the including file over both.

`rt.get` is a call of `anti_rt_conf_get`. It takes one lock of the runtime, finds the key by comparing its name with the five, and gives the text of the value.

```llvm excerpt=settings target=linux-x86_64 mode=release
  %v9.i = tail call { i64, i64 } @anti_rt_conf_get(ptr %0, i64 range(i64 5, 10) %p0.1)
```

The line stands in `show` of the example, with `rt.get` inlined. The call passes the key as a pointer and a length and returns the value as a `str` in two registers. `range(i64 5, 10)` is what opt knows of the length: the four keys of the example have 5 to 9 bytes. The text of the value belongs to the runtime and stays valid until the program ends.

Each reader asks at its own time. The pool reads `threads` when it starts, at the first `dispatch` or `parallel`, and a `parallel` without `by` reads it again for its count of chunks. `anti.log` reads `logger` when its default logger is built.

Where it lives: `src/rt/start.c` for the walk of the arguments, `src/rt/conf.c` for the table, the file and `--anti.inspect`, `src/rt/toml.c` for the reader, and `src/std/anti/runtime.anti`.

### What it costs

The costs are the same in dev and in release.

| Cost | Count |
|---|---|
| At the start of every program | one walk of the arguments, and one read of the environment for `ANTI_CONF` |
| With a file | one read and one parse per file, includes among them |
| `rt.get(key)` | one call of the runtime, one lock, up to five comparisons of text |
| A reader of a key | one such call, when it starts. One per call of a `parallel` without `by` |
| Bytes in the program | the table of five keys, the option texts and the TOML reader, in every program |
| Checks | every option and every key of a file, when the program starts |

No option of antic builds a program without the configuration.

The keys configure the runtime alone, and each reader but `parallel` reads its key once. A program that asks for a key in a loop pays one call, one lock and up to five comparisons of text per turn. It reads the key once into a local. The settings of a program's own go through the modules of the standard library: `anti.args` for its command line and `anti.config` for a file of its own. A setting that never changes after the build is a constant, which costs nothing at run time.

### Pitfalls

For a Java programmer:

- A key has one name in every layer. `threads` is `--anti.threads` on the command line and `threads` under `[runtime]`, and no environment variable per key exists.
- An unknown key is an error at the start. A mistyped key does not pass silently.

For a C programmer:

- `main` never sees an `--anti.` argument. A program cannot define an option of its own under that prefix.
- `rt.configure` after the pool has started does not change the pool. Each reader reads its key once.

For a C++ programmer:

- `ANTI_CONF` is the one environment variable the runtime reads. Every other setting is a key.
- The command line wins over the file, also for a file that `rt.configure` reads later in the run.
