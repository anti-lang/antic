# Anti tooling

This document is of Anti v1. `docs/v2-spec.md` states the language of today and goes
first, with `docs/v2-decisions.md`. Where both are silent, this document holds for what
v2 keeps, which `docs/v2-feature-ledger.md` lists.

Design of the `anti` command. It covers the build tool, the dependency resolver and the
package repositories. It also covers the `.antl` header, the documentation markers and the
documentation generator. The formatter, the highlighters and the editor and shell support
are here too.
Settled on 2026-09-14 and aligned with `docs/decisions.md` on 2026-09-15.
`docs/decisions.md` is the authority. The details below agree with it.
`docs/tooling-addendum.md`, `docs/distribution.md` and `docs/libraries-for-c.md` hold
the details of build modes and C interop, of publishing and licences, and of libraries
for C.

Contents:

- [Scope](#scope)
- [Binary distribution](#binary-distribution)
- [Commands](#commands)
- [Project layout](#project-layout)
- [Manifest](#manifest)
- [Lock file](#lock-file)
- [Bundled libraries](#bundled-libraries)
- [Dependencies](#dependencies)
- [Repositories](#repositories)
- [Cache](#cache)
- [Resolution](#resolution)
- [Library file](#library-file)
- [Comment markers](#comment-markers)
- [Documentation generator](#documentation-generator)
- [Formatter](#formatter)
- [Highlighters](#highlighters)
- [Shell and editor support](#shell-and-editor-support)
- [Tests](#tests)
- [Book chapters](#book-chapters)

## Scope

`anti` is the user-facing command. `antic` stays the bare compiler. `anti build`
resolves dependencies, fetches library files, and calls `antic` with the full list.

`anti` is declarative. It reads `anti.toml` and does the steps that file describes. It
has no scripting, no custom build steps and no plugin mechanism. Anything outside the
manifest is not a build concern of `anti`.

Every subcommand that reads Anti source links against the compiler front end. The
formatter, the documentation generator and the highlighters see the same tokens and the
same syntax tree as `antic`.

`anti` lives in `src/anti/`, links `antic_core` and is MIT. The book describes it and
shows none of its code.

## Binary distribution

Eddie decided this target on 2026-09-27. "Binary distribution" in
`docs/decisions.md` holds each rule with what it replaces. The packages and the
installer do not reach it yet, and `docs/reports/2026-09-27-distribution-target.md`
lists the gap.

Two toolchains serve two purposes:

- Building Anti takes the pinned toolchain of `anti-lang/llvm-tools` under
  `build/deps/`, clang included. It builds antic, anti, the runtime, the native
  libraries and the tests on every host, and never a tool of the host.
- Using Anti takes the LLVM tools that antic needs to turn its assembly into programs.
  They travel inside every package at the same pinned version. No C compiler is
  shipped, and no user needs one, since antic writes assembly itself.

Anti ships six packages, one per platform: Windows, Linux and macOS, each on x86_64
and ARM64. Each is complete on its own, and nothing is downloaded at install time or
later. A package holds:

- antic and anti, native binaries of the package's platform;
- the pinned LLVM tools of that platform in `bin/` beside antic and anti, with
  `llvm-version`. They are lld for ELF, Mach-O and COFF under its four names,
  llvm-ar, llvm-objdump, llvm-readobj, llvm-profdata, opt and llc;
- the standard library;
- the runtime of all six targets at every processor level, with the static native
  libraries PCRE2, raylib, miniaudio, Mbed TLS and SQLite, and their headers;
- the two musl sysroots and the two glibc sysroots with their X11 and OpenGL
  packages;
- the stubs of libSystem for macOS and the Windows import libraries of mingw-w64;
- the licence texts of everything in it.

From any one package, a user builds programs for all six targets with no network.

The Windows targets link against the import libraries of the mingw-w64 project,
generated from its `.def` files. They also link against `ucrtbase.dll`, which every
supported Windows has. They never link against the libraries of Microsoft's CRT and SDK, which
may not be redistributed.

glibc and every other library under a copyleft licence ship with their licence text
in `licenses/`. Beside it stand the exact upstream source packages and versions it
came from, so its source is available as the licence requires.

Apple's frameworks are the one exception. Their stubs belong to Apple's SDK and are
never shipped. A macOS program that names no framework links from any host with the
package alone. One that names a framework, as a raylib or miniaudio program does, takes
the stubs from the Command Line Tools on a Mac. On another host the user carries them
over, under the user's own licence to the SDK:

```sh
anti sdk export              # on a Mac with the SDK; writes apple-sdk-<version>.tar.xz
anti sdk import apple-sdk-<version>.tar.xz    # on the other host
```

antic and anti use only what is in the package, and no tool of the host. There are
two exceptions, `antic --linker platform` and `anti bind --clang`. A user asks for
each by name to work with the user's own C world, outside building programs. A binding
is generated once and committed as Anti source, and building programs never needs
clang.

The installer is one command:

```sh
curl -fsSL https://anti-lang.com/install.sh | bash
```

```powershell
irm https://anti-lang.com/install.ps1 | iex
```

It detects the platform and downloads that platform's one package from the GitHub
release. It checks the package against `SHA256SUMS`, and `SHA256SUMS` against its
signature with the release key from anti-lang.com. It unpacks the package into the
install directories of the platform and puts antic and anti on the path. It downloads
nothing else and installs no CMake. The downloads page offers the same package for a
manual install, with the same checks as commands.

A release is tested on each VM by a fresh install from the package with the network
off. The install builds and runs a raylib program and a plugin host for its own target,
and cross-builds a program for every other target.

## Commands

| Command | Effect |
|---|---|
| `anti new <name>` | Create a project with the default layout and a starter `anti.toml` |
| `anti build [--release] [--target <t>\|all] [--offline] [--strip-docs]` | Resolve, fetch, compile, assemble, link. Dev mode by default |
| `anti build --lib static [--bundle-runtime]` | Static archive plus header. Prints the link line |
| `anti build --lib shared [--soname]` | Shared library plus header. Import library on Windows |
| `anti run [--release] [--no-memory-checks]` | Build for the host, with the memory checks in dev mode, then run the executable |
| `anti test [--release] [--no-memory-checks] [--all-modes]` | Run the `tests` blocks of every module, and the programs under `test/` against their expected outputs |
| `anti check [--warn-undocumented] [--targets all]` | Front end, doc blocks, doc warnings, formatting |
| `anti add <name> [--repo <alias>] [--version <c>]` | Add a dependency to `anti.toml` and update the lock file |
| `anti fetch` | Download every locked dependency into the cache without building |
| `anti clean` | Delete `build/` and `dist/` |
| `anti publish [--to <target>] [--dry-run]` | Stage, upload through the target's transport, verify over HTTPS |
| `anti fmt [--check]` | Format source files in place, or report unformatted files |
| `anti doc [--dev] [--private] [--markdown] [-o <dir>] [<file.antl>]` | Generate user docs or dev docs |
| `anti bind <api.json>\|--clang <header>...` | Write a binding module and, when needed, a shim |
| `anti bind --header <name>.antl` | Write a C header from a library file without the source |
| `anti license [--project [--notice]] [--from <exe>] [--from-archive <lib>]` | Print or write licence and attribution text |
| `anti html <file>` | Print a highlighted HTML fragment |
| `anti tex <file>` | Print a highlighted LaTeX fragment |
| `anti completions bash\|zsh\|fish` | Print a completion script for the shell |
| `anti syntax vim\|textmate\|pygments` | Print a syntax definition for the editor family |

`anti build` passes `antic -g` in dev mode and never in release. A dev build then carries
the line of every statement, and a debugger stops by file and line. `docs/decisions.md`
holds the shape of that information under "Debug information".

Everything the compiler writes lands under `build/<os>-<cpu>/<mode>/`, and `anti build`
copies the deliverable into `dist/<os>-<cpu>/<mode>/`. The name of a program is the last
segment of the package name, with the suffix of an executable of the target. A project
whose modules declare no `main` is a library project, and its build writes the library
file of each module into `dist/` instead.

`anti new <name>` takes a package name, a module path of at least two segments of
lowercase letters, digits and `_`, none of them a keyword and the first not `anti`,
which the language keeps for its own libraries. The directory it writes is the last segment of that
name, and the one module under `src/` takes the whole of it.

`anti build --cpu <level>` forwards the level to `antic --cpu` for every module of the
build. Without it each target takes its default level. The levels and the defaults are
in `docs/anti-language-additions.md` under "CPU levels". Like `-g`, this is a rule that
waits for `anti build`.

`anti test` reads `anti.toml` of the directory it runs in, as `anti build` does. In a
project, a run without `-I` first writes or reuses the library file of every module of
`src/` for the host, as a build of `anti build` in the same mode does, and finds the
modules under test and their imports there. `anti test --release` takes the release
build, and a dev run the dev build. `anti test <file>...` tests those modules, and `anti test`
without a file tests every module of `src/` that declares a test. Outside a project, and
with `-I`, the run takes the files and the roots it is given and builds nothing else.

`antic` keeps working without a manifest:
`antic main.anti ../libs/com/niese/anti/geometry.antl`. In that mode nothing is fetched
and every transitive dependency must be on the command line.

## Project layout

Default directories, relative to the directory holding `anti.toml`:

| Directory | Holds |
|---|---|
| `src/` | Anti source files, one module per file, in directories that mirror the module paths |
| `test/` | Test programs and their expected outputs |
| `build/<os>-<cpu>/<mode>/` | Intermediates: assembly text and object files |
| `dist/<os>-<cpu>/<mode>/` | The executable, the library for C, or the `.antl` files of a library project |

`<mode>` is `dev` or `release`, see `docs/tooling-addendum.md`. Target directories use
one name of the form `<os>-<cpu>`: `linux-x86_64`, `linux-arm64`, `macos-x86_64`,
`macos-arm64`, `windows-x86_64`, `windows-arm64`. The runtime archive uses the same names
under `lib/`.

`build/` and `dist/` are separate on purpose. `build/` is disposable. `dist/` is what a
user runs or links against.

The `[layout]` table in `anti.toml` overrides any of the four directories.

## Manifest

The manifest is `anti.toml` in the project root. TOML was chosen over JSON because a
hand-edited file needs comments. The parser in C supports a subset: bare and quoted keys,
strings, integers, booleans, arrays, inline tables and `[table]` headers.

```toml
[package]
name = "com.niese.anti.geometry"
version = "0.3.0"
antic = "0.5"
license = "MIT"
license_text = "LICENSE"

[layout]
src = "src"
test = "test"
build = "build"
dist = "dist"

[targets]
default = ["macos-arm64"]
all = ["linux-x86_64", "linux-arm64", "macos-x86_64", "macos-arm64", "windows-x86_64", "windows-arm64"]

[repositories]
ff = "https://anti.foundingfuture.com/repo"

[dependencies]
"com.foundingfuture.anti.tree" = { version = "1.2.4", repo = "ff" }
"com.niese.anti.matrix" = { path = "../libs" }
"com.niese.anti.noise" = { path = "../noise" }
```

`[package]`:

- `name` is a module path, the root of every module in the package. Each segment is a
  lowercase ASCII identifier.
- `program` is the file name of the program, without the suffix of an executable. It
  holds letters, digits, `.`, `_` and `-`, and is a file name on every target.
- `version` is a semantic version `major.minor.patch`.
- `antic` is the minimum compiler version, one to three parts of digits. `anti build`
  refuses an older compiler and a version of another form, which satisfies nothing.
- `license`, `license_text`, `attribution` and `publish` are described in
  `docs/distribution.md`.
- `[package]` is optional for a project that requires no packages, so an empty
  `anti.toml` is a manifest. Every field but `name` and `publish` stands without
  `name`, and a project without it is the package of its root module: the module that
  holds `main`, or the last module of the order in a library project. A manifest with
  `[dependencies]` needs `[package]` and its `name`, and so does a published package.
  A `[package]` that names `publish` without `name` is refused, whether `publish` is a
  string, an array or a table. `publish` names a publication target, so a `publish`
  that is no string is refused with `name` as well.
- A program takes the name `program` gives. Without it a program takes the last
  segment of `name`, and without either the name of the project directory, the
  directory that holds `anti.toml`. The copy of a project in a directory
  `pythagoras-tree` builds `dist/<target>/<mode>/pythagoras-tree`, with the suffix of
  an executable of the target. A directory name that is no file name on every target
  is refused, and `program` then names the program. A library project has no program
  and refuses `program`.

`[targets]`:

- `default` is the list built by `anti build` with no `--target`.
- `all` is the list built by `anti build --target all`. Assembly for every target runs
  on one machine because `.antl` files are target-independent. Linking and running need
  the target platform.

`[inject]` maps the path of an injectable interface to its provider, one line per
interface. `anti build` passes each to `antic` as `--inject Interface=Provider`, and a
class with an `inject` field of that interface is filled by it. `[inject.test]` holds the
providers of `anti test`, which lie over `[inject]` per interface. See
[Injection](anti-language-additions.md#injection).

```toml
[inject]
"anti.log.Logger" = "net.niese.ConsoleLogger.get"

[inject.test]
"anti.log.Logger" = "net.niese.tests.FakeLogger.get"
```

`[repositories]` maps an alias to a URL prefix. The alias is local to this manifest.

`[dependencies]` maps a package name to a table. The key is quoted, because a dotted
bare key is a nested table in TOML. See [Dependencies](#dependencies).

Version constraints take three forms:

| Form | Meaning |
|---|---|
| `"1.2.4"` | `>= 1.2.4` and `< 2.0.0` |
| `"=1.2.4"` | exactly `1.2.4` |
| `">=1.2.4"` | `1.2.4` or newer, no upper bound |

`1.2.4+` is not a form. In semantic versioning `+` introduces build metadata.

## Lock file

`anti.lock` sits next to `anti.toml`. `anti build` and `anti add` write it. It records,
per resolved package, the name, the version, the repository URL or path, the
`sha256` of each `.antl` of the package and the names of the packages its version
needs. A build with a lock file uses the locked
versions and refuses a checksum mismatch. Commit `anti.lock` for applications. Libraries
may omit it.

## Bundled libraries

The runtime archive ships the standard library and the bindings of the bundled native
libraries: `anti.raylib`, `anti.miniaudio`, `anti.regex` over PCRE2 and `anti.net` over
Mbed TLS. Their `.antl` files are found by `antic` without a manifest entry.
`import anti.raylib;` works in a project with an empty `anti.toml`.

`[dependencies]` is only for packages fetched from a repository or read from a path.

## Dependencies

A dependency table has one of these shapes:

| Shape | Source |
|---|---|
| `{ version = "1.2.4", repo = "ff" }` | The named repository |
| `{ version = "1.2.4" }` | Each listed repository in order. Refused when more than one has the name |
| `{ path = "x/libs" }` | Library files on disk under a search root. The headers supply name, version and dependencies |
| `{ path = "x/dir" }` | An Anti project on disk. Built first, then its `dist/<host>/<mode>/` library files are used |

A `version` constraint may accompany `path` and is checked against the header.

The table key must equal the `name` in the package header. `anti` refuses a mismatch.

## Repositories

A repository is a URL prefix serving static files. No server code is needed. Hugo can
serve one from `static/`. The URL is `https://` or `file://`, see `docs/distribution.md`.

```text
<prefix>/<name>/index.toml
<prefix>/<name>/<version>/<module>.antl
<prefix>/<name>/<version>/sha256
```

There is no repository-wide inventory. `<prefix>/<name>/index.toml` either exists or
returns 404, and 404 means the repository does not have the package. The `sha256` file
lists one digest per `.antl` of the version.

`<name>/index.toml` lists every published version in ascending order, with the modules
of each version:

```toml
name = "com.foundingfuture.anti.tree"
revision = 7

[[version]]
version = "1.2.3"
yanked = true
modules = [{ path = "com.foundingfuture.anti.tree", sha256 = "5b0c2d1e7a94f3c6b8d0e1f2a3b4c5d6e7f8091a2b3c4d5e6f708192a3b4c5d6" }]
dependencies = []

[[version]]
version = "1.2.4"
modules = [
    { path = "com.foundingfuture.anti.tree", sha256 = "9f3a7c1d2e4b5a6f708192a3b4c5d6e7f8091a2b3c4d5e6f708192a3b4c5d6e7" },
    { path = "com.foundingfuture.anti.tree.balance", sha256 = "0a1b2c3d4e5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8f9" },
]
dependencies = [{ name = "com.niese.anti.geometry", version = "2.0", repo = "https://anti.foundingfuture.com/repo" }]
```

Rules:

- Versions are never removed. A yanked version keeps its entry with `yanked = true`.
  Lock files that name it still resolve. New resolutions skip it.
- `modules` names every `.antl` of the version and its digest, so the resolver knows
  what to fetch without downloading a library file first.
- `dependencies` entries name the repository by URL, never by alias.
- `revision` increases by one on every change to the file. It is the human-readable
  stamp and the fallback freshness check for servers without ETag support.
- The two URL forms `https://foundingfuture.com/repo/anti/` and
  `https://anti.foundingfuture.com/repo` both work. Use the subdomain. A subdomain can
  move to another host without changing any lock file.

`anti publish` writes to a repository through a publication target, see
`docs/distribution.md`.

## Cache

The cache is per user, not per project:

```text
~/.anti/cache/index/<sha256-of-prefix>/<name>/index.toml
~/.anti/cache/pkg/<name>/<version>/<module>.antl
```

Index freshness uses HTTP. `anti` stores the ETag with each index file and sends
`If-None-Match` on the next check. A `304 Not Modified` answer costs no transfer.
Without an ETag, `anti` compares `revision`. The check runs at most once per hour per
index file. `anti build --offline` never contacts a repository and fails when a needed
file is not cached.

Package files are immutable once cached. The checksum from the index is verified at
download time and again before every build.

## Resolution

`anti build` resolves in this order:

1. Read `anti.toml`. If `anti.lock` exists and every locked entry satisfies the manifest,
   use the lock file and skip to step 5. The manifest must also reach every locked
   package through the packages each one needs.
2. For each dependency, fetch or refresh `<name>/index.toml` from its repository or
   from each repository in order. Path dependencies read the `.antl` headers instead.
3. Walk the dependency lists in the index entries until the graph is closed. Pick the
   highest non-yanked version satisfying every constraint on a package. Refuse when no
   version satisfies all constraints.
4. Write `anti.lock`.
5. Download every `.antl` not yet cached and verify its checksum.
6. Call `antic` with the project sources and every `.antl` in the graph.

Index fetches are one request per package per repository. With the 304 mechanism a
warm cache costs one round trip per index file and no transfer.

## Library file

`antic -c src/com/niese/anti/geometry.anti` and `anti build` for a library project
write one `.antl` per module, such as `geometry.antl` under `com/niese/anti/`. The file
has four sections in this order:

1. Format version stamp. `antic` refuses a mismatched stamp.
2. Package header: name, version, the dependency list with name, version constraint
   and repository URL, and the licence fields `license`, `license_text` and
   `attribution`. Generated from `anti.toml`. Present even when the file was built by
   `antic` alone, with an empty dependency list.
3. Public interface: exported types and signatures with their parameter names, each
   with the text of its `///` comment. The generated header and `anti doc` print the
   names. See [Documentation generator](#documentation-generator).
4. Lowered, unoptimised IR of every function body.

What is never stored: `//#` notes, `///` comments on private items, ordinary comments.
In a type the file makes public, a private field keeps its `///` text, and so do a
`construct` and a `destruct` of any level, since the header of `--lib` and the one
`anti bind --header` writes print them.
`anti build --strip-docs` removes the doc text from section 3.

A downloaded `.antl` whose header disagrees with its index entry is refused.

## Comment markers

Comments are `//` to end of line and `/* */`, which do not nest. Four markers attach
documentation to the syntax tree. Each has a line form and a block form, see
`docs/tooling-addendum.md`:

| Marker | Attaches to | Audience |
|---|---|---|
| `///` | The next item: function, `extern fn`, struct, union, field, const | Whoever can see the item |
| `//!` | The module, at the top of the file | The module's user |
| `//#` | The next item | Developers of the library |
| `//#!` | The module, at the top of the file | Developers of the library |

Visibility decides the audience of `///`. On a `pub` item it documents the contract for
the library user. On a private item it documents the item for the developer.

`//#` holds implementation notes: the invariant a struct keeps, why an algorithm was
chosen, what must not change. It is valid on public and private items.

`//!` is the user's guide to the module. `//#!` is the developer's guide: how the
module is built, which files matter, where to start reading. Longer text is an article
on the site, linked from `//!`.

Markup inside the markers is the subset in `docs/tooling-addendum.md`. A name in
backticks, such as `` `geometry.Vec2` ``, is resolved against the module table and
becomes a link in HTML output.

## Documentation generator

`anti doc` builds user docs. `anti doc --dev` builds dev docs.

| Marker | On a public item | On a private item |
|---|---|---|
| `///` | User docs and dev docs | Dev docs |
| `//#` | Dev docs, under the heading "Internals" | Dev docs, under "Internals" |

User docs can be built from a `.antl` alone: `anti doc tree.antl`. A library user needs
no source and no online copy. The standard library documents itself from the runtime
archive.

Dev docs need the source. `anti doc --dev` reads `src/`. `--private` includes private
items in the user docs and is off by default.

Output is HTML per module with an index page, or Markdown with `--markdown` for
mounting in a Hugo site. The HTML is plain and semantic, with the class names
`doc`, `index`, `item`, `signature`, `fields`, `members`, `internals` and
`code` and no styling of its own.

Fenced code blocks in doc comments are rendered through `anti html` or `anti tex`.
`anti check` compiles the `anti` blocks and reports the doc warnings, see
`docs/tooling-addendum.md`.

It is built. `src/anti/doc.c` holds it and `docs/notes/doc.md` its choices.
The decisions behind the ones this page leaves open are under "The doc command"
in `docs/decisions.md`. The test `anti_doc` runs the doc equivalence of the
table below.

## Formatter

`anti fmt` rewrites every `.anti` file under `src/` and `test/` into the canonical
form. `anti fmt --check` exits non-zero and lists the files that differ. Named files are
taken instead of the two directories.

The canonical form is also the form of every listing in the book. The book is rewritten
with `anti fmt` once, after the compiler changes of these designs. The rules are in
`docs/tooling-addendum.md`, and the decisions behind the ones they leave open are under
"The formatter" in `docs/decisions.md`.

It is built. `src/anti/fmt.c` holds it and `docs/notes/fmt.md` its choices. `src/std/` and
`tests/` of this repository stand in the canonical form.

## Highlighters

`anti html <file>` prints an HTML fragment. Every token is wrapped in a `<span>` with a
class from a fixed set: `kw`, `ident`, `type`, `num`, `str`, `cmt`, `doc`, `op`. Tabs
are expanded to four spaces. The fragment carries no stylesheet. The site supplies one
for the eight classes.

`anti tex <file>` prints a LaTeX fragment using `\textcolor` macros with the same eight
names. Tabs are expanded to four spaces.

Both read the real lexer, so highlighting cannot disagree with the language. Book
listings are produced this way rather than as fenced code blocks, and a site shortcode
for listings places them in a chapter. Hugo's Chroma highlighter cannot be extended from
a site build.

## Shell and editor support

`anti completions bash|zsh|fish` prints a completion script generated from the command
table in the `anti` binary. Adding a subcommand updates every shell.

`anti syntax vim|textmate|pygments` prints a syntax definition generated from the
keyword and token tables in the lexer. TextMate covers VS Code, Sublime Text and GitHub.
Pygments covers Sphinx and LaTeX `minted`. Adding a keyword updates every editor. The
contextual words `packed` and `align` are highlighted only in their declaration
positions, directly before `struct` or `union` and after a type name before `{`.

A language server is a closing-guide item.

## Tests

| Test | Checks |
|---|---|
| Byte-identical `.antl` | `antic -c` on every host produces the same bytes for the same source |
| Doc equivalence | `anti doc` on a `.antl` equals `anti doc` on the source for the public interface |
| Header consistency | A `.antl` header matches the `anti.toml` it was built from |
| Format stability | `anti fmt` on its own output changes nothing |
| Highlighter coverage | Every token kind in the lexer maps to one of the eight classes |
| Resolver | Fixture repositories with conflicts, yanked versions and path dependencies |
| Offline build | `anti build --offline` succeeds on a warm cache and fails on a cold one |

## Book chapters

- Chapter 4: define the four comment markers with the lexer.
- Chapter 9: define the `.antl` sections, the package header and the doc text in the
  interface. Include the doc-equivalence test.
- New chapter after 23: the build tool. Manifest, lock file, repositories, cache,
  resolution, and the `anti` subcommands, described without the code of `anti`. Opens
  with the scope statement from [Scope](#scope).
- Chapter 27: the language server as a sketch.
