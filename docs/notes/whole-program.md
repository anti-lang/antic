# The pass over the whole program

Choices made inside the passes over the IR of the whole program. The file
`src/antic/whole.c` holds the class model. It also holds
devirtualisation, the merge of identical copies and the table facts. The file
`src/antic/whole_tables.c` writes the default of the
backtraces, and `src/antic/whole_shapes.c` the types of `anti.json`. They describe the inside of
the compiler. `docs/decisions.md` holds what a reader of the language or a user of the
tools can observe.

## Where the pass runs

- The driver runs the passes after lowering and before the optimizer. In release mode
  that is every compilation of a program. In dev mode it is the compilation of the module
  that links, which has `main`, and of a library for C. A dev object of any other module
  never links and skips them. `--dump-opt` runs them where the build would, and
  `--dump-ir` shows the IR before them.
- The program holds the IR of every module in both modes. A library file carries the IR
  of its module, and antic loads every library file that the program imports.
- In dev mode the pass reads the tables of other modules before the optimizer turns their
  data into external symbols. The data the pass writes belong to module `anti.rt` or to no
  module, so they stay in the object that links.

## What the IR carries for it

- Lowering writes a class record for each class a module declares. It names the
  descriptor, the base's descriptor, the primary table and the aggregate. It names the
  table of each interface the class implements with the global of the interface. It carries the
  flag of an abstract class.
- A `worker fn` keeps its mark on its IR function.
- A call through a table names the descriptor of its static class in operand `c` and the
  slot in `field`. The back ends read neither.
- Library files carry all three since version 23.
- The optimizer drops the class records when it removes unused globals, because the
  removal renumbers what they name.

## The class model

- A class is known by the module and the name of its descriptor. A module that names a
  class of another module holds an extern global of its own for that descriptor. An
  index therefore never identifies a class.
- The root `anti.lang.Object` has no record. A call through a `*Object` reaches every
  table of the program.
- A primary table serves its class and every class above it. The table of a class or a
  struct for an interface serves that interface alone. A call at a slot reaches the
  entry at that slot of every table that serves its static class.

## The shapes

- `whole_write_shapes` runs in a program that reaches a function of the writer or the reader
  of JSON. It starts at the copies of `Place<T>` that the program reaches and walks the
  shapes from there. A class brings every class below it, and an `own` pointer to an
  interface every type that implements it.
- It writes `anti_rt_shapes`, the types that a `$type` may name. Any other name fails the
  read, so no text makes an object of a class that the program does not read.
- A type below a field that `J-4` refuses fails the link, and the message names the two
  classes. `docs/notes/json.md` holds the rest.

## Devirtualisation

- `devirtualise` runs in release mode alone. A table call becomes direct when every table
  that serves its static class holds one function at the slot. The call then names that
  function and loses its signature and its table, and the optimizer removes the loads
  that computed the old target.
- The table of an interface holds the functions of the type themselves. A call through a
  pointer to an interface becomes direct when every table for the interface holds one
  function at the slot. An interface that one type implements always gives that.
- A call whose static class no concrete class serves keeps its table call.
- `whole_program` runs it before it asks what the program reaches. Nothing
  reaches the table of a class that no code makes an object of. A call through that
  table names no function until `devirtualise` binds it. That function may be the only one that
  fails or writes JSON. The default of the backtraces and the shapes therefore follow
  the pass.

## The merge of identical copies

- `merge_copies` runs in release mode, after devirtualisation. It keeps one of each set
  of copies of a generic whose code is identical, as `List<*Person>` and `List<*Order>`
  are. Every call and every constant that named another of the set names the one kept.
- An aggregate compares by its layout and a symbolic value by what it computes. A global
  compares as itself, or by its bytes where it is data without addresses. A call of
  another copy compares by the copy that stands for it, so the merge runs until nothing
  changes. Only copies merge, so a function the program wrote keeps its own address.

## The table facts

- `whole_program` sets `table_facts` of the module in release mode, for a program that is
  no library. The DESIGN beside it gives the reasons, and "Tables and dispatch" in
  `docs/work-order-llvm-optimization.md` what the LLVM text then says.

## The default of the backtraces

- `whole_write_backtrace_default` writes `anti_rt_backtrace_default`, on in dev mode and
  off in release. It goes into a program that reaches the runtime's reader of it, which
  `whole_asks_backtrace` finds. A dev build gets it whatever the reach says. The reach is
  taken again after the shapes. A program that reaches the reader through a shape
  alone then gets the default as well.
