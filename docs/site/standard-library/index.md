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
| `anti.io` | `print`, `println`, `eprint`, `eprintln`, `exit` | `src/rt/io.c` |
| `anti.text` | `equal`, `from_c`, `from_bytes`, `byte_count`, `char_count`, `slice`, `find_byte`, `parse_int`, `to_bytes`, `to_text`, `Align`, `Builder` | `src/rt/text.c` |
| `anti.license` | `text` | `src/rt/license.c` |
| `anti.fs` | `open`, `read`, `write`, `flush`, `size`, `close`, `list`, `remove`, `rename`, `read_file`, `write_file`, `File`, `Mode` | `src/rt/fs.c` |

The module `anti.io` writes through the C streams `stdout` and `stderr`, so its output and the output of `printf` in one program keep their order. The function `text.from_c` returns a `str` that points into the C string, because Anti builds no `str` from a pointer and a length. The function `license.text` returns the lines of the notice `anti_licenses` between its markers, without the build id. In a static library for C with a bundled runtime it returns an empty text, because an archive carries no notice. An `f"..."` calls the `append` functions of `text.Builder` and its `take`, whose text the program frees with `free(s.ptr)`. A text that should live in an `anti.mem.Allocator` is built with a `text.Builder` and taken with `take_in(from)`, whose text comes from `from` and goes back through it. `anti.text` imports `anti.mem` for that parameter. Every function of `anti.fs` may fail with the `SystemError` of the system, and `list` gives the names of a directory in one block that the program frees with `free(names.ptr)`. Every failing function of the standard library is written with `may fail`, which the test `std_may_fail_only` checks. Beyond `anti.text` and `anti.fs` these are `toml.Document.read` and `toml.Document.open`, `config.read` and `FileConfig.read`, and the three user directories of `anti.os`. They are also `log.FileSink.new`, `args.Parser.parse`, `reflect.set`, `reflect.call`, `json.unquote`, with `regex.compile`, `regex.compile_bytes` and the searches of `anti.regex`. Each module has `//!` documentation and a `///` comment on every `pub` item, and the tests `std_io`, `std_text`, `std_license` and `std_fs` run one program for each.

The names of size and presence follow decision 11 of "Decisions of 2026-10-11" in `docs/decisions.md`. `len` gives the size of a slice and of a text, and so `Builder.len()`. `count` gives the number of elements of a collection. `has` asks for a key, as `Document.has` of `anti.toml` and `Config.has` of `anti.config` do, and `given` asks for an option of `anti.args`. The decision keeps the names that stood when it was taken, so `len()` also gives the number of keys of a TOML `Document` and of the arguments of a `Parser` that are no option, and a collection asks for a key or an element with `contains`.


The module `anti.runtime` holds `configure`, which names the configuration file of the program, and `get`, which gives the effective value of a key. The specification writes that call as `rt.configure(path)`, so a program imports the module as `import anti.runtime as rt;`. The path `anti.rt` is the C runtime, which no compilation may define, and holds no module of Anti.

Three modules hold an abstract class that a program can implement: `anti.log.Logger` with `SinkLogger`, `anti.mem.Allocator` with `LibcAllocator`, and `anti.config.Config` with `FileConfig`. The module `anti.config` reads the settings of the program from one TOML file that `config.read` names, and the `[runtime]` table of `--anti.conf` stays the runtime's own.

The module `anti.regex` holds the failures of a pattern, `Error` with `BadPattern`, `TooExpensive` and `MissingGroup` below it, and `compile`, which `Regex.compile(text)` calls. A module that writes a pattern literal or `Regex.compile` imports it. The compiler declares `Regex` in `anti.lang`, and a program that holds `anti.regex` links PCRE2 and the glue `anti_rt_regex` from `lib/<target>/` of the runtime archive. It holds the functions that the methods of `str` with a pattern call, `matches`, `find_all`, `replace` and `split`, and `group` and `took_part` of a match. `find_all` gives a `Matches` and `split` a `Pieces`, the iterators a `for` walks. The methods of `[]byte` call the functions whose names start with `bytes_`, which take a `ByteRegex` and give a `ByteMatch`, a `ByteMatches` or a `BytePieces`. `compile_bytes` is what `ByteRegex.compile(text)` calls. `patch` of `[]byte` calls `patch`, `patch_literal`, `patch_fixed`, `patch_bytes` or `patch_bytes_fixed`, which fail with `LengthMismatch` where a failure is possible. `s.to_bytes()` and `data.to_text()` call `to_bytes` and `to_text` of `anti.text`, which copy.

The module `anti.raylib` binds every item of `raylib.h` of the pinned raylib. `anti bind --clang` writes it during the build, and nothing in it is written by hand. A program that imports it links raylib, miniaudio and the system libraries of raylib from the runtime archive with no option. The modules `anti.net` and `anti.miniaudio` wait for the native libraries of the runtime archive.
