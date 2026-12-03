# Mutex, atomic locals and the order of the locks

The choices of the passes for them. The decisions stand under "Concurrent
classes" in `docs/decisions.md`. `docs/notes/locking.md` holds `sync` and the
channels.

## Mutex

- A Mutex is one word of the program's memory. `types_mutex` gives it the one
  field `word`, a `u32` to the checker with `lock_word` set. Lowering gives that
  field the IR type `IR_LOCK`, and the layout of each target makes it `i32` on
  Linux and macOS and `i64` on Windows. The IR holds no size of it.
- Zero is the unlocked state of the futex word, of `os_unfair_lock` and of
  `SRWLOCK`. `Mutex.new()` stores a zero word, and a field without a default
  takes the zero word in a literal and in `construct`, as
  `sema_field_takes_literal` says. `m.destroy()` releases nothing of the system
  and forgets the orders a dev build recorded for the lock.
- `sema_holds_mutex` answers whether a value holds a Mutex by value.
  `sema_refuse_lock_copy` refuses such a value read from a place at a `let`, an
  assignment, an argument, a `return`, a literal and `send`. An assignment to a
  place that holds a Mutex is refused whatever the value. A copy of an object
  writes a free lock in each Mutex field.
- `sync` takes the address of its Mutex, so the operand is a place or a pointer.
  `anti_rt_word_lock` of the platform layer holds the lock of each system, and
  `src/rt/lock.c` calls it.

## Atomic locals and workers

- `let n: atomic T = e;` sets `atomic` on the symbol and puts the local in
  memory. The atomic operations of fields take it as their place, and a plain
  read or write is refused with the message of a field.
- A worker's argument of type `*Mutex` passes the pointer-free rule.
- `plain_swap` of `sema_thread.c` refuses `compare_swap` on a plain field. Its
  message says to mark the field `atomic`.

## The order of the locks

- A dev build calls `anti_rt_mutex_lock_at` with a site, the text `file:line`
  of the `sync`. A thread keeps the locks it holds on a stack of 32. The runtime
  records one order per pair of locks in a table open addressed by the two
  addresses. The check runs
  before the thread waits, so a real deadlock is reported before it hangs. Each
  conflict is reported once.
- `anti_rt_mutex_lock_at` reads the same stack first. A Mutex that the thread
  holds already ends the program with the sites of both `sync` blocks, by R093
  of "Rules of 2026-10-13". A `sync` in a release module leaves no entry, so
  the check sees the locks of dev modules alone.
- The checker keeps the `sync` blocks around an anonymous function on its
  chain of held locks, which a `sync` in it reads.
- The records of a lock whose memory is freed without `destroy` stay. A later
  lock at the same address can then meet an order it never took.

## Tests

- `tests/unit/test_lock.c` runs the record one case per process, and
  `run_rt_lock.cmake` compares the whole report. The cases of one thread are a
  ring of three locks, the same lock twice and a lock that its owner ended.
  Others hold more locks than the record and fill its table.
- `mutex_size` reads the size of a Mutex from the listing of each target.
