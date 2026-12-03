# Threads

Choices made for workers and for the pool of the runtime. `docs/decisions.md`
holds what a reader of the language or a user of the tools can observe.

## Workers

- `worker` is a keyword and a modifier of an item, beside `pub` and `export`. It
  stands directly before `fn`, and no other item takes it.
- `sema_walk_worker` of `src/antic/sema_stmt.c` walks every function of the module
  that a worker reaches by name.
- `sema_refuse_worker_variable` of `src/antic/sema_expr.c` refuses a module variable
  that the body of a worker names, by `K-3`. A function literal in that body is part of
  it, and a function the worker calls may name one.
- `sema_refuse_worker_closure` of `src/antic/sema_closure.c` refuses a closure at
  the call of a worker.
- A worker is an ordinary function in every other way. Nothing checks its
  parameters and its result before the sendable check of the rules K-1 and K-2 of
  `docs/v2-spec.md`.

## The pool

`src/rt/threads.c` holds the pool for the rules K-4, K-5 and K-10 of
`docs/v2-spec.md`. No program reaches it yet. `tests/unit/test_threads.c` runs one
case per process, and `run_rt_threads.cmake` runs each case on pools of different
sizes. The program builds with the seam of `src/rt/fault.h`, which refuses the
memory of the results, of a thread and of a job.

- The pool starts at the first call and lives for the program. The calling thread
  takes chunks and jobs as well as the threads of the pool. A machine of one
  processor therefore still runs every chunk, and `worker_count() - 1` threads are
  enough.
- `anti_rt_parallel` gives the first `count % chunks` chunks one element more than
  the rest. Every element then belongs to exactly one chunk, and the chunks stay
  contiguous. A count of chunks above the count of elements is lowered to it. An
  empty slice yields no results and does not touch the pool.
- It allocates the array of results, since it decides the count of chunks when its
  caller gives none. The results are `malloc` memory that the caller frees.
- A call that meets a busy pool runs its chunks in the thread that asked for them.
  That covers a chunk that splits a slice itself, which would otherwise wait for a
  pool that only it could free.
- `anti_rt_job_start` gives one function to the pool and gives back a job on the
  heap. It copies the arguments into the job, since the frame that held them may
  end before the job starts. `anti_rt_job_join` waits for the job, writes its
  result and frees it. It runs the job itself when no thread has taken it.
- The program ends with `main` and waits for no job.
