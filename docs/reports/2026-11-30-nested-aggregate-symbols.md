# Nested aggregate symbols

On 2026-11-30 Eddie answered the question of
`docs/reports/2026-11-30-answers-2026-11-29.md` with "yes it may change".
The DESIGN of `add_agg` in `src/antic/ir.c` then let the read of a library
file tell two types of one name apart. This step builds item 12 of
"Answers of 2026-11-29" for a nested struct. It found T468 and fixed it.
The next free id is T469.

## The reading of the task

A class body declares a struct, an enum or a class alone, by the entry
under "Classes" in `docs/decisions.md`. A nested union or a nested
variant does not exist. The nested side of item 12 is a struct, and the
class form was built before. The same refusal covers a nested struct beside
a struct, a union or a variant of another module. A [provisional] line
under item 12 records that wider refusal. The text of item 12, the
specifications and the overview stay as they stand.

A nested enum makes no aggregate, and its descriptor is
`enum.<module>.<name>.descriptor`. It shares no symbol, so item 12 does
not reach it, and nothing refuses it.

## What the fix builds

- `struct ir_aggtype` records `module` and `form`, the module that declares
  a struct, a union, a class or a variant and the form of that type. Its
  DESIGN comment says why.
- `add_agg` and the new `ir_agg_find_of` identify an aggregate by its name
  and its module. The DESIGN of `add_agg` is rewritten for it, by the
  answer of 2026-11-30. `lower_agg_of` looks a type up the same way.
- The library file writes the module and the form after the name of each
  aggregate, and `ANTL_VERSION` is 101. The reader refuses as damaged a
  form out of range and a module without a form. It refuses an array with
  a form and a union whose form is not `union` as well.
- `refuse_symbol` of `src/antic/antl_read_ir.c` refuses an aggregate whose
  name an aggregate of another module holds. Its message is that of the
  class form, the nested type first, with the form of the other type in
  place of `class`:
  ``the nested type `till.drawer` of module `com.example.shop` and the
  class `drawer` of module `com.example.shop.till` have the one symbol
  `com.example.shop.till.drawer` ``. The driver prints it after the path
  of the library file, as every refusal of the read.
- A pair of two classes stays with `check_symbols` of
  `src/antic/whole.c`. That check names the file of the program. The test of the class form keeps
  its expected output.
- The buffer of a refusal of the read in `src/antic/driver_search.c` grew
  from 200 to 1024 bytes, since this message names two modules and three
  names.

## Finding

- T468, severe, fixed. A nested struct of a class of one module stood
  beside a type of another module with one symbol. That type was a class,
  a struct, a union or a variant. The read of the second library file mapped its type to the
  aggregate of the first. A class, a struct or a variant gave
  `is damaged at byte N` for a file antic wrote. A union whose fields fit
  built as the struct. A scratch program with a variant returned 3 where
  it returns 6. The four tests
  `error_modules_nested_struct_with_the_symbol_of_a_<form>` hold the
  refusal, over the tree `tests/modules/symbols`.

## Reach

No library file carries the aggregate of a struct that no function of
its module uses. The module that uses such a type lowers it. Its
aggregate then stays apart from the nested one under its own module. The
program builds with both layouts right, and nothing refuses it. The same
holds for a type of the module that the command compiles. Before the fix
such a program took one layout for both types. The [provisional] line
says so.

## Pinned outputs

`tests/modules/scale.antl.hex` and `tests/modules/generics/pick.antl.hex`
moved by their version byte alone, since neither file holds an aggregate.
The first full host suite found them, and a commit of their own writes
them. `unit_modules` writes the version and a chain of aggregate records
by hand, and both follow the new format.
`tests/emit-identity/programs.sha256` and
`tests/link-identity/return42.macos-arm64.sha256` did not move.

## Commits

- `505f68d4` lists T468 with its four tests and the tree.
- `10589cc4` fixes T468, with the records in `docs/decisions.md`,
  `docs/notes/modules.md` and `docs/notes/nested-types.md`.
- `4e2795ec` writes the two listings of library files at version 101.
- `c5cf54d2` holds the times in `CLAUDE.md`, and the docs commit of this
  report follows it.

## Suites

The host suite passed in three parts, up to test 8719: 390 s, 282 s and
502 s. A first run failed `antl_scale` and `antl_generic` on the version
byte of their listings, and the run after their commit passed. ASan passed
in the six parts, up to test 8717: 251 s, 186 s, 282 s, 167 s, 112 s and
693 s. UBSan passed in the same parts: 258 s, 188 s, 285 s, 114 s, 173 s
and 757 s. `./c test changed` ran 8719 tests in 1205 s for the list
commit, whose line of `antic_library_files` selects every test. It ran
138 in 35 s for the fix and 223 in 42 s for the listings.
`tests/known-failures.txt` holds the lines of T136 and T138 alone.

## Question for Eddie

- Item 12 for a type whose aggregate the read never sees. That is a
  struct that no function of its module uses, or a type of the module that
  the command compiles. Should a check after lowering refuse it as well, or
  does the correct program that builds today stand?
