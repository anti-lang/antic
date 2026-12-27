---
title: "The standard library"
description: "Every module of the standard library of Anti with its functions, and the chapter that uses each."
date: 2026-09-13T22:32:00+02:00
lastmod: 2026-12-23T12:00:00+01:00
draft: true
weight: 260
---

The standard library is the modules under the path `anti.`. They come with every package, for every target, and a program needs nothing but the `import` line. The library has the 0BSD licence, which asks for no notice.

This page lists each module with its functions in one line each. The [programmer's manual]({{% relref "/developers-guide" %}}) shows them at work, and `anti doc` writes the full text of a module.

| Module | For | Shown in |
|---|---|---|
| [`anti.io`](#antiio) | the standard input, output and error | [chapter 1]({{% relref "/developers-guide/01-getting-started" %}}) |
| [`anti.text`](#antitext) | texts: find, split, build and read numbers | [chapter 3]({{% relref "/developers-guide/03-values#text-and-bytes" %}}) |
| [`anti.math`](#antimath) | functions and constants of floats | [chapter 22]({{% relref "/developers-guide/22-graphics" %}}) |
| [`anti.collection`](#anticollection) | `List`, `Map`, `Set` and sorting | [chapter 16]({{% relref "/developers-guide/16-collections" %}}) |
| [`anti.fs`](#antifs) | files and directories | [chapter 14]({{% relref "/developers-guide/14-files-time-system" %}}) |
| [`anti.os`](#antios) | the environment and the directories of a user | chapter 14 |
| [`anti.args`](#antiargs) | the options of a command line | chapter 14 |
| [`anti.time`](#antitime) | clocks, spans and sleep | chapter 14 |
| [`anti.random`](#antirandom) | random numbers from a seed | chapter 14 |
| [`anti.graphics`](#antigraphics) | a window, shapes, images and input | [chapter 22]({{% relref "/developers-guide/22-graphics" %}}) |
| [`anti.audio`](#antiaudio) | sounds and music | [chapter 23]({{% relref "/developers-guide/23-audio" %}}) |
| [`anti.thread`](#antithread) | workers, atomics, locks and channels | [chapter 13]({{% relref "/developers-guide/13-threads" %}}) |
| [`anti.mem`](#antimem) | memory that goes back all at once | [chapter 12]({{% relref "/developers-guide/12-memory#memarena" %}}) |
| [`anti.json`](#antijson) | saving and loading a value as JSON | [chapter 24]({{% relref "/developers-guide/24-json" %}}) |
| [`anti.regex`](#antiregex) | patterns that a program makes at run time | [chapter 3]({{% relref "/developers-guide/03-values#pattern-literals" %}}) |
| [`anti.lang`](#antilang) | the types that the language itself uses | [chapter 6]({{% relref "/developers-guide/06-errors" %}}) |
| `anti.c` | the types of C, such as `c.int` | [chapter 17]({{% relref "/developers-guide/17-c-interop" %}}) |
| `anti.raylib` | every function of raylib, for what `anti.graphics` leaves out | chapter 17 |
| `anti.license` | `text()`, the licence notice that the program carries | [chapter 18]({{% relref "/developers-guide/18-the-tool" %}}) |

## Conventions

- A function that gives nothing where nothing is there has the result `?T` and gives `none`. A function that can fail is marked `may fail`, and its call carries `try` or `catch`.
- The word "Heap" in a table means that the program deletes the result with `delete`. Every other text or slice is a view of memory that something else holds.
- A file, a window, a sound and a job are handles. A copy names the same one, and a call on one that has ended ends the program with a message.
- A parameter of type `lang.Format` takes an `f"..."` or a `str`.

## anti.io

| Function | Does |
|---|---|
| `print(f)`, `println(f)` | writes to the standard output, the second with a newline |
| `eprint(f)`, `eprintln(f)` | the same to the standard error |
| `read_line() -> ?str may fail` | the next line of the input without its end, or `none` at the end. Heap |
| `read_all() -> []byte may fail` | the rest of the input. Heap |
| `out()`, `err()` | the two outputs as a `*lang.Sink`, for a function that writes to any sink |
| `exit(status) -> never` | ends the program at once, without its `defer` statements |

## anti.text

| Function | Does |
|---|---|
| `format(f) -> str` | the text of an `f"..."`. Heap |
| `find(s, part) -> ?int` | the place of the first `part`, in bytes |
| `starts_with(s, part)`, `ends_with(s, part)` | whether `part` stands at that end |
| `equal(a, b)` | what `a == b` gives |
| `trim(s) -> str` | `s` without the white space at both ends |
| `split(s, sep) -> []str` | the parts between each `sep`. The slice is heap, and the parts are views of `s` |
| `join(parts, sep) -> str` | the parts with `sep` between them. Heap |
| `lower(s)`, `upper(s)` | the letters of ASCII in that case. Heap |
| `chars(s)` | the characters one by one, for a `for` |
| `parse_int(s) -> int may fail` | the integer that `s` writes |
| `parse_float(s) -> f64 may fail` | the number that `s` writes |
| `copy(s) -> str` | the same text in memory of its own. Heap |
| `to_bytes(s) -> []byte` | the bytes of `s` |
| `from_bytes(b) -> str may fail` | the bytes as a text. It fails when they are no UTF-8 |
| `to_c(s) -> str`, `from_c(p) -> str` | a copy with a NUL for a C function, which is heap, and a view of a C string |

`text.Builder` collects a long text. `add(f)` adds to its end, `text()` views what it holds until the next change, `len()` counts its bytes and `clear()` empties it. It is a sink as well.

## anti.math

Each function takes an `f32` or an `f64` and gives the same type. Each gives the same bits on every target, and a mistake such as `sqrt(-1.0)` gives NaN.

| Functions | Do |
|---|---|
| `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2(y, x)` | angles in radians |
| `sinh`, `cosh`, `tanh` | the hyperbolic functions |
| `sqrt`, `cbrt`, `pow(x, y)`, `hypot(x, y)` | roots, powers and the length of a vector |
| `exp`, `exp2`, `log`, `log2`, `log10` | exponents and logarithms |
| `floor`, `ceil`, `round`, `trunc` | a whole number below, above, nearest or towards zero |
| `fmod(x, y)` | the remainder of a division |
| `abs`, `copysign(x, y)`, `min(x, y)`, `max(x, y)`, `clamp(x, lo, hi)` | signs and limits |
| `lerp(a, b, t)` | the value `t` of the way from `a` to `b` |
| `normalize(x, lo, hi)` | where `x` stands between `lo` and `hi`, from 0 to 1 |
| `remap(x, a0, a1, b0, b1)` | `x` moved from one range to another |
| `wrap(x, lo, hi)` | `x` brought into the range from the other end |
| `is_nan(x)`, `is_inf(x)` | whether `x` is one |

The constants are `PI`, `TAU`, `E`, `DEG2RAD` and `RAD2DEG` as `f32`. With `_F64` behind the name they are `f64`.

## anti.collection

A collection keeps its elements in the order they came in. It is walked with `for`.

| Function of `List<T>` | Does |
|---|---|
| `push(v)`, `insert(i, v)` | adds at the end, or before the element `i` |
| `pop() -> ?T`, `remove(i) -> T` | takes out the last one, or the one at `i` |
| `l[i]`, `l[i] = v` | reads or writes an element, with a check of the index in a dev build |
| `get(i) -> ?T`, `set(i, v)` | reads, with `none` outside the list, and writes |
| `items() -> []T` | the elements as a slice, valid until the next change |
| `refs()` | the address of each element, for a `for` |
| `len()`, `clear()` | the count, and empties the list |

| Function of `Map<K, V>` | Does |
|---|---|
| `set(k, v)` | writes the value of a key |
| `get(k) -> ?V`, `has(k)` | the value of a key, and whether there is one |
| `remove(k) -> ?V` | takes the key out |
| `keys()`, `values()` | each of them, for a `for`. A `for (k, v) in m` gives both |
| `len()`, `clear()` | the count, and empties the map |

| Function of `Set<T>` | Does |
|---|---|
| `add(v) -> bool` | adds, and says whether `v` was new |
| `has(v)`, `remove(v) -> bool` | whether it is there, and takes it out |
| `len()`, `clear()` | the count, and empties the set |

| Function of the module | Does |
|---|---|
| `sort(xs)` | sorts a slice in place, from the smallest up |
| `sort_by(xs, less)` | the same by a function of two elements, which says whether the first comes before the second |
| `delete_all(&c)` | deletes what the elements of a collection point at, and empties it |

Both sorts keep the order of equal elements. The slice of a list is `l.items()`.

The key of a map and the element of a set need `==` and `hash`. Numbers, texts, enums, and the tuples and structs of them have both. `f"{c}"` writes a collection as text, such as `[1, 2]` and `{"ann": 1}`, and `json.write` writes it as JSON.

`remove`, `clear` and a `set` over a value delete nothing that an element points at. A collection in an `own` field deletes its elements at its teardown, and `delete_all` does it at any other time. Both free each `str` too, so such a collection holds heap text alone.

## anti.fs

Every function fails with an `os.SystemError` that names the path.

| Function | Does |
|---|---|
| `read_file(path) -> []byte may fail` | the bytes of a file. Heap |
| `write_file(path, data) may fail` | writes a whole file |
| `open(path, mode) -> File may fail` | opens a file in `Mode.Read`, `Mode.Write` or `Mode.Append` |
| `list(dir) -> []str may fail` | the names in a directory. The slice and each name are heap |
| `remove(path) may fail`, `rename(from, to) may fail` | removes or moves a file |
| `make_dir(path) may fail` | makes one directory, whose parent must be there |
| `remove_dir(path) may fail` | removes an empty directory |

A `File` has `read(buf) -> int`, `write(bytes)`, `flush()`, `size() -> int` and `close()`. The reads, `flush` and `size` may fail. A write that failed shows at `flush`.

## anti.os

| Function | Does |
|---|---|
| `args() -> []str` | what `main` gets |
| `env(name) -> ?str` | a variable of the environment |
| `program_dir() -> str` | the directory of the executable. Heap |
| `user_config_dir(app)`, `user_data_dir(app)`, `user_cache_dir(app)` | the directories of a program for one user. Heap, and each may fail |

`SystemError` is the error of a call that the system refused, with its number in `code`.

## anti.args

| Function of `Parser(program, about)` | Does |
|---|---|
| `flag(name, letter, help)` | declares an option without a value |
| `value(name, letter, help, fallback)` | declares an option with a value |
| `parse(argv) may fail` | reads the command line |
| `given(name) -> bool` | whether an option was there |
| `text_of(name) -> ?str`, `int_of(name, fallback) -> int` | the value of an option |
| `len()`, `at(i) -> ?str` | the arguments that are no option |
| `help(out)` | writes the help text to a sink |

The `code` of a failure is `UNKNOWN_OPTION`, `MISSING_VALUE` or `FLAG_WITH_VALUE`.

## anti.time

| Function | Does |
|---|---|
| `now() -> int` | the nanoseconds since the program started |
| `wall() -> int` | the nanoseconds since 1970 in UTC |
| `sleep(d)` | waits for a `Duration` |

`Duration.nanoseconds(n)`, `Duration.milliseconds(n)` and `Duration.seconds(s)` make a span, and `Duration.between(a, b)` takes one from two readings. `d.add(e)`, `d.as_milliseconds()` and `d.as_seconds()` work on it.

## anti.random

| Function of `Random(seed)` | Gives |
|---|---|
| `between(low, high) -> int` | a number with both bounds included |
| `below(limit) -> u64` | a number from 0 up to `limit` |
| `fraction() -> f64` | a number from 0.0 up to 1.0 |
| `boolean() -> bool` | true half the time |
| `next() -> u64` | all 64 bits |
| `reseed(seed)` | nothing: it starts the sequence of `seed` |

## anti.graphics

`open(title) -> Window may fail` opens a window, and `xy(x, y)` makes a point. `Window.start`, `Font.load`, `Texture.make` and the functions of `Texture` that load a file may fail as well. The message of a file that does not load names it. `hex(rgba)` and `hsv(hue, saturation, value)` make a colour.

| Part | Functions |
|---|---|
| `Window` | `start`, `close`, `frames`, `time`, `frame_time`, `set_target_fps`, `toggle_borderless`, `screen_width`, `screen_height`, `monitor_width`, `monitor_height` |
| Input of a `Window` | `key_down`, `key_pressed`, `key_released`, `mouse`, `mouse_down`, `mouse_pressed`, `mouse_wheel`, `gamepad_button_down` |
| `Canvas` | `clear`, `square`, `rect`, `rect_lines`, `rect_gradient_v`, `circle`, `circle_lines`, `circle_gradient`, `ellipse`, `line`, `triangle`, `poly`, `text`, `text_ex`, `texture`, `sprite` |
| Width of a text on a `Canvas` | `text_width`, `text_width_ex` |
| A `Canvas` placed anew | `move`, `turn`, `scale` |
| `Color` | `fade`, `lerp`, `brightness` and the names of raylib, such as `RED` |
| `Texture`, `Font` | `load`, `unload` |
| A `Texture` that the program paints itself | `make(width, height)` for an empty image in units of the square, and `paint(f)`, which gives `f` a `Canvas` of the image |
| A `Texture` with a transparent colour | `load_indexed(path, index)` for an index of its palette, 0 unless you name one, and `load_keyed(path, key)` for a colour, which takes no DDS with compressed pixels |
| A `Sprite` of a `Texture` | `sprite()`, `part(x, y, width, height)`, `frame(i, columns, rows)` |
| `Sprite` | `flip_x`, `flip_y` |
| Under `anti test` | `recorded()`, `count(shape)`, and `painted()` for the calls inside a `paint` |

## anti.audio

| Function | Does |
|---|---|
| `tone(hz, seconds) -> Sound` | a sine wave |
| `load(path) -> Sound may fail` | a sound from a file |
| `music(path) -> Music may fail` | a long file that is read while it plays |
| `update()` | keeps music filled in a program without a window |
| `recorded() -> []Play` | what a test played |

A `Sound` has `play`, `stop`, `playing`, `set_volume`, `set_pitch`, `set_pan` and `unload`. `Music` has `play`, `stop`, `pause`, `resume`, `playing`, `set_volume` and `unload`.

## anti.thread

| Item | Does |
|---|---|
| `parallel(items, size, work) -> []R` | runs a worker over chunks of a slice and gives the results in order. Heap |
| `start(work, arg) -> Job<R>` | runs a worker once. `join()` waits for its result |
| `Atomic<T>` | an integer that threads share: `load`, `store`, `add`, `sub`, `swap`, `compare_swap` |
| `Locked<T>` | a value behind a lock: `with(f)` |
| `Channel<T>(capacity)` | a queue: `send`, `recv`, `close` |

## anti.mem

`Arena` holds copies that all end with it. `a.copy(s)` copies a text into it and `mem.slice(&a, xs)` a slice.

## anti.json

| Function | Does |
|---|---|
| `write(out, value)` | writes the value behind `value` into a sink, as one line. `$type` names the type of the object at the top and of each object of a class behind a pointer, and `read` asks for it there |
| `read<T>(s, texts) -> *T may fail` | builds a new `T` from such a text. Heap |

Every field is written and read, a private one too. A pointer without `own` is `null`. A field that the text lacks keeps its default, and a member that no field takes is passed over. The call is refused for a type with a field that has no text, such as a `*T` without `own`.

`read` keeps each text and slice of a field without `own` in the `mem.Arena` `texts`. The object frees those of its `own` fields. A failure is a `ReadError`, whose `path` names the place in the text, such as `enemies[3].hp`.

A type that has a form of its own implements `Custom` with `write_json(self, w: *json.Writer)` and `read_json(self, r: *json.Reader) may fail`. Each field of it has a default.

| Function of `Writer` | Function of `Reader`, each `may fail` but `nothing` | For |
|---|---|---|
| `begin_object()`, `end_object()`, `name(s)` | `begin_object()`, `more() -> bool`, `name() -> str` | an object and its members |
| `begin_array()`, `end_array()` | `begin_array()`, `more() -> bool` | an array |
| `text(s)`, `whole(n)`, `natural(n)`, `real(x)`, `truth(b)` | the same names, which give the value | one value |
| `nothing()` | `nothing() -> bool`, whether it stood there | `null` |
| | `skip()` | passes over one value |

## anti.regex

`compile(text) -> *Regex may fail` compiles a pattern at run time, such as one that a user types. The program deletes the result. It fails with `BadPattern`, whose message names the byte. A pattern that stands in the program is a literal, `re"..."`, which antic checks. Every module names `Regex` and `Match` and writes a literal without an import.

| Function | Does |
|---|---|
| `r.find(s) -> ?Match` | the first match in `s`, or `none` |
| `r.find_all(s)` | every match, one by one, for a `for` |
| `r.split(s) -> []str` | the parts between the matches. The slice is heap, and the parts are views of `s` |
| `r.replace(out, s, template)` | `s` with each match replaced, written into the sink `out` |
| `m.group(n)`, `m.group(name)` | a group of a match, as a `?str` |

A `Match` has the fields `text`, `start` and `end`, the last two as byte offsets into `s`. It points into the text and at the pattern, so both have to outlive it. In a template `$1`, `${1}` and `${name}` write a group and `$$` a `$`. [Chapter 3]({{% relref "/developers-guide/03-values#pattern-literals" %}}) describes patterns.

## anti.lang

A program imports `anti.lang` to name one of its types.

| Type | Is |
|---|---|
| `Error` | the class of every error, with `code`, `message`, `cause` and `at` |
| `Object` | the base of every class |
| `Format` | the type of an `f"..."` as a parameter |
| `Sink` | the interface of a place that takes bytes |
| `Default`, `Float` | constraints of a type parameter, beside `Text`: a type with a default value, and `f32` or `f64` |
| `Regex`, `Match` | a compiled pattern, and what it found |
| `Handle` | the number behind a file, a window or a sound |
| `Text` | the interface of a type that writes itself in an `f"..."` |
| `SourceLocation`, `StackTrace` | a place in the source, and the calls that lead to one |

`lang.hash_seed()` gives the seed of the hashes of this run. `--anti.hash_seed` of [chapter 15]({{% relref "/developers-guide/15-runtime-options" %}}) fixes it.
