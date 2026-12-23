# Handles

The table of `src/rt/handle.c` and `Handle` and `HandleKind` of `anti.lang`, by
the rules LIB-2 and LIB-3 of `docs/v2-spec.md`. `Job` of `anti.thread`, `File`
of `anti.fs` and the types of `anti.graphics` stand on them, and `anti.audio` does from
the step L9. `tests/matrix/types_handles_lib.anti` shows the whole form.

## A type on handles

- The module keeps one private variable per type, a `let sounds: lang.HandleKind`
  whose value is `lang.HandleKind { }`. The address of the variable tells the types apart, so
  the variable is never copied and never `pub`.
- The struct holds `handle: lang.Handle = lang.Handle { }`, so its literal
  without fields is the empty handle.
- `sounds.open(value as *byte, &close)` gives the handle of a struct that the
  module made. `close` is a local of type `fn(?*byte)` that holds `end_sound`,
  which ends the struct when it is still open at exit.
- By T-13 no `*byte` views an object. A module whose value is an object opens the
  handle on a struct inside the object that holds a pointer to the whole, as
  `JobLink` of `anti.thread` and `WindowLink` of `anti.graphics` do.
- `sounds.get(self.handle, "Sound.play")` gives the value, and ends the program
  when the handle is stale. The text names the function that the program called.
- `sounds.take(self.handle, "Sound.unload")` gives the value and closes the
  entry. The module then ends the value itself.
- `report: "a `File` was never closed"` in the kind makes a dev build write that
  line at exit. A file and a job have one. A window, a texture, a font, a sound
  and music have none.

## What the interface does not hold

- The lock of the table covers the entry and not the object. A thread that takes
  a handle while another one uses its object is a race of the program.
- Every copy of a generic struct shares the variable of its module. The fields of
  a struct are visible, so a program can write the handle of a `Job<int>` into a
  `Job<str>`. A generic type keeps in its object what tells the copies apart, and
  checks it after `get` or `take`. A job is a `JobResult<R>`, a class whose table
  tells its `R`.
- A stale handle aborts, so no other handle closes then.
- Once the exit closes the handles, a stale handle on any other thread makes that
  thread wait for the process to end. The function that `open` takes must
  therefore not wait for another thread, which may never come back. `close_job`
  of `anti.thread` leaves the state of a job that runs.
- That function takes no lock that another thread may hold while it calls `get`
  or `take`, such as the one of a `thread.Locked`. The other thread would wait
  with the lock and the exit would never end.
- An object that another thread still uses at exit is freed under it. The library
  does not wait for that thread.
- A close may open a handle, which closes next. One that always opens another
  never ends the exit.
