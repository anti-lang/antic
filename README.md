# Anti

Anti is a compiled, statically typed language. It has C layout, classes and
interfaces, errors as return values and structured parallelism. A program opens
a window or plays a sound with one `import`:

```anti built
import anti.graphics.{xy};

fn main() -> int
{
	let w = graphics.open("Hello") catch fatal;
	for f in w.frames() {
		f.clear(graphics.RAYWHITE);
		f.circle(xy(0.5, 0.5), 0.25, graphics.PINK);
	}
	return 0;
}
```

`antic` is the compiler, written in C11 from scratch with no lexer or parser
generator. It writes LLVM IR text, and opt and llc of the pinned LLVM release
turn it into objects. There are six targets: Linux, macOS and Windows, each on
x86_64 and ARM64.

The [programmer's manual](docs/site/developers-guide/index.md) teaches the
language from the first program on.

This repository holds the language. It has the compiler, the runtime, the
standard library, the build tool, the runtime archive and the documents that
specify all of it.

## Building

The build needs CMake 3.21 or newer and openssl. The pinned clang compiles it. The
configure step installs that clang into `build/deps/clang`, the pinned LLVM tools into
`build/deps/llvm`, the sysroots of every target into `build/deps/sysroot` with
`tools/get-sysroot.cmake`, and the raylib source and the sources of the native libraries
into `build/deps`. So a fresh checkout builds with three commands, or with `./c test`:

```bash
cmake --preset host
cmake --build build/host -j8
ctest --test-dir build/host -j8
```

A sysroot is installed once. `build/deps/sysroot/.installed/<target>` names the digest of
the script and its pins, and a configure installs a sysroot again when they change. The
two Windows sysroots are the headers and the import libraries of mingw-w64. The
script writes them from the pinned source release with the pinned clang and llvm-ar.
antic links programs for all six targets on every host, so the build needs the sysroots
of all six.

On Windows the configure step takes `-G Ninja`, because the Visual Studio generator
takes the compiler of its own toolset. A reader who only wants antic from source
passes `-DANTIC_SYSTEM_COMPILER=ON`, and the compiler of the machine builds it. That
configure installs no sysroot, since the script takes the builtins of the pinned clang.

`tools/clang-pin`, `tools/llvm-pin`, `tools/sysroot-pins` and `tools/raylib-pin` hold
the versions and the SHA-256 digest of every archive. Nothing installs into a system
location. clang and the LLVM tools come from the releases of `anti-lang/llvm-tools`.
openssl checks their signature against `tools/keys/release.pem`, and macOS, Linux and Git
for Windows carry it.

`CMakePresets.json` carries two more configurations. `cmake --preset asan`
builds antic under AddressSanitizer and `cmake --preset ubsan` under both
AddressSanitizer and UndefinedBehaviorSanitizer. Each runs the full suite from
its own directory, `build/asan` and `build/ubsan`, and reads the downloads of
`build/deps`.

A worktree of this repository reads the downloads of the main checkout with
`-DANTI_DEPS_DIR=<checkout>/build/deps` on each configure, for example
`cmake --preset host -DANTI_DEPS_DIR=../antic/build/deps`, and fetches none of its
own. `tools/get-clang.cmake`, `tools/get-llvm.cmake` and `tools/get-sysroot.cmake`,
run alone with `-P`, take the same `-DANTI_DEPS_DIR`.

## Installing

Anti 0.3.0 installs with one command on every host. anti-lang.com serves the
installers and the signature of the release, and the GitHub release of the tag serves the
packages. `docs/distribution.md` describes the package of each host and the checks it
passes.

The stubs in every package link any macOS program that names no framework, on every
host. A program that names a framework needs the bundle that `anti sdk export` writes on
a Mac you own, and `anti sdk import` installs. Apple's licence governs where that bundle
may be used, and it is yours to read.

## Releasing

`./r` makes a release, and `docs/work-order-release-script.md` holds its eleven
steps. `./r --dry-run` runs the first five and prints a plan for the rest. Step 7
uploads the packages, the symbols archives and `SHA256SUMS` to the GitHub release
of the tag. Step 9 rsyncs the two installers, the two uninstallers, the
downloads page, `SHA256SUMS.sig` and the public key to the webroot of
anti-lang.com, which `ANTI_SITE` names as `<host>:<path>`, and the run refuses
without it. The signature and the binaries stand on two hosts, so a forged
release needs both.
The private key that signs `SHA256SUMS` stands at
`tools/keys/private/release-key.pem`, which `.gitignore` excludes, and a run without it
stops before the tag.

## Documents

| File | Contents |
|---|---|
| `examples/` | Complete programs, each a project to run with `anti run` |
| `docs/site/developers-guide/` | The programmer's manual, one chapter per subject |
| `docs/site/standard-library/` | Every module of the standard library with its functions |
| `docs/site/build-tool/` | Every command of `anti` and every key of `anti.toml` |
| `docs/site/runtime-archive/` | What an installed package holds |
| `docs/anti-syntax-overview.md` | Every form of the language on one page |
| `docs/v2-spec.md` | The specification of the language, one id per rule |
| `docs/v2-decisions.md` | The decisions behind it. The authority |
| `docs/notes/` | The choices inside each compiler pass |
| `docs/reports/` | What each session did |

## Licence

MIT for antic, the `anti` tool and the repository. The runtime in `src/rt/` and the
standard library in `src/std/` are 0BSD, each with its own `LICENSE`. Bundled
components keep their licences in `LICENSES/`.

## The book

"Writing a compiler" builds a compiler for a subset of this language, chapter by
chapter, at
[foundingfuture.com](https://foundingfuture.com/programming/writing-a-compiler/).
Its source is in `FoundingFuture/book-writing-a-compiler`. This repository is the
finished language and does not follow the book's order.
