# Decisions of Anti v2

Eddie's decisions for the core of Anti v2, one entry per decision, newest
section last. The design document and the specification of v2 follow them.

## Answers of 2026-12-01

1. Branch `v2` starts from `main`. It keeps the pinned toolchain, the back
   end, the linker, the runtime, packaging, the installers and the test
   runners. The front end is cut down or rewritten to the new
   specification.
2. Regular expressions are literals that the compiler checks, `re"..."`.
   Graphics and audio are standard modules that every install carries.
   They need no setup and no manifest entry and build for every target.
3. The nice syntax of v1 stays.

## Answers of 2026-12-02

1. Memory is explicit: `alloc`, `delete` and `defer`, and `own` on a field
   decides what `delete` frees. The compile-time check `escaping-local`
   of v1 stays and refuses storing or returning a pointer to a local.
2. A class has at most one base, through `inherits`, at the start of the
   object. A class implements any number of interfaces. An interface
   holds functions alone, with no fields and no bodies. A pointer to an
   interface is two words, the object and a table, so no sub-object, thunk
   or offset exists. The same interfaces serve as generic constraints.
3. Save and load is JSON in the library. The writer writes `$type` and
   every field. The reader makes a new object with every field default.
   It then sets each field the text names. A text of an older shape so
   gives a valid current object, and no version number is written.
   `$type` checks the top object. It also picks the concrete class of a
   field whose type is a base or an interface. It picks among the classes
   that inherit or implement that type. The reader and the writer cover
   every field kind of the core, collections included.
   The coordinator made two choices that Eddie may change. A field of the
   text that the class lacks is skipped. A value of the wrong kind fails
   the read with an error that names the field.
4. `f"..."` is a format value that stands as an argument alone and writes
   into its target without allocating. An owned text is
   `text.format(f"...")`, which the program deletes.
5. Concurrency is the contextual word `worker` and the module
   `anti.thread` with `Atomic<T>`, `Locked<T>` and `Channel<T>`. The
   compiler checks that every argument handed to a worker can be sent. It
   makes no claim that every data race is refused.
6. `anti.audio` wraps the sound part of raylib, which is bound and linked
   already.
7. Variants go to the later list.
8. A module may declare variables, private unless `pub`. There are no
   singleton classes and no static fields.
9. `anti run` and `anti test` run with the memory checks on by default.
   `anti build --release` never has them.
10. Two levels of visibility: `pub`, and private to the module.

Settled from an earlier answer: the monitor and window size queries of
`anti.graphics`, "Answers of 2026-11-09" in `docs/decisions.md`, stay.
