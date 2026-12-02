# The pass over the whole program

Choices made inside the passes over the IR of the whole program. The file
`src/antic/whole.c` holds the class model and the singleton check. It also holds
devirtualisation, the merge of identical copies and the table facts. The file
`src/antic/whole_tables.c` writes the tables the runtime reads: the registry and the
default of the backtraces. They describe the inside of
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
  table of each interface sub-object with the interface's descriptor, and the `mutable`
  fields of a singleton. It carries four flags: abstract, final, singleton and a
  required field, an inline class field that no default fills. The registry writes
  the last one as `ANTI_CLASS_REQUIRED` of `src/rt/registry.h`.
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
- A primary table serves its class and every class above it. The table of a sub-object
  serves its interface and every class above that interface. A call at a slot reaches the
  entry at that slot of every table that serves its static class.

## The registry

- Lowering gives every complete class that is not a singleton an init function,
  `<Class>.init:written`, so a function of the class named `init` keeps its own name, by
  `LOWER_WRITTEN` of `src/antic/lower_lowerer.h`. An export class keeps its C name
  `anti_<Class>_init`. The class record names it.
- The pass asks what the entries of the program reach, the way the optimizer's removal of
  unused functions marks them. When `anti_lang_Object_deserialize` is among them,
  `whole_reads_registry` says so and the pass writes `anti_rt_registry`. A dev build writes the registry
  whatever the reach says, since its objects carry every function of their modules, and
  so does a library for C with the runtime bundled. The registry is an exported global with a count and an array of
  `anti.rt.Class` records. Each record holds the descriptor, the init function, the
  module path and the flag of a class with a required field.
- The module paths are byte globals of module `anti.rt`, one per module, named
  `registry.<n>`.
- `src/rt/registry.c` holds the reader and every use of `anti_rt_registry`. A program
  that does not reach the reader gets no registry and links no `registry.c`, so the
  symbol is never missing.
- `Object.deserialize` is the eighth member of the root. It is not `pub`, which keeps it
  out of every table and every header, and its visibility level is `pub`, which lets any
  module call it.

## The singleton check

- Lowering reaches a field at a symbolic offset, `offset_of Agg.field`, and a later field
  of a class always has one, because field 0 is the base. The check matches that offset,
  or a symbolic operation built from it, against the `mutable` fields of the class
  records.
- The walk starts at each function marked `worker` and follows direct calls and table
  calls. A table call reaches every entry the class model lists for its slot.
- The pass runs before the optimizer, whose folding could combine offsets.
- A report is one line per field and worker, printed by the driver as
  `<file>: error: <message>`.

## Devirtualisation

- `devirtualise` runs in release mode alone. A table call becomes direct when every table
  that serves its static class holds one function at the slot. The call then names that
  function and loses its signature and its table, and the optimizer removes the loads
  that computed the old target.
- Two sub-objects of one interface in two classes give two thunks, even when both reach
  one body. The call stays indirect.
- A call whose static class no concrete class serves keeps its table call.

## The merge of identical copies

- `merge_copies` runs in release mode, after devirtualisation. It keeps one of each set
  of copies of a generic whose code is identical, as `List<*Person>` and `List<*Order>`
  are. Every call and every constant that named another of the set names the one kept.
- An aggregate compares by its layout and a symbolic value by what it computes. A global
  compares as itself, or by its bytes where it is data without addresses. A call of
  another copy compares by the copy that stands for it, so the merge runs until nothing
  changes. Only copies merge, so a function the program wrote keeps its own address.

## The table facts

- `tables_written_once` decides `table_facts` of the module in release mode. It runs for
  a program that is no library. The facts hold when no function writes tables, no union holds a class
  value and no class outside the standard library inherits `anti.mem.Allocator`. The
  DESIGN above the function gives the reasons, and "Tables and dispatch" in
  `docs/work-order-llvm-optimization.md` what the LLVM text then says.

## The default of the backtraces

- `whole_write_backtrace_default` writes `anti_rt_backtrace_default`, on in dev mode and
  off in release. It goes into a program that reaches the runtime's reader of it, which
  `whole_asks_backtrace` finds. A dev build gets it whatever the reach says, and so does a
  library for C with the runtime bundled. The reach is
  taken again after the registry. A program that reaches the reader through the registry
  alone then gets the default as well.
