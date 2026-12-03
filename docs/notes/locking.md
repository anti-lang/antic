# Channels and the order of the locks

The parts of the runtime that `thread.Channel<T>` and `thread.Locked<T>` of
`docs/v2-spec.md` stand on. No program reaches either yet, and a C unit test
runs each.

## Channels

`src/rt/sync.c` holds the channels for the rule K-8, and `src/rt/sync.h`
declares their five functions.

- A channel is one block, its counts and the ring of values after them. It
  holds a monitor of the platform layer, a lock with two condition variables.
  A sender waits on the one and a receiver on the other.
- `anti_rt_chan_new` takes the size of a value and the capacity. A capacity
  below 1 ends the program, and so does memory that runs out.
- A send copies the value in, and a receive copies the oldest one out. It gives
  the address it filled, or `NULL` once the channel is closed and empty.
- A close wakes every sender and every receiver. What the channel holds is
  still received. A send on a closed channel ends the program, one that waited
  for room included.
- The caller ends what the values own. `anti_rt_chan_delete` frees the block and
  the monitor alone.
- `tests/unit/test_channels.c` runs one case per process, and
  `run_rt_channels.cmake` compares the whole report. The program builds with
  the seam of `src/rt/fault.h`, which refuses the memory and the lock of a
  channel.

## The order of the locks

`src/rt/lock.c` keeps the locks of a dev build and the orders in which they
are taken, for `thread.Locked<T>` of the rule K-11. No program reaches it yet,
and a C unit test runs it. `src/rt/lock.h` declares its three functions.

- A lock is the lock word of the platform layer, which `anti_rt_word_lock`
  takes. Zero is its unlocked state on every system, and it fits in the 8
  bytes of an `int`.
- `anti_rt_mutex_lock_at` takes a site, the text `file:line`. A thread keeps
  the locks it holds on a stack of 32. The runtime records one order per pair
  of locks in a table open addressed by the two addresses. The check runs
  before the thread waits, so a real deadlock is reported before it hangs.
  Each conflict is reported once.
- It reads the same stack first. A lock that the thread holds already ends
  the program with the sites of both takes.
- `anti_rt_mutex_destroy` forgets the orders recorded for a lock. The records
  of a lock whose memory is freed without it stay. A later lock at the same
  address can then meet an order it never took.
- `tests/unit/test_lock.c` runs the record one case per process, and
  `run_rt_lock.cmake` compares the whole report. The cases of one thread are a
  ring of three locks, the same lock twice and a lock that its owner ended.
  Others hold more locks than the record and fill its table.
