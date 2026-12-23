---
title: "The standard library"
description: "Console and file I/O, string formatting, regular expressions, graphics, audio and networking modules."
date: 2026-09-13T22:32:00+02:00
lastmod: 2026-09-13T22:32:00+02:00
draft: true
weight: 260
---

## First modules

The directory `src/std/` holds the modules of the standard library under the reserved root `anti`, under the 0BSD licence of `src/std/LICENSE`. The build writes each module as a library file into `std/` of the runtime archive, as the package `anti` with the version of antic. Every module of a package lies under the package root, and `anti.io`, `anti.text` and `anti.license` lie under `anti`. The notice of a program that imports one of them therefore names the package `anti`, which the test `program_licenses_std` checks. A program imports them without `-I`, because antic searches `std/` of the runtime archive after the roots of the command line.

| Module | Functions | C side |
|---|---|---|
| `anti.io` | `print`, `println`, `eprint`, `eprintln`, `out`, `err`, `read_line`, `read_all`, `exit` | `src/rt/io.c` |
| `anti.text` | `Builder`, `format`, `copy`, `to_c`, `from_c`, `from_bytes`, `to_bytes`, `equal`, `find`, `split`, `trim`, `starts_with`, `ends_with`, `join`, `lower`, `upper`, `chars`, `parse_int`, `parse_float` | `src/rt/text.c` |
| `anti.license` | `text` | `src/rt/license.c` |
| `anti.fs` | `open`, `File` with `read`, `write`, `flush`, `size` and `close`, `Mode`, `read_file`, `write_file`, `list`, `remove`, `rename` | `src/rt/fs.c` |
| `anti.os` | `args`, `env`, `program_dir`, `user_config_dir`, `user_data_dir`, `user_cache_dir`, `SystemError` | `src/rt/process.c` |

The module `anti.io` writes through the C streams `stdout` and `stderr`, so its output and the output of `printf` in one program keep their order. The function `text.from_c` returns a `str` that points into the C string, because Anti builds no `str` from a pointer and a length. The function `license.text` returns the lines of the notice `anti_licenses` between its markers, without the build id. In a static library for C with a bundled runtime it returns an empty text, because an archive carries no notice. The four functions that print take a `Format` of `anti.lang`, an `f"..."` or a `str`, and collect up to 256 bytes of it in their frame before they write. `io.out()` and `io.err()` give the two streams as a `Sink`. `read_line` gives the next line without its line end and `none` at the end of the input, and `read_all` the bytes of the rest. Both allocate what they give, which the program frees. `text.format` writes a `Format` into a new text, which the program frees with `delete(s)`. `copy`, `to_c`, `join`, `lower` and `upper` give heap text as well, and `split` a heap slice of parts that share the memory of the text. A `File` is a handle and a `Sink`, so an `f"..."` goes into it as into a `Builder`. Its `write` gives no failure: the file records the first one, and `flush` reports it. `close` cannot fail, so a program that writes calls `flush` before it. A dev build reports a file that is open at exit. Every other function of `anti.fs` may fail with an `os.SystemError`, whose `code` is the number of the system and whose message names the path. `list` gives the names of a directory, each as heap text that the program deletes, as it does the slice. `os.args()` gives the arguments of `main`, `os.env(name)` a variable of the environment or `none`, and `os.program_dir()` the directory of the executable as heap text. Every failing function of the standard library is written with `may fail`, which the test `std_may_fail_only` checks. Beyond `anti.io`, `anti.text` and `anti.fs` these are `text.from_bytes`, `text.parse_int` and `text.parse_float`, the three user directories of `anti.os`, `args.Parser.parse` and `json.unquote`, with `regex.compile`, `regex.compile_bytes` and the searches of `anti.regex`. Each module has `//!` documentation and a `///` comment on every `pub` item, and the tests `std_io`, `std_text`, `std_license` and `std_fs` run one program for each.

The names of size and presence follow decision 11 of "Decisions of 2026-10-11" in `docs/decisions.md`. `len` gives the size of a slice, a text and a collection, and so `Builder.len()`. `given` asks for an option of `anti.args`. The decision keeps the names that stood when it was taken, so `len()` also gives the number of the arguments of a `Parser` that are no option, and a map asks for a key and a set for an element with `has`.


The path `anti.rt` is the C runtime, which no compilation may define, and holds no module of Anti.

The module `anti.mem` holds `Arena`. Its `copy` copies a text into its blocks and `mem.slice(&texts, xs)` the elements of a slice, and its teardown frees them all at once. The runtime takes its options from the command line alone.

The module `anti.regex` holds the failures of a pattern, `Error` with `BadPattern`, `TooExpensive` and `MissingGroup` below it, and `compile`, which `Regex.compile(text)` calls. A module that writes a pattern literal or `Regex.compile` imports it. The compiler declares `Regex` in `anti.lang`, and a program that holds `anti.regex` links PCRE2 and the glue `anti_rt_regex` from `lib/<target>/` of the runtime archive. It holds the functions that the methods of `str` with a pattern call, `matches`, `find_all`, `replace` and `split`, and `group` and `took_part` of a match. `find_all` gives a `Matches` and `split` a `Pieces`, the iterators a `for` walks. The methods of `[]byte` call the functions whose names start with `bytes_`, which take a `ByteRegex` and give a `ByteMatch`, a `ByteMatches` or a `BytePieces`. `compile_bytes` is what `ByteRegex.compile(text)` calls. `patch` of `[]byte` calls `patch`, `patch_literal`, `patch_fixed`, `patch_bytes` or `patch_bytes_fixed`, which fail with `LengthMismatch` where a failure is possible.

The module `anti.raylib` binds every item of `raylib.h` of the pinned raylib. `anti bind --clang` writes it during the build, and nothing in it is written by hand. A program that imports it links raylib, miniaudio and the system libraries of raylib from the runtime archive with no option. The modules `anti.net` and `anti.miniaudio` wait for the native libraries of the runtime archive.
