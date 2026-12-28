# Changelog

One entry per released version, the newest first. The release script reads
the entry of `tools/version` and refuses a release without one. The body of
the entry becomes the text of the GitHub release. An entry marked
"unreleased" is a draft, and takes its date before the release.

## 0.3.0 - unreleased

A smaller language. Most programs written for 0.2.0 need changes before
they compile, and the compiler names the place of nearly every one.
Library files of 0.2.0 are refused, so compile every library again.

Five changes give no message, so look for them first:

- `=` into an `own` field no longer deletes the old value. Delete it before.
- A `List`, a `Map` and a `Set` no longer own what their pointers lead to.
  `delete_all` empties one and deletes that too.
- `a == b` on two class values asks whether they are one object. It compared
  the fields. To compare them, write `operator fn eq(self, o: *T) -> bool`
  in the class.
- `between(low, high)` of `anti.random` can give `high`. It stopped one
  below.
- A `defer` no longer changes a struct, a tuple or a text that `return` gives.
  `return p;` reads the whole of `p` before the deferred statements run.

What is gone, and what to write in its place:

| 0.2.0 | Now |
|---|---|
| `own` on a parameter or local, `lent`, moves, `dup`, `take`, `destroy` | Pass `*T`. The program calls `delete` once for each `alloc` |
| `Shared<T>` | One owner deletes the object, and the others hold a pointer |
| `alloc(T, n)`, `free(p)` | `alloc [n]T`, `delete(p)` |
| `snapshot fn`, `own fn`, a function literal in a local or field | A named function, or an object of a class that implements an interface |
| `variant` and a `switch` on one | An `enum` beside the fields, or classes and `as?` |
| `protected`, `internal`, `final` | `pub`, or nothing. A private member is visible in its whole module |
| `singleton class`, `static` fields | `let config: ?*Config = none;` at module level, which `main` fills |
| A type inside a class, `use name: T` | A private type of the module, a field |
| `p is *T`, `p as *T` down a chain | `p as? *T`, which gives `none` for another class |
| `let n = f() catch none;` | `let n = f() catch e { ok = false; yield 0; };` |
| `try { }` around a block | A function that may fail, with one `catch` at its call |
| `undo` | `defer` with a flag |
| `do { } while c;` | `while true do { ... if !c { break; } }` |
| `fallthrough` | One arm for both, `1, 2 => f(),`, or a function that both arms call |
| `p?.x`, `x in lo..hi` | `if let q = p { }`, `lo <= x && x < hi` |
| `parallel data by 4 -> f`, `dispatch x -> f()`, `join(job)` | `thread.parallel(data, 4, f)`, `thread.start(f, x)`, `job.join()` |
| `Mutex` and `sync`, `chan`, `atomic`, `synchronized class`, `concurrent class` | `Locked<T>`, `Channel<T>` and `Atomic<T>` of `anti.thread` |
| `line.matches(re"...")`, groups as fields | `re"...".find(line)`, `m.group("year")` |
| Arithmetic operators on a class | The same operators on a struct |
| `uint`, `float`, `c_int` | `u64`, `f64`, `c.int` of `anti.c` |

Rarer things went without a direct replacement. In the language they are
allocators, `select`, simd structs, `f16`, `<<%`, saturating operators,
`mul_high` and the flags form. So are bound functions such as `c.area`,
`constraint` and `type` aliases, `export class`, hooks, injection, plugins
and `fixtures`. `here` is an ordinary name now. `Object` has no `equals`,
`copy` and `serialize`. `ByteRegex` and `patch` are gone.

The modules `anti.config`, `anti.debug`, `anti.error`, `anti.log`,
`anti.plugin`, `anti.reflect`, `anti.runtime`, `anti.simd`, `anti.toml`
and `anti.trace` are gone. `SystemError` stands in `anti.os`. Of the
collections, `List`, `Map` and `Set` stay, all in `anti.collection`.

The tools lose the options `--profile-generate`, `--profile-use`,
`--bundle-runtime`, `--soname`, `--checks`, `--asserts`, `--trace`,
`--closed` and `--lto thin`. `anti doc --dev` and the file of
`--anti.conf` are gone as well.

What is written differently:

- A class value stays where it is made. It is no argument, no result and no
  element of a `List`. Pass `&x`, and write `List<*Enemy>`.
- A parameter that a function stores is marked `keep`. The compiler refuses
  to store any other.
- A class with a `construct` is made by `T(args)` alone, and a class without
  one by `T { }`. `List<int>.new()` becomes `List<int> { }`.
- A call that can fail stands alone, in a `let`, after `=` or after
  `return`. Bind its result before you use it in a larger expression.
- An interface is declared with `interface` and holds functions alone. A
  class names it in its header, and fills it with `pub fn`.
- `f"..."` allocates nothing and stands as an argument alone. `text.format`
  gives a `str` that the program deletes.
- A function called as `r.area()` stands in the body of the struct.
- A file is read and closed by its own functions, as `f.close()`.
- `anti run` and `anti test` look for memory errors and leaks. A report ends
  the program with status 1, and the program runs slower.
  `--no-memory-checks` turns them off.
- A `List`, a `Map` or a `Set` of an enum prints the names of the values. It
  printed the numbers.
- `anti symbols` takes the directory of the project in place of `--conf`.
- The JSON of an object names its class under `$type`, which was `type`.
- A pattern with the setting `(*ANY)` or `(*ANYCRLF)` is refused. The message
  says what to write instead.
- The warning `pattern-verb` stands at an `(*ACCEPT)` or a `(*THEN)` in a
  pattern where PCRE2 may give a wrong match. A release build refuses it,
  unless `allow(pattern-verb, "reason")` stands before it.
- An `export fn` cannot take the name of a C function that the runtime or a
  linked library calls.
- A name in the C header that is a reserved word of C23 or C++20, such as
  `requires`, gets a `_` at its end.

A 0.2.0 program with a shape class, an interface and a list looks like
this now:

```anti
import anti.collection.{List, delete_all};
import anti.io;
import anti.text;

interface Shape
{
	fn area(self) -> f64;
}

class Circle implements Shape
{
	r: f64,

	fn construct(self, r: f64) may fail
	{
		if r <= 0.0 { fail "a circle needs a radius"; }
		self.r = r;
	}

	pub fn area(self) -> f64 { return 3.14 * self.r * self.r; }
}

fn main() -> int
{
	let shapes = List<*Shape> { };
	let circle = alloc Circle(2.0) catch fatal;
	shapes.push(circle);
	for s in shapes {
		io.println(f"area {s.area():.2f}");
	}
	delete_all(&shapes);

	let label = text.format(f"{shapes.len()} left");
	io.println(label);
	delete(label);
	return 0;
}
```

What is new:

- `anti.graphics` draws in a window and `anti.audio` plays sounds and music.
  Both stay silent and off the screen under `anti test`.
- A `graphics.Call` holds the thickness of a line and the second colour of a gradient,
  so a test can read them.
- Sprites from an image file: a whole image, a part or a cell of a sheet, also
  mirrored. A turned cell almost never shows the cell beside it.
  `Texture.load_indexed` makes one index of the palette transparent and
  `Texture.load_keyed` one colour.
- `Texture.make` gives an empty image, and `paint` draws into it with the functions of
  a frame. The image is then drawn as any other, with smooth edges where the window has
  `msaa`. `graphics.painted()` gives a test the
  calls that painted.
- `json.write` and `json.read` take a struct as well as a class, each in one
  call.
- `anti.thread` holds `parallel`, `start`, `Atomic`, `Locked` and `Channel`,
  and the compiler refuses to send a worker what two threads may not share.
- `anti.math` gives the same bits on every target.
- `fs.make_dir` and `fs.remove_dir` of `anti.fs`. `fs.remove` takes a file
  alone, where it removed an empty directory on macOS and Linux.
- A variable at module level, with `let`.
- A struct has functions, constants and defaults for its fields, and
  implements interfaces.
- A field that is an array takes the default of each element.
- The table `[c]` of `anti.toml` names C files of the project. `anti build`,
  `anti run` and `anti test` compile them with the C compiler that the table
  names. They also link the objects and archives that it lists.
- The compiler refuses more pointers that would outlive what they point to.
  It follows what a function stores of its arguments, also across modules.
- A dev build that stops on a failed check names the function, the file and
  the line of each call.
- `antic --dev` links the standard library as it stands in the package, so
  nothing has to be compiled for it first.
- The programmer's manual is new. It explains every feature, what it costs
  and how to design a program in Anti.
- The directory `examples/` of the repository holds four complete programs.
  They are a moving tree, a walking figure with scenery that scrolls, a night
  sky and a small paint program.

This program shares a count between two threads, and saves and loads an enemy:

```anti
import anti.io;
import anti.json;
import anti.mem;
import anti.text;
import anti.thread;

struct Enemy
{
	hp: int = 10,
	name: str = "",
}

worker fn count(hits: *thread.Atomic<int>) -> int
{
	for 0..500 { hits.add(1); }
	return 500;
}

fn main() -> int
{
	let hits = alloc thread.Atomic<int> { };
	let job = thread.start(count, hits);
	hits.add(1);
	job.join();
	io.println(f"{hits.load()} hits");
	delete(hits);

	let out = text.Builder { };
	let enemy = Enemy { name: "Bob" };
	json.write(&out, &enemy);
	let texts = mem.Arena { };
	let bob = json.read<Enemy>(out.text(), &texts) catch fatal;
	io.println(f"{bob.name} has {bob.hp}");
	delete(bob);
	return 0;
}
```

Known faults:

- PCRE2 gives a wrong match for some rare patterns with `(*ACCEPT)`,
  `(*THEN)` or `(*PRUNE)`. The warning `pattern-verb` covers the first two in
  a literal. There is no warning for `(*PRUNE)`, for `regex.compile` or for a
  literal of about 9,500 letters or more.
- A second window keeps `highdpi` and `msaa` of the first one, also where it
  turns them off. raylib has no way to take them back.
- The compiler does not find every pointer that outlives its object. One
  case is a reference that a loop over an iterator of your own gives, and
  that a function then stores. Chapter 11 of the manual lists the cases.
  Chapter 13 lists those of a value behind a `Locked`.

## 0.2.0 - 2026-10-10

The second release of Anti. Every package is complete on its own, and a
user builds programs for all six targets from any one of them with the
network off.

- The back end translates the IR into LLVM IR text, and opt and llc of
  the pinned release write the object for all six targets. A release
  build links the program and the runtime as bitcode through full LTO,
  and `--lto none` links objects. An atomic operation is an LLVM atomic
  instruction, `-> never` ends a path, and `--profile-generate` and
  `--profile-use` build with the profile of a run.
- `may fail` and `fail`. A function declared `may fail` returns its error
  on a channel of its own, `try` forwards it, `undo` runs on the fail
  path and `catch` binds it. The first `fail` records the origin of an
  error, and a dev build adds the stack trace. `here` and default
  parameter values.
- `?T` of any type, tuples, nested types, sum types with `variant` and
  `switch`, `f16`, `fallthrough`, `switch` on a `str`, `x in lo..hi`,
  `p ?? q` and `p?.x`.
- `f"..."` and `rf"..."` with their format specifications, the string
  prefixes, `re"..."` pattern literals over PCRE2, and the methods of
  `str` and `[]byte` that take one.
- The wrapping operators `+% -% *% <<%`, the saturating operators
  `+| -| *|`, `mul_high` and the flags form `let (result, flags) = e;`.
- Generics: type parameters on functions, structs, classes, variants and
  interfaces, constraints, one compiled copy per use, and generics in
  library files and in the C header. With them hashing and order, the
  default `==`, the hooks `iter`, `next`, `index` and `set_index`,
  `for x in &e`, direct imports, and ownership at a call with lending.
- Anonymous functions, closures and `snapshot fn`.
- Locking and channels: `Mutex`, `sync m { }`, `chan T(n)`, `send`,
  `recv` and `select`. `synchronized class` and `concurrent class`, with
  the safety check of unguarded fields.
- Simd structs, whose operators compile to the vector instructions of
  the native width.
- Hooks and tracing, injection, the six standard interfaces, plugins
  with `provides` and `anti.plugin`, interface versioning, and the
  runtime configuration of `--anti.conf`.
- Every warning carries a stable name, `allow` and `unchecked` silence
  one with a reason, and a release build refuses every warning.
- The collections of `anti.collection`: `List`, `Deque`, `Ring`, `Grid`,
  `Map`, `HashMap`, `Set`, `HashSet`, `BitSet`, `SortedMap`,
  `SortedSet`, `Pool`, `Tree` and `PriorityQueue`, and their thread-safe
  forms. `--memory-checks` calls the checks of AddressSanitizer at every
  load and store.
- The standard library gains `anti.lang` as its root, `anti.fs`,
  `anti.config`, `anti.debug`, `anti.mem` with `Allocator`,
  `anti.runtime`, `anti.simd`, `anti.trace`, `anti.plugin` and
  `anti.regex`.
- `anti` holds `new`, `build`, `run`, `check`, `fmt`, `doc`, `bind`,
  `symbols` and `license` beside `sdk export`, `sdk import` and `test`.
  `anti build` reads `anti.toml`, resolves the dependencies into
  `anti.lock` and writes `NOTICE.txt` beside a program.
- The native libraries PCRE2, SQLite, Mbed TLS, miniaudio and raylib
  build for all six targets, and their headers stand in `include/` of
  the package. mimalloc is the allocator of every program of musl.
- Every package holds the pinned LLVM tools of its host in `bin/` and
  the runtime of all six targets with its bitcode. With them stand the
  native libraries, the sysroots of all six targets and
  `licenses/sources.txt`. The Windows
  sysroot is mingw-w64, and a Windows program links against no CRT or
  SDK library of Microsoft. The installers download the package, check
  its signature and its digest, unpack it and run nothing else. Step 5
  of a release checks an install on each VM with the network off.
- Every tool a build runs comes from the pinned release of
  `anti-lang/llvm-tools`, on every host. A Mac links with the pinned
  ld64.lld against the pinned Apple SDK. Anti runs no CI.

## 0.1.0 - 2026-09-20

The first release of Anti.

- The compiler lexes, parses and type-checks Anti across modules, and its
  IR holds no sizes. The back end lays out types per target and writes
  assembly for the six targets, which llvm-mc assembles and lld links.
- The object model: classes, interfaces as inline sub-objects with thunks,
  four visibility levels, `construct` and `destruct`, operators, singletons,
  the error forms and reflection over descriptors.
- `worker fn`, `parallel` and `dispatch` on all six targets.
- The standard library holds `anti.io`, `anti.text`, `anti.license`,
  `anti.error`, `anti.time`, `anti.os`, `anti.reflect`, `anti.random`,
  `anti.collection`, `anti.toml`, `anti.args`, `anti.json` and `anti.log`.
- `antic -g` writes the line of every statement, and lldb and gdb stop by
  file and line and print a backtrace of Anti function names.
- The processor levels of `--cpu`, with one runtime per level in the
  archive and a check at the start of every program.
- `anti` holds `sdk export`, `sdk import` and `test`.
- Six packages, one per host, with the installers of the two shells. The
  packages, the symbols archives and `SHA256SUMS` are assets of the GitHub
  release of the tag. anti-lang.com serves the installers, the downloads
  page, `SHA256SUMS.sig` and the public key, and no binary. A forged
  release needs both hosts.
