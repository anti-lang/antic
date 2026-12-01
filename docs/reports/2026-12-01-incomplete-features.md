# Incomplete features of 2026-12-01

Eddie asked which features of Anti are not complete, before any feature is
removed. Three read-only passes over the tree at 9bef9677 answered it. The
first read the gaps the documents admit. The second read the refusals of
antic that the rules do not ask for. The third read the standard library,
the runtime and `anti`. Each item was checked against the code and the
tests. The column "Plan" names the row of
`docs/reports/2026-12-01-feature-review.md` that would remove the feature
and its gap with it.

## Built in part

| Feature | What is missing | Evidence | Plan |
|---|---|---|---|
| `Object.deserialize` | No collection reads back. A class with a field of a collection type, inline or `own`, fails the whole text, since the reader takes `null` or `{` for a class and a collection writes an array | `src/rt/registry.c:838`, additions:1193 | R5 |
| `Object.deserialize` | A class value field that no default fills reads as `none` whatever the text holds. No decision covers it | `src/rt/registry.h:17` | R5 |
| Descriptors | No alignment in a descriptor and no visibility in a field record, both promised. `type_of(T)` is absent | `src/rt/object.h:152`, object-model:249 and 251 | R4 |
| Default `to_text` | Gives the class name alone. The specification says the default bodies walk the descriptor | `src/rt/object.c:89` | |
| Generics in library files | No function of a class with type parameters of its own, no type nested in a generic class. `ConcurrentMap` works around it | `src/antic/sema_copies.c:119`, `concurrent.anti:39` | R9, R12 |
| Generics and C | `export type` refuses a copy of a variant, while the refusal of `export variant` tells the user to write exactly that. No form names a copy of a generic function for C | `src/antic/sema_generic.c:3030` and `:3050`, additions:1065 and 1067 | R12, D1 |
| Generics | No cache of copies in a dev build. A capturing snapshot cannot be a type argument. `Iterable<T>` is a constraint and no interface | additions:1013, 1057 and 732, decisions:2464 and 2524 | R7 |
| Variants | No constant, field default or parameter default of a variant or a union | decisions:1518 | D1 |
| Hooks and tracing | A site without a handler is a call, not the promised load and compare. `--trace <pattern>` misses every body that comes from a library file, so a dev build traces no dependency | `src/antic/lower_hook.c:12`, decisions:1589 and 1598 | R3 |
| Locking | The warning on a field written inside `sync` and read outside it | additions:298 | S10 |
| Collections | `new(capacity:, from:)` and the versioned `set` wait for named arguments. `SpscRing` has no versioned `set`, decided away | decisions:2530, 2706 and 2731 | |
| `anti.log` | The `[module]` thresholds | decisions:897 and 3345 | |
| `anti.os` | `site_config_dir(app)` | additions:429 | |
| `-g` | No variables. No symbols archive for a shared library or a plugin | `src/anti/build.c:1572` | |
| `anti` repositories | No fallback to `revision` where an index has no ETag. No pinned `cacert.pem` | tooling:398, decisions:812 | |

## Promised and never started

- Language: `show`, `unreachable`, `= undefined`, labels, named arguments,
  `embed("file")`, `target.os` with a `switch` at module level, script mode
  and `type_of(T)`. The lexer has none of the words.
- Wire formats: `anti format` and `.fmt` files, additions:474 to 520.
- Modules: `anti.binary`, `anti.net`, `anti.http`, `anti.db`,
  `anti.serialize`, `anti.crypto`, `anti.audio` and `anti.miniaudio`.
  SQLite and Mbed TLS are built, and no module binds them. `anti.audio` is
  missing from the overview's list.
- `anti` commands: `add`, `fetch`, `clean`, `publish` with its transports and
  templates, `html`, `tex`, `completions` and `syntax`. `anti test` lacks
  `--all-modes` and the programs of `test/` against expected outputs.
  `src/anti/main.c:1127` dispatches the eleven built commands alone.

## Not settled without a build

- `f16` as a type argument: a copy may get an `f16` parameter, which a
  signature refuses elsewhere. No test writes `<f16>`.
- `inject` of a copy of a generic interface.
- `dup` of a class with a channel field: the handle may get two owners.
- Whether the default `serialize` and `to_text` of a synchronized or
  concurrent class read the fields under their locks.

## Stale lines

These say a part is missing that is built. The manuals step corrects them.

- `CLAUDE.md` on the run-time replacement of injection.
- decisions:142, 1140, 1292, 1489, 1770, 1783, 2320 and 2516.
- tooling:55 and 175, distribution:334, and additions:444 on `?.`.
- `docs/notes/test-matrix.md:134` on `type Name<T>`.

## What follows

Most of the gaps of the first table sit in features the review would
remove. The second list is promise without code: each item is either work
or a line to delete from the specifications. The four open questions need a
test each, and a defect gets its id from T470.

Questions for Eddie:

1. For each item of "Promised and never started": keep it as work, or
   delete it from the specifications?
2. For the rows of "Built in part" that no row of the review covers:
   finish, narrow the rule, or remove?
3. Run the four questions of "Not settled" as tests now, before the
   decisions?
