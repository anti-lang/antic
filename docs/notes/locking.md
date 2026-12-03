# Channels, atomic locals and the order of the locks

Choices made for `chan T`, `select` and atomic locals in each pass, and for
the record of the locks of a dev build in the runtime. They describe the inside of the compiler and the runtime. `docs/decisions.md`
holds what a reader of the language or a user of the tools can observe,
under "Locking and channels".

- The lexer reads `chan`, `send`, `recv` and `select` as keywords of their own, and `thread` as a reserved word.
- `close` is a name. The checker takes `close(c)` as the built-in when no function or local of that name is in scope.
- The parser reads `chan T` as `TYPEX_CHAN`. `chan T(n)`, `send(c, v)` and `recv(c)` become `EXPR_SYNC_OP` with an operation each. The checker writes the same node for `close(c)` and `delete(c)` of a channel, so every later pass reads one node kind.
- `delete(c)` of a channel whose element type has a teardown lowers to a loop before the call of `anti_rt_chan_delete`, `destroy_held` of `lower_sync.c`. Each turn calls `anti_rt_chan_held`, which takes the oldest value into a slot of the frame without waiting and gives `NULL` when the channel is empty, and tears the slot down with `lower_destroy_owned`. The runtime runs no teardown itself, since the teardown of a value is code of the program. A channel of values that own nothing gets no loop.
- `select { }` is `STMT_SELECT` with one `struct switch_arm` per arm: the channel in `value` and the name in `binds`. An arm body is a call, an assignment or a block, as in a `switch`, and a `send` or a `recv` counts as a call in both.
- `types_chan` makes a struct of `anti.lang` with the one field `handle`, a `*byte`. A channel is one struct per element type, which stands in `element`, and its name is the keyword, so no module can declare one. The passes after the checker see a channel as a struct of one pointer, so layout, copying and the ABI need nothing of their own. `print_type` writes a channel as `chan T`.
- `types_pointer_free` holds for a channel, so a worker takes one beside its values and a channel may carry a channel.
- `recv(c)` and an arm of `select` have the type `?*T`. The name an arm binds is a local of that type in a scope of the arm, so `let v = x else { }` narrows it as it does any local.
- The walk over the fields a `construct` sets reads a `select` as a choice among its arms.
- `recv` passes a slot of the frame for its value and gives what the runtime returns, the slot or null. `send` stores its value in a slot and passes its address. `chan T(n)` passes the size of T as a symbolic operand, so the IR holds no size.
- `select` builds two arrays of pointers in the frame, the handles and one slot per arm, and calls `anti_rt_select`. It compares the index it gets with each arm in order, and the last arm takes what is left. Each arm loads the pointer that the runtime wrote into its binding.
- A field that holds a channel has the type id none and no descriptor.
- The library file writes a channel as a struct of `anti.lang` that it does not declare. It writes the reference of its element type after its name, and the reader visits the element first, so a reference reaches back only.
- `src/rt/sync.c` holds the channels, and `src/rt/sync.h` declares the calls that lowering makes. A channel is one block, the ring of values and its counts, and holds a monitor of the platform layer, a lock with two condition variables. A `select` that finds no channel ready waits on a condition of the monitor `ANTI_RT_LOCK_SELECT`. A send and a close wake it when the count of waiting selects is above zero. A select raises that count before it looks at its channels again under the lock of that condition. A thread starts its next select one arm further on.
- `let n: atomic T = e;` sets `atomic` on the symbol and puts the local in memory. The atomic operations of fields take it as their place, and a plain read or write is refused with the message of a field.
- `plain_swap` of `sema_thread.c` refuses `compare_swap` on a plain field. Its message says to mark the field `atomic`.
- The tests: `test_sync.c` holds the lexer, two parse trees, two syntax errors, the accepted forms and the refusals. `workers_share_an_atomic`, `channels`, `select_two` and `channel_workers` run on ARM64, through Rosetta on x86_64 and in dev mode. `channel_workers` needs a thread of the pool for each worker and runs with `--anti.threads=4`, and the others run on a pool of any size. `modules_sync_release` and `modules_sync_dev` take channels and an atomic field across a module.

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
