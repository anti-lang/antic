---
title: "Hooks"
description: "Hooks and tracing, injection, runtime configuration, and what --no-hooks and --no-trace remove."
summary: "The nine hooks of `anti.lang.Object` and the tracing built on them, injection and the standard interfaces, the runtime configuration, and what `--no-hooks` and `--no-trace` remove, each with how antic builds it and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-10-26T12:00:00+01:00
draft: true
weight: 150
tags: [compilers, programming-languages]
keywords: [hooks, tracing, dependency injection, runtime configuration, no-hooks, no-trace]
---

A hook is a function of every class that the compiler calls at a fixed moment in the life of an object. A hook site is one call of the runtime, in every build, and `--no-hooks` removes it. Tracing adds two such calls around a function. Injection is one load and one indirect call per object made.

## Hooks

### What you know

Java has `finalize` and `Cleaner` for the end of an object, and agents that rewrite bytecode for everything else. C++ has the constructor and the destructor, and a program that wants to count its objects writes the counting into each class. C has neither, and instruments by hand or with a tool that wraps `malloc`.

### The feature

`anti.lang.Object`, the root of every class, declares nine hooks with empty bodies. A class replaces one with `concrete fn`.

| Hook | Signature in a class | When it runs | Built in |
|---|---|---|---|
| `created` | `concrete fn created(self)` | after the object is made and its `construct` has run | every build |
| `destroyed` | `concrete fn destroyed(self)` | first in the teardown of the object | every build |
| `copied` | `concrete fn copied(self, from: *Object)` | on the copy, after `dup` | every build |
| `dispatched` | `concrete fn dispatched(self)` | after `dispatch` gave the object to the pool | every build |
| `joined` | `concrete fn joined(self)` | after `join` of the job of the object | every build |
| `enter` | `concrete fn enter(self, name: str)` | first in a traced function | under tracing |
| `leave` | `concrete fn leave(self, name: str)` | at every exit of a traced function | under tracing |
| `failed` | `concrete fn failed(self, name: str, e: *lang.Error)` | before `leave`, on an exit with an error | under tracing |
| `changed` | `concrete fn changed(self, field: *FieldDescriptor)` | after a write to a field | under `--trace writes` |

The next section describes tracing and the last four hooks. This section describes the five that every build compiles.

The rules of the five:

- `created` runs for an object on the heap and for a class value in a variable. A `construct` that fails leaves no object and runs no `created`.
- `dup` runs `copied` on the new object and no `created`. A plain copy of a class value, `let b = a;`, runs no hook.
- `destroyed` runs where a teardown runs: at `delete`, and at the end of the block of a value whose class has a `destruct`, owns something or replaces `destroyed`. A class that replaces it therefore has a teardown and follows the value rules of a class that owns something: `let b = a;` is refused and `dup` copies.
- `dispatched` runs on the thread that wrote `dispatch`, also when the object is in flight and the job is empty. `joined` runs on the thread that wrote `join`.
- A hook is an ordinary function. It runs on the thread of its site, and a hook of an object that two threads use needs the care any shared function needs.

`--no-hooks` drops every site from a build, so no hook of any class runs.

```anti
//! name: hooks
import anti.io;
import anti.text;

class Texture
{
	pub id: int = 0,

	pub static atomic live: int = 0;
	pub static atomic copies: int = 0;
	pub static atomic flights: int = 0;

	concrete fn created(self)
	{
		Texture.live.add(1);
	}

	concrete fn destroyed(self)
	{
		Texture.live.sub(1);
	}

	concrete fn copied(self, from: *Object)
	{
		Texture.live.add(1);
		Texture.copies.add(1);
	}

	concrete fn dispatched(self)
	{
		Texture.flights.add(1);
	}

	concrete fn joined(self)
	{
		Texture.flights.sub(1);
	}
}

export class Plain
{
	pub id: int = 0,
}

worker fn load(t: *Texture) -> int
{
	return t.id;
}

export fn make(id: int) -> *Plain
{
	return alloc Plain { id: id };
}

export fn drop(own p: *Plain)
{
	delete(p);
}

fn show(what: str)
{
	let line = f"{what}: live {Texture.live.load()}, copies {Texture.copies.load()}, in flight {Texture.flights.load()}";
	io.println(line);
	free(line.ptr);
}

fn main() -> int
{
	let a = alloc Texture { id: 1 };
	show("alloc");
	let b = dup(a);
	show("dup");
	{
		let local = Texture { id: 3 };
		show("a value in a block");
	}
	show("after the block");
	let job = dispatch a -> load;
	show("dispatch");
	let id = join(job);
	show("join");
	delete(b);
	delete(a);
	show("delete");
	let p = make(id);
	drop(p);
	let line = f"sizes: Texture {size_of(Texture)}, Plain {size_of(Plain)}";
	io.println(line);
	free(line.ptr);
	return 0;
}
```

```text output
alloc: live 1, copies 0, in flight 0
dup: live 2, copies 1, in flight 0
a value in a block: live 3, copies 1, in flight 0
after the block: live 2, copies 1, in flight 0
dispatch: live 2, copies 1, in flight 1
join: live 2, copies 1, in flight 0
delete: live 0, copies 1, in flight 0
sizes: Texture 16, Plain 16
```

A count of live objects adds `copied` to `created`, since the copy of `dup` runs `copied` and no `created`. The stock `LeakTracker` of the next section counts the same way. The value in the block is destroyed at its end, because `Texture` replaces `destroyed` and so has a teardown.

The five hooks add no field: a `Texture` with five hooks is 16 bytes, as a `Plain` with none.

The checker refuses each of the following.

```anti refused
//! error: `concrete fn created` takes 1 parameter besides `self`, and `Object.created` takes 0
class Texture
{
	pub id: int = 0,

	concrete fn created(self, extra: int) { }
}
```

```anti refused
//! error: `Texture.created` replaces `Object.created` and needs `concrete`
class Texture
{
	pub id: int = 0,

	fn created(self) { }
}
```

```anti refused
//! error: `Texture.made` is `concrete` and replaces nothing
class Texture
{
	pub id: int = 0,

	concrete fn made(self) { }
}
```

```anti refused
//! error: a struct holds fields alone, and a function belongs to a class
struct Pixel
{
	r: u8,

	concrete fn created(self) { }
}
```

### How antic builds it

The table of every class holds its descriptor at entry 0 and the seven functions of the root at entries 1 to 7. The nine hooks are entries 8 to 16. A class that replaces no hook has the address of the root's empty function in each of the nine.

A site is one call of `anti_rt_hook` with the object and the number of the hook: 0 for `created`, 1 for `destroyed`, 3 for `dispatched`. `copied` has a call of its own, `anti_rt_hook_copied`, which also takes the object the copy was made from. The module below is `make` of the example after opt.

```llvm excerpt=hooks target=linux-x86_64 mode=release
define internal noundef nonnull ptr @make(i64 noundef %p0)
b0:
  %v0 = tail call dereferenceable_or_null(16) ptr @malloc(i64 16)
...
b2:
  store ptr @anti_Plain_vtable, ptr %v0, align 8
  %v9 = getelementptr i8, ptr %v0, i64 8
  store i64 %p0, ptr %v9, align 8
  tail call void @anti_rt_hook(ptr nonnull %v0, i64 0)
  ret ptr %v0
```

- The two `store` lines write the table pointer and `id`.
- `anti_rt_hook` with 0 is the site of `created`. `Plain` declares no hook, and the call stands there all the same. The compiler does not know at this site whether a handler is installed, so it writes no test of its own.

The same function built with `--no-hooks` ends after the stores.

```llvm excerpt=hooks target=linux-x86_64 mode=release option=no-hooks
b2:
  store ptr @anti_Plain_vtable, ptr %v0, align 8
  %v9 = getelementptr i8, ptr %v0, i64 8
  store i64 %p0, ptr %v9, align 8
  ret ptr %v0
```

`delete(p)` calls `anti_rt_delete`, which calls the teardown of the class through its table. The teardown of `Plain` holds the site of `destroyed` and nothing else.

```llvm excerpt=hooks target=linux-x86_64 mode=release
define internal void @hooks.Plain.destroy(
b0:
  tail call void @anti_rt_hook(ptr %p0, i64 1)
  ret void
```

`anti_rt_hook` does the following, in this order.

1. It loads the installed handler, one word of the runtime, with an atomic load. With a handler installed it loads the handler's table and the entry of the hook in it.
2. It loads the table pointer of the object and entry 8 plus the hook number from the table. It compares the entry with the root's empty function.
3. It calls the handler's function when a handler is installed.
4. It calls the object's own hook when the compare found one.

The site of `joined` is in the runtime, since a job holds no type of its object. `join` therefore calls `anti_rt_join_hooked`, and under `--no-hooks` the plain `anti_rt_join`.

arm64 has the same call with the object in `x0` and the number in `x1`.

Where it lives: `lower_hook_object` and `lower_hook_copied` of `src/antic/lower_hook.c`, `sema_root_fns` of `src/antic/sema_class.c`, `enum anti_hook` of `src/rt/object.h`, and `anti_rt_hook` of `src/rt/hooks.c`.

### What it costs

The costs are the same in dev and in release.

| Cost | Count |
|---|---|
| Bytes per object | 0 |
| Bytes per class | 9 table entries of 8 bytes |
| A site | one call of the runtime |
| Inside the call, nothing attached | one atomic load, two loads and one compare |
| Inside the call, a handler installed | the same, two loads of the handler's table and entry, and one indirect call |
| Inside the call, a hook of the class | the same, and one indirect call |
| Allocations and locks | 0 |
| Sites per object | one `created` and one `destroyed` at most, one `copied` per `dup`, one `dispatched` and one `joined` per job |
| With `--no-hooks` | 0 sites, 0 calls |

`--no-hooks` gives up the five hooks of every class of the program, every `TraceHandler` and the stock handlers of `anti.trace`.

The excerpts show the module before the link. The LTO of a release link may inline `anti_rt_hook` into a site, as [chapter 2]({{% relref "02-how-antic-works" %}}) describes.

The program `hooks` of `tests/bench` measures a site in a linked release program. Each of its 20 million turns allocates an object of a traced class, calls one function of it and deletes it, so a turn passes the sites of `created` and `destroyed`. A build with `--trace` adds the two trace points of the function, which the next section describes. `trace.start()` at the start installs the handlers that the runtime key `trace` names, so the file of `ANTI_CONF` attaches the stock `LeakTracker` for a run. Its `created` and `destroyed` each add to an atomic field, and its `enter` and `leave` are empty. The C twin is the same loop with `malloc`, a call and `free`.

| Build and run | Time | Against the row it names | Per turn |
|---|---:|---|---:|
| The C twin | 301.9 ms | | |
| `--no-hooks` | 329.7 ms | | |
| Plain release, nothing attached | 382.0 ms | 52.3 ms above `--no-hooks`: two hook sites | 2.6 ns |
| Plain release, `LeakTracker` attached | 395.1 ms | 13.1 ms above nothing attached: two calls of the handler | 0.7 ns |
| `--trace`, nothing attached | 437.2 ms | 55.2 ms above the plain release: two trace points | 2.8 ns |
| `--trace`, `LeakTracker` attached | 457.4 ms | 20.2 ms above `--trace`: four calls of the handler | 1.0 ns |

| Condition | Value |
|---|---|
| Machine | Apple M4 Pro, 14 cores, 64 GB, macOS 26.6.2 |
| Target | macos-arm64, at `armv8.5` |
| Commit | `d3565676` |
| Mode | release, linked with full LTO. The C twin is built by the pinned clang at `-O2` |
| Command, the plain row | `cmake --build build/host --target bench` |
| Command, the other rows | `cmake -DOPTIONS=<option> -P tests/runners/run_bench.cmake` with the other values of the `bench` target, and `ANTI_CONF` naming a file of `[runtime]` with `trace = "leaks"` for the rows with `LeakTracker` |
| Runs | the median of 5 runs of each build. A second set of the five builds gave 333.3, 379.0, 396.7, 439.5 and 454.1 ms |
| C twin | between 301.5 and 305.0 ms over the ten runs |
| Load | other jobs ran on the machine, at a load average between 5 and 15 on 14 cores |

A site with nothing attached costs about as much as the trace point of the next section. A handler adds less than the site itself, since the site loads and compares in either case. The column per turn is the difference divided by the 20 million turns.

A hook costs its site in every build, whether a class declares one or not. Three other forms do part of the same work.

| Form | Cost per object | What it gives up |
|---|---|---|
| A hook of the class | one call of the runtime per site, and the call of the hook | nothing |
| Code in `construct` and `destruct` | the code alone, no call of the runtime | `copied`, `dispatched` and `joined`, and every handler |
| A struct in place of a class | no table and no site: `alloc` of a struct calls `malloc` and nothing else | the hooks, the table and the rest of [chapter 9]({{% relref "09-classes" %}}) |
| `--no-hooks` on the whole program | 0 sites | every hook and every handler |

### Pitfalls

For a Java programmer:

- `destroyed` runs at a known place, the teardown, on the thread that runs it. It is no finalizer and never runs late.
- A hook of a class is a function of its table. A subclass replaces it again, and the hook of the base does not run unless the subclass calls it.

For a C programmer:

- A class value in a variable runs `created`. It runs `destroyed` only when its class has a teardown.
- The site is a call even when no class of the program declares a hook. `--no-hooks` is the one way to remove it.

For a C++ programmer:

- `copied` is no copy constructor. It runs after `dup` has made the copy, and a plain copy of a value runs nothing.
- A hook cannot veto. `created` runs after the object exists, and a `construct` that may fail is the form that refuses an object.
- A hook that allocates an object of a class runs `created` again. A hook that counts uses atomic fields and allocates nothing.

## Tracing

### What you know

Java profilers attach through JVM TI or rewrite bytecode at load, and the program pays when an agent is attached. C and C++ compile with `-finstrument-functions`, which calls two functions of the program around every function. Both are switched outside the source.

### The feature

Tracing is four more hooks, a mark that says which code calls them, and one handler that receives every hook of every object.

`trace` is a contextual word in two places.

| Written | Meaning |
|---|---|
| `trace class Renderer { }` | every `pub` function with `self` of the class is traced |
| `pub trace fn marked(self)` | the one function `marked` of a class is traced |

A traced function calls `enter` of its object first and `leave` at every exit: `return`, `fail`, the error a `try` forwards and the closing brace. An exit with an error calls `failed` before `leave`. The three receive the name of the function as a `str`, `module.Class.function`. The nine hooks themselves are never traced.

Marked code is compiled with its calls in a dev build and without them in a release build. Four options of antic decide otherwise.

| Option | Effect |
|---|---|
| `--trace` | marked code is traced, in any mode |
| `--no-trace` | marked code is not traced, in any mode |
| `--trace <pattern>` | a class the pattern names is traced as well: a class, its module path or a package above it |
| `--trace writes` | every write to a field of a traced class calls `changed`, apart from a `transient` field |

The build of the module that holds a function decides for that function. A library compiled without tracing stays untraced in a program built with `--trace`.

A write to a `transient` field calls no `changed` hook. `serialize` and the field list of reflection leave such a field out, so it is no part of the state a journal of changes records.

`anti.lang.TraceHandler` is an abstract class that declares the same nine hooks with the object after `self`. A class that inherits it is a handler, and it declares all nine. `lang.Trace.install(h)` stores one handler for the whole program, and `lang.Trace.install(none)` removes it.

Every hook site calls the installed handler and then the object's own hook. `leave` runs the two in the other order, so the handler and the hook of the object nest around the call. A class that replaced a hook does not silence the handler, and the handler does not replace the hook of the class.

`anti.trace` holds seven handlers.

| Handler | Reads | Keeps |
|---|---|---|
| `LeakTracker` | `created`, `copied`, `destroyed` | `made()`, `freed()`, `live()` |
| `Profiler` | `enter`, `leave` | calls and nanoseconds per function name, for 64 names |
| `CallLogger` | `enter`, `leave`, `failed` | a line per call, indented by depth |
| `ErrorMonitor` | `failed` | the count, and the code, message and function of the last failure |
| `ThreadMonitor` | `dispatched`, `joined` | jobs sent, taken, running and the peak |
| `ChangeJournal` | `changed` | the last 64 writes, as class and field |
| `Composite` | all nine | up to 8 handlers, called in order |

Each has `new()` and, apart from `Composite` and `CallLogger`, a `report()` that prints to standard error. A handler runs on the thread of each hook site, so its counts are atomic and a `Mutex` guards each of its tables. `trace.install("leaks,profile")` builds the handlers a text names and installs them. The names are `leaks`, `profile`, `calls`, `errors`, `threads` and `writes`. A name past the eighth of a list writes a line to standard error and is left out, as an unknown name is. `trace.start()` does the same with the runtime key `trace`, so `--anti.trace=leaks` chooses the handler when the program starts. The program makes the call, and no handler is installed without it.

```anti
//! name: traced
import anti.io;
import anti.text;
import anti.trace;

trace class Renderer
{
	pub frames: int = 0,

	pub fn draw(self, n: int) -> int
	{
		self.frames += n;
		return self.scale(self.frames);
	}

	pub fn check(self, n: int) -> int may fail
	{
		if n < 0 {
			fail "below zero";
		}
		return n;
	}

	fn scale(self, n: int) -> int
	{
		return n * 2;
	}
}

class Quiet
{
	pub n: int = 0,

	pub fn plain(self) -> int
	{
		return self.n;
	}

	pub trace fn marked(self) -> int
	{
		return self.n + 1;
	}
}

class Count inherits lang.TraceHandler
{
	pub atomic made: int = 0,
	pub atomic entered: int = 0,
	pub atomic left: int = 0,
	pub atomic failures: int = 0,
	pub atomic writes: int = 0,

	concrete fn created(self, o: *Object) { self.made.add(1); }
	concrete fn destroyed(self, o: *Object) { }
	concrete fn copied(self, o: *Object, from: *Object) { }
	concrete fn dispatched(self, o: *Object) { }
	concrete fn joined(self, o: *Object) { }
	concrete fn enter(self, o: *Object, name: str) { self.entered.add(1); }
	concrete fn leave(self, o: *Object, name: str) { self.left.add(1); }
	concrete fn failed(self, o: *Object, name: str, e: *lang.Error) { self.failures.add(1); }
	concrete fn changed(self, o: *Object, field: *FieldDescriptor) { self.writes.add(1); }
}

fn main() -> int
{
	let count = alloc Count { };
	lang.Trace.install(count);
	let r = alloc Renderer { };
	let q = alloc Quiet { };
	let total = r.draw(1) + r.draw(2) + q.plain() + q.marked();
	let bad = 0;
	r.check(-1) catch {
		bad = 1;
	};
	lang.Trace.install(none);
	let line = f"total {total}, bad {bad}";
	io.println(line);
	free(line.ptr);
	line = f"made {count.made.load()}, entered {count.entered.load()}, left {count.left.load()}, failed {count.failures.load()}, changed {count.writes.load()}";
	io.println(line);
	free(line.ptr);

	let leaks = trace.LeakTracker.new();
	lang.Trace.install(leaks);
	let extra = alloc Quiet { };
	let copy = dup(extra);
	delete(copy);
	lang.Trace.install(none);
	line = f"leaks: made {leaks.made()}, freed {leaks.freed()}, live {leaks.live()}";
	io.println(line);
	free(line.ptr);
	delete(extra);
	delete(leaks);
	delete(q);
	delete(r);
	delete(count);
	return 0;
}
```

```text output
total 9, bad 1
made 3, entered 0, left 0, failed 0, changed 0
leaks: made 2, freed 1, live 1
```

The test runs the release build, where marked code is not traced: `entered` is 0. The handler still receives `created` three times, for the `Renderer`, the `Quiet` and the error of `check`. The five hooks of the last section are in every build.

The same file built with other options prints another second line. Each line below is the output of that build.

| Build | Second line |
|---|---|
| `antic --trace` | `made 3, entered 4, left 4, failed 1, changed 0` |
| `antic --trace --trace writes` | `made 3, entered 4, left 4, failed 1, changed 2` |
| `anti run`, a dev build | `made 4, entered 4, left 4, failed 1, changed 0` |

The four calls are two of `draw`, one of `marked` and one of `check`. `scale` is private and `plain` is unmarked, so neither is traced. The two writes are `self.frames += n`. The dev build makes one object more, the stack trace of the error, which [chapter 6]({{% relref "06-errors" %}}) describes.

The checker refuses each of the following.

```anti refused
//! error: `Watch` lacks `concrete fn destroyed`
class Watch inherits lang.TraceHandler
{
	concrete fn created(self, o: *Object) { }
}
```

```anti refused
//! error: expected `?*TraceHandler`, found an integer literal
fn run()
{
	lang.Trace.install(5);
}
```

```anti refused
//! error: `trace` marks a class or a function of one
trace fn run() { }
```

### How antic builds it

A traced function holds one call of `anti_rt_hook_call` before its first statement and one as an exit action of a scope around its body. The module below is `draw` of the example built in release mode with `--trace`.

```llvm excerpt=traced target=linux-x86_64 mode=release option=trace
define internal noundef range(i64 0, -1) i64 @traced.Renderer.draw(ptr noundef nonnull dereferenceable(16) %p0, i64 noundef %p1)
b0:
  tail call void @anti_rt_hook_call(ptr nonnull %p0, i64 5, ptr nonnull @traced.60, i64 20)
  %v3 = getelementptr inbounds nuw i8, ptr %p0, i64 8
  %v5 = load i64, ptr %v3, align 8
  %v8 = add i64 %v5, %p1
  store i64 %v8, ptr %v3, align 8
  %v2.i = shl i64 %v8, 1
  tail call void @anti_rt_hook_call(ptr nonnull %p0, i64 6, ptr nonnull @traced.60, i64 20)
  ret i64 %v2.i
```

- The first call is `enter`, hook 5. It passes the object, and the name as a pointer and a length: the 20 bytes of `traced.Renderer.draw`, a constant of the read-only data.
- The four lines after it are the body. The private `scale` is inlined as the shift, with no call of its own.
- The second call is `leave`, hook 6, with the same name.

The release build without the option holds the body alone.

```llvm excerpt=traced target=linux-x86_64 mode=release
define internal noundef range(i64 0, -1) i64 @traced.Renderer.draw(
b0:
  %v1 = getelementptr inbounds nuw i8, ptr %p0, i64 8
  %v3 = load i64, ptr %v1, align 8
  %v6 = add i64 %v3, %p1
  store i64 %v6, ptr %v1, align 8
  %v2.i = shl i64 %v6, 1
  ret i64 %v2.i
```

A dev build holds the two calls, as the build with `--trace` does.

```llvm excerpt=traced target=linux-x86_64 mode=dev
define hidden noundef i64 @traced.Renderer.draw(ptr noundef nonnull dereferenceable(16) %p0, i64 noundef %p1) #0 {
...
  call void (ptr, i64, ptr, i64) @anti_rt_hook_call(
```

`anti_rt_hook_call` loads the handler and the entry of the object as `anti_rt_hook` does. For `enter` it calls the handler and then the hook of the object, and for `leave` the hook of the object and then the handler. `failed` is `anti_rt_hook_failed`, which also takes the error. `changed` is `anti_rt_hook_changed` after the store, with the record of the field from the descriptor of the class.

`leave` is an exit action and no call at each `return`, so every exit runs it. Its scope is opened around the body, so it runs after the locals of the body are torn down.

The handler is one word of the runtime, written and read atomically. `Trace.install` is a call of `anti_rt_trace_install`, which stores the pointer. The functions of a handler are entries 17 to 25 of its table, after the sixteen of the root.

The stock handlers allocate nothing inside a hook. Each table they keep is a field of the handler with a size fixed at compile time. The counts of `LeakTracker`, `CallLogger` and `ThreadMonitor` and the totals of `ErrorMonitor` and `ChangeJournal` are atomic fields. The tables of the `Profiler` and of the `ChangeJournal` and the last error of the `ErrorMonitor` stand under a `Mutex` of the handler, which each hook that reaches them takes with `sync`. `Composite` takes its `Mutex` in `add` alone. Its hooks read the atomic count and then the list without a lock.

Where it lives: `traced_function` of `src/antic/lower_function.c`, `lower_traced_class`, `lower_hook_call`, `lower_hook_failed` and `lower_hook_changed` of `src/antic/lower_hook.c`, `anti_rt_hook_call` and `anti_rt_trace_install` of `src/rt/hooks.c`, and `src/std/anti/trace.anti`.

### What it costs

| Cost | Marked code traced | Marked code not traced |
|---|---|---|
| Calls per call of a traced function | two of `anti_rt_hook_call`, and one of `anti_rt_hook_failed` on an exit with an error | 0 |
| Inside each call, nothing attached | one atomic load, two loads and one compare | 0 |
| Inside each call, a handler installed | the same, and one load and one indirect call | 0 |
| A write under `--trace writes` | one call of `anti_rt_hook_changed` per store to a field | 0 |
| Bytes in the program | the name of each traced function, once | 0 |
| Bytes per object | 0 | 0 |
| Allocations and locks | 0 | 0 |

Marked code is traced in a dev build and with `--trace`. It is not traced in a release build and with `--no-trace`.

The measurement of `tests/bench/hooks` in the section on hooks gives the time. Two trace points with nothing attached added 55.2 ms to 20 million calls, 2.8 ns per call. An attached `LeakTracker`, whose `enter` and `leave` are empty, added 20.2 ms for its four calls per turn.

The two calls of the runtime are opaque to the optimizer, and each receives the object. A store to a field of the object therefore stays before the call of `leave`, as the `store` of `draw` above does. `--no-trace` on a dev build gives the plain code back and gives up `enter`, `leave` and `failed` of every class.

`--no-hooks` removes these sites as well, with the five of the last section.

The `Profiler` takes its `Mutex` in `enter` and in `leave`. Inside it compares the name with each name it holds, up to 64, and reads the clock in the `enter` and the `leave` of the outermost call of each name.

Tracing is the form for code that a dev build or a test should watch and a release should not pay for. Two other forms watch a function.

| Form | Cost in a release build | What it reaches |
|---|---|---|
| `trace class` or `trace fn` | 0 calls, the sites are not compiled | every handler of the program, in a dev build or with `--trace` |
| A call of `anti.log` in the function | the call, in every build | the logger, at the level the program sets |
| `--profile-generate` of [chapter 21]({{% relref "21-performance" %}}) | none: the counters stand in the instrumented build alone | the counts of branches and calls that `--profile-use` reads |

### Pitfalls

For a Java programmer:

- Tracing is compiled in or out. No agent attaches to a running release build, and a handler installed there receives the five lifecycle hooks alone.
- One handler is installed at a time. A second `install` replaces the first, and `Composite` is the form for more than one.

For a C programmer:

- `trace class` traces the `pub` functions with `self`. A private function and a function without `self` are not traced unless `trace fn` marks them.
- A library keeps the tracing of its own build. `--trace` on the program does not reach the bodies of a library file.

For a C++ programmer:

- `leave` runs after the locals of the function are gone. A handler that reads the object in `leave` reads it after the teardowns of the body.
- The name a hook receives is a `str` into read-only data and lives as long as the program. The error `failed` receives is deleted when its `catch` ends, so a handler copies what it keeps.
- A handler runs on every thread that reaches a site, so a handler of the program counts with atomic fields. The tables of the stock `Profiler` are plain fields under a `Mutex`, which every `enter` and `leave` takes.

## Injection

### What you know

Java frameworks such as Spring and Guice fill annotated fields at run time by reflection, from a configuration read at start. C and C++ pass a pointer to an interface by hand, or choose an implementation at link time. The first costs a start-up scan, and the second writes the wiring into every constructor.

### The feature

A class marks a field `inject`, and the provider of the interface fills it when an object is made.

| Written | Meaning |
|---|---|
| `inject log: *Logger,` | the provider of `Logger` fills the field before `construct` runs |
| `inject final from: *Allocator,` | the same, and the runtime configuration may not replace the provider |

The type of the field is a pointer to an abstract class, the interface. The field takes no default and no `own`, and a literal of the class does not name it.

A provider is a function without parameters that gives a pointer of the interface. A build finds the provider of an interface in this order.

1. `--inject Interface=Provider` on the command line of antic. `anti build` and `anti test` pass one per line of the `[inject]` table of `anti.toml`, and `anti test` lays `[inject.test]` over it.
2. A static function `default` of the interface itself.

`Provider` is the path of a function of the program, or the path of a singleton, which names its `get`. The path of the `get` itself, `app.Console.get`, names the same function. An interface with neither is refused at the link, with a message that names the class and the field.

A path that names two functions of the program is refused. A singleton `console` of the module `app` and a module `app.console` that declares a function `get` give the path `app.console.get` two meanings.

```text
main.anti: error: the provider `com.example.app.console.get` of `com.example.app.Logger` names more than one function of the program
```

```toml
[inject]
"anti.log.Logger" = "net.example.ConsoleLogger"

[inject.test]
"anti.log.Logger" = "net.example.tests.FakeLogger"
```

One slot per interface holds the provider for the whole program. Every object asks the slot, so two objects that inject one interface receive what the same provider gives.

Six interfaces of the standard library carry a `default`, so a field of one needs no line in the manifest.

| Interface | Default implementation |
|---|---|
| `anti.log.Logger` | `SinkLogger` |
| `anti.time.Clock` | `SystemClock` |
| `anti.random.Source` | `SharedRandom` |
| `anti.fs.FileSystem` | `SystemFileSystem` |
| `anti.mem.Allocator` | `LibcAllocator` |
| `anti.config.Config` | `FileConfig` |

A program may assign an `inject` field after the object is made, as any pointer field.

```anti
//! name: wiring
import anti.io;
import anti.text;
import anti.mem;

abstract class Greeter
{
	abstract fn greeting(self) -> str;

	pub fn default() -> *Greeter
	{
		return Console.get();
	}
}

singleton class Console inherits Greeter
{
	concrete fn greeting(self) -> str
	{
		return "console";
	}
}

class Plain
{
	pub calls: int = 0,
}

class Service
{
	pub inject out: *Greeter,
	inject final from: *mem.Allocator,
	pub calls: int = 0,

	pub fn run(self) -> str
	{
		self.calls += 1;
		return self.out.greeting();
	}

	pub fn room(self, n: int) -> bool
	{
		let p = self.from.alloc(n, 8) else {
			return false;
		};
		self.from.free(p);
		return true;
	}
}

fn main() -> int
{
	let s = alloc Service { };
	let t = Service { calls: 5 };
	let line = f"greeting {s.run()}, room {s.room(64)}, same provider {s.out == t.out}";
	io.println(line);
	free(line.ptr);
	line = f"sizes: Plain {size_of(Plain)}, Service {size_of(Service)}";
	io.println(line);
	free(line.ptr);
	delete(s);
	return 0;
}
```

```text output
greeting console, room true, same provider true
sizes: Plain 16, Service 32
```

`Service` names neither `Console` nor `LibcAllocator`. `Greeter.default` gives the one `Console`, and `anti.mem.Allocator` carries its own default. Both objects hold the same `Greeter`, since both asked the same slot.

The compiler refuses each of the following. The first three are refused by the checker and the last two at the link.

```anti refused
//! error: `inject` needs a pointer to an abstract class, and `p` has type `*Plain`
class Plain { pub n: int = 0, }

class Service
{
	inject p: *Plain,
}
```

```anti refused
//! error: `out` is `inject`, so its provider fills it and it has no default
abstract class Greeter { abstract fn greeting(self) -> str; }

class Service
{
	inject out: *Greeter = none,
}
```

```anti refused
//! error: `out` is `inject`, and its provider fills it
abstract class Greeter
{
	abstract fn greeting(self) -> str;

	pub fn default() -> *Greeter { return Console.get(); }
}

singleton class Console inherits Greeter
{
	concrete fn greeting(self) -> str { return "console"; }
}

class Service
{
	pub inject out: *Greeter,
}

fn build(g: *Greeter) -> int
{
	let s = Service { out: g };
	return 0;
}
```

```anti refused
//! error: has no provider
abstract class Greeter { abstract fn greeting(self) -> str; }

singleton class Console inherits Greeter
{
	concrete fn greeting(self) -> str { return "console"; }
}

class Service
{
	inject out: *Greeter,
}

fn main() -> int
{
	let s = alloc Service { };
	delete(s);
	return 0;
}
```

```anti refused
//! error: the providers make a cycle
abstract class First
{
	abstract fn one(self) -> int;

	pub fn default() -> *First { return A.get(); }
}

abstract class Second
{
	abstract fn two(self) -> int;

	pub fn default() -> *Second { return B.get(); }
}

singleton class A inherits First
{
	inject other: *Second,

	concrete fn one(self) -> int { return 1; }
}

singleton class B inherits Second
{
	inject other: *First,

	concrete fn two(self) -> int { return 2; }
}

class Service
{
	inject first: *First,
}

fn main() -> int
{
	let s = alloc Service { };
	delete(s);
	return 0;
}
```

### How antic builds it

The slot is a global of the runtime module, one pointer, named `anti.rt.inject.` and the path of the interface. The pass over the whole program writes the provider into it at the link.

An `inject` field is filled where the defaults of the class are written: in a literal, and in the function that prepares an object for `construct`. The code loads the slot, calls the provider through it and stores the result into the field. Nothing writes a slot after the link, so a release build inlines the provider.

The field is an ordinary pointer after that. `self.out.greeting()` is the call through an interface of [chapter 9]({{% relref "09-classes" %}}), with no further load of the slot.

`get` of a singleton makes its object at the first call, with a `compare_swap`, and gives the same object after it.

The link checks the graph of the providers. It walks the direct calls of each provider and draws an edge to every interface whose slot they read. A cycle is refused. A call through a table is not followed, so the check misses a cycle through one.

Where it lives: the `inject` marks in `src/antic/parser_item.c`, the fill in the lowering of a literal, `whole_write_injections` and `resolve_provider` of `src/antic/whole_tables.c`, and the `[inject]` table in `src/anti/manifest.c`.

### What it costs

The costs are the same in dev and in release.

| Cost | Count |
|---|---|
| Bytes per `inject` field | 8, one pointer. `Service` is 32: the table pointer, two fields and `calls` |
| Bytes per interface | one slot of 8 bytes |
| Per object made | one load of the slot, one indirect call of the provider and one store, per `inject` field |
| Inside a provider that is `get` of a singleton | one atomic load, after the first call |
| A call through the field | the dispatch of an interface, as for any pointer to an abstract class |
| Allocations | 0 by the injection. The provider decides its own |

A class with three `inject` fields runs three providers for every object. A provider that builds a new object each time builds one per field and per object, and nothing frees it for the class.

### Pitfalls

For a Java programmer:

- The wiring is fixed when the program is linked. No container exists at run time, and no scope such as request or session.
- A provider returns what it wants, each time it is asked. A provider that gives one shared object is `get` of a singleton.

For a C programmer:

- The field is a plain pointer. The class does not own what it holds and never frees it.
- The slot is per interface, for the whole program. Two classes cannot have two providers of one interface.

For a C++ programmer:

- The provider runs before `construct`, for every object, also for one that `construct` then refuses.
- A value of the class in a variable runs the providers as an object on the heap does.
- An interface with no provider fails the link of the program, with a message. A library that injects compiles without one.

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
| `trace` | names of handlers | `trace.start()` of `anti.trace` |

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

Each reader asks at its own time. The pool reads `threads` when it starts, at the first `dispatch` or `parallel`, and a `parallel` without `by` reads it again for its count of chunks. `anti.log` reads `logger` when its default logger is built. `trace.start()` reads `trace` when the program calls it.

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
