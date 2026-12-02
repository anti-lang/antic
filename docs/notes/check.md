# The check command

The choices inside `anti check` and its two classes, the front end and the
formatting. The rule is `TOOL-8` of `docs/v2-spec.md`, and the settled points
are in `docs/decisions.md` under "The check command". `src/anti/check.c` holds
the classes, and the formatting class calls `anti fmt`, whose choices are
in `docs/notes/fmt.md`.

## The run

`check_run` reads the manifest of the project first, for the source and the
test directory of `[layout]` and the package name of `[package]`. Without a
file argument it walks both directories for `.anti` files, sorted by path,
so a run over a tree is the same run on every machine.

Every source is read once before any class runs. That pass gives the module
path, from `modpath_of_source` over the search roots, and the imports,
from the parser. A file the lexer or the parser refuses reports there and no
class below it sees the file, so no message is printed twice.

The search roots of every compile are the work directory first and then the
roots of `-I`, the source directory and the test directory. The work
directory holds the interface files this run wrote, so a module of the run
wins over one of the runtime archive.

## The front end

`antic --front-end` stops after semantic analysis, which compiles the copies
of the generics by R068 of "Rules of 2026-10-13". `links` of
`src/antic/driver.c` answers false under it, so no link is demanded. A module
that imports nothing of the standard library then needs no runtime
archive.

The class passes `-c` with it, which writes the interface file of the
module into the work directory. `unit_order` puts a module after every
module of the run that it imports, so the interface a module needs stands
there when the module is checked. A cycle among the imports has no order.
`unit_order` names its modules, as `a -> b -> a`, and the command ends with
1 before any module is checked. `anti build` and `anti doc` stop there as
well, by R125 of "Rules of 2026-10-13".

`report_diagnostics` of `src/antic/driver.c` adds the warnings to the counter
the caller gives, and the line of the class prints it.

`--targets all` adds a pass per target that is not the host. Those passes
pass no `-c`, because a library file is target-independent.

## The formatting class

The class writes the canonical text of each file with `fmt_source` of
`anti fmt` and compares the bytes. It reports the first line that differs,
one finding per file, which is the test `anti fmt --check` runs. The rules
are `anti fmt`, so `docs/notes/fmt.md` holds them and the class holds none
of its own.

It read the rules against the token stream while the formatter was not
built. The indent, one statement per line, the level of a line, the
parentheses of a condition and the two joined lines were readable that
way. The placement of a brace was not, because a token stream does not say
whether an item asked for the one-line body of
`concrete fn joined(self, o: *Object) { }`. The comparison reaches it.

## What the classes report

The standard library of this checkout passes both classes.

Every source of `src/std/` and of `tests/` stands in the canonical form since
`anti fmt` was run over them, so the class reports nothing there. The test
`fmt_canonical` keeps it that way.
