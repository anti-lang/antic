# Threads

Choices made for `anti.thread`, for workers and for the pool of the runtime.
`docs/v2-spec.md` states the rules, K-1 to K-11.

## Workers

- `worker` is a contextual word directly before `fn`, in an item and in a type.
  `parser_is_worker_fn` finds it, and `worker` stays a name everywhere else.
- `struct type` carries `worker` on a function type. A `worker fn` converts to
  the plain function type of its signature, and no plain function converts to
  `worker fn`. `start` and `parallel` therefore take a worker alone.
- `sema_check_worker` of `src/antic/sema_thread.c` checks the declaration by K-1
  and K-2. It cannot tell which call a worker is for, so a worker of one slice
  passes there, and `sema_thread_start` refuses the slice at `thread.start`.
- `sema_refuse_worker_variable` of `src/antic/sema_expr.c` refuses a module variable
  that the body of a worker names, by K-3. A function literal in that body is part of
  it, and a function the worker calls may name one.
- Workers run in the thread that calls them when a program calls one directly.

## The library

- `Atomic<T>`, `Locked<T>` and `Channel<T>` are classes. A program holds one in a
  field or a local, or behind a pointer, and threads share it through its address.
  `let b = a` of an `Atomic` copies the value, and the two then count apart.
- `Atomic<T>` and `Locked<T>` keep their alignment in a packed type, by the mark
  `shared` of the aggregate that `sema_is_shared` sets, T022. `sema_refuse_thread_copy`
  checks their argument at each use and in each copy of a generic: an integer
  type for `Atomic`, and a type that may be sent for `Channel`.
- `Locked<T>` starts at the default of `T`, by T-15. A field of a type parameter
  takes that default in each copy, and a type without one is refused at the
  literal.
- The operations of `Atomic` name the functions of `src/rt/atomic.c`. The emitter
  writes a call of one as the atomic instruction of its width.
- The functions of the library read a value of `T` through its address, since a
  plain read of a type parameter moves it.
- `parallel` allocates the results and hands the runtime one function that knows
  the types, `ChunkCall<T, R>.run`.
- A dev build checks `size` of `parallel` at the call, so the trap names the line of
  the program. A constant below 1 is refused.

## The job

- A `Job<R>` holds a handle of the one kind `jobs`. Every copy of the generic
  shares that kind, so a program could write the handle of a `Job<int>` into a
  `Job<str>`. The state behind the handle is a `JobResult<R>`, a class whose table
  tells its `R`. `join` checks it with `as?` and stops at a wrong one as at a
  stale handle.
- The exit ends an open job without waiting for its worker, by K-10. A job that
  no thread took is freed. The state of one that runs stays, since its worker
  still writes it, and the leak check passes over it.

## The pool

`src/rt/threads.c` holds the pool for the rules K-4, K-5 and K-10.
`tests/unit/test_threads.c` runs one case per process, and `run_rt_threads.cmake`
runs each case on pools of different sizes. The program builds with the seam of
`src/rt/fault.h`, which refuses the memory of a thread and of a job.

- The pool starts at the first call and lives for the program. A pool of N threads
  runs N jobs at once, by K-10. The caller of `parallel` takes chunks as well,
  beside N - 1 threads of the pool. A pool of one thread still has one for a job.
  The program may send that job what it waits for before it joins it. Two jobs that
  wait for each other need two threads.
- `anti_rt_parallel` cuts the slice into chunks of the size the caller gives. No
  count of threads or processors changes a chunk.
- A call that meets a busy pool runs its chunks in the thread that asked for them.
  That covers a chunk that splits a slice itself, which would otherwise wait for a
  pool that only it could free.
- `anti_rt_job_start` gives one function and its context to the pool.
  `anti_rt_job_wait` waits for the job and runs it itself when no thread has
  taken it. `anti_rt_job_drop` ends it at exit without waiting.
