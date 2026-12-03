# The doc command

The choices inside `anti doc`. The rule is `TOOL-9` of `docs/v2-spec.md`, and
the decisions the command follows are under "The doc command" in
`docs/decisions.md`.

## One input

A page comes from a library file. `write_interfaces` of `src/anti/doc.c`
compiles a source to its library file in the work directory first, so the page
of a source is the page of its library file. v1 built a second page from the
checked source, for `--dev` and `--private`, which v2 has not.

`driver_interface` of `src/antic/driver.c` loads the library file with its
imports and hands its `struct interface` to a function of its caller. The pool,
the type table and the IR module the interface points at belong to the call,
which frees them after the function returns.

## The model between the two

A collector fills a list of `struct doc_entry`, one per item, with the entries
of a body below it. Each entry holds the declaration as text, the anchor and the
`///` text. Two renderers read it, one per form, and the signature is built once
per entry.

The collector stands in `src/antic/docpage.c` and the renderers in
`src/anti/doc.c`. `antic_doc_page` of `src/antic/antic.h` calls
`driver_interface`, whose call of `build_page` fills a `struct doc_page` with
copies of every text before the module is freed. The page also holds the names of the items
of the interface and the paths of its imports, which a backtick name resolves
against. `anti` then reads nothing of the checker, which the test
`anti_interface` holds.

A function of a class body takes its parameter names from its symbol. Whether
it takes `self` is computed and never guessed. The type carries one parameter
more than the declaration wrote, and the library file carries the count of the
declaration.

## What the library file gained

The file carried the parameter names of the module-level functions alone, so a
page built from one wrote `a0` and `a1` for the members of a class. It now
carries the count the declaration wrote and one name per parameter, after the
doc text of the member. It carries the `worker` mark of a function in the flags
byte of an item. The format version was 51 then, and 52 recorded the `link framework`
lines of a module. `ANTL_VERSION` of `src/antic/antl.h` gives the version
of today.

A page writes a type as the declaration of its item spells it, by R178 of
"Rules of 2026-10-13": `u8` where the item writes `u8` and `byte` where it
writes `byte`. One type node stands for every name of a type, so
`types_item_spelled` of `src/antic/types.c` reads the names that the
parameters, the result, the fields, the cases, the base and the member
declarations of an item write. A function body is not read. The interface
keeps them per item, and the library file carries them as a word after the
flags of an item. A name of C wins over the other names of its type, and an enum
without a base reads `c_int`, the base the specification gives it. The
format version was 85 then.

A type of another module stands as the declaration spells it, by 1 of
"Answers of 2026-11-23": `*random.Random` where the item writes
`random.Random`, `m.Allocator` under `import anti.mem as m` and
`SystemError` under a direct import. `types_item_qualifiers` of `src/antic/types.c` records the module
the item writes before the name of each such type, the first spelling of
each type, and the library file carries the records after the word of the
names. A copy writes its arguments by the records as well. The format
version was 100 then. The base after `inherits` follows the records too,
by "Answers of 2026-11-23, second set": `random.Random`,
`m.Allocator` or `SystemError` as the header writes it, and a base of the module bare.

A field stands with its marks, by 2 of "Answers of 2026-11-23": `own`,
`mutable` and `atomic`, in the order the parser reads them. The library file
carries each of them in the marks of the field.

A backtick name such as `forms.Level` links to the item of the page. The last
segment of the documented module stands there as the last segment of an import
does. A name after it that is no item stays text.

## The Markdown subset

The HTML renderer reads the subset of `docs/tooling-addendum.md` line by line.
A fence opens and closes a code block, and a blank line ends a paragraph or a
list. A line that opens with `- ` starts an item, and a line under an open item
continues it. Everything else is a paragraph. Inline, a backtick span becomes
`<code>` and `[text](url)` becomes `<a>`. A form outside the subset is written
as it stands, which is what the specification asks for.

`--markdown` writes the doc text unchanged. The headings, the fenced signatures
and the lists stand around it, so a Hugo site renders the subset with its own
renderer. A text that ends inside a code block gets the closing fence, so the
heading after it stays a heading, by R180 of "Rules of 2026-10-13".

By R179, a doc text that ends inside a code block gets a warning of `anti doc`
on the standard error. It names the source and the owner of the comment.
The HTML page closes the block as before, and the command ends with 0.

## The work directory

A module of a project that imports another needs that module's interface file.
The command writes one per source into the work directory, in the order the
imports ask for. That directory is a search root of the run. The list of
modules and the order are in `src/anti/units.c`, which `anti check` reads for
the same reason.
