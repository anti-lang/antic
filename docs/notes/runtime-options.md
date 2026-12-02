# The options of the runtime

The choices inside `src/rt/conf.c` and the pass over the arguments in
`src/rt/start.c`. The rule is `B-12` of `docs/v2-spec.md`.

## The pass over the arguments

`src/rt/start.c` walks the arguments once. An argument that does not start
with `--anti.` moves down into the slice that `main` receives, and the order
of those is the order they came in. `anti_rt_conf_option` of `src/rt/conf.c`
takes every other one. It compares the bytes up to the first `=` with the
three names. A name it does not have and a value an option does not take end
the program with status 70, through the failure routine of the runtime.

An option given twice takes its last value. `--anti.backtrace` takes no
value, since it only turns the frames on. A number is read digit by digit
against its bound, so every target takes the same texts.

## Who reads a value

Each value stands before `main` runs and never changes, so it needs no lock
and no atomic read. `anti_rt_backtrace_on` of `src/rt/backtrace.c` reads
`anti_rt_option_backtrace` beside the default of the build.
`worker_count` of `src/rt/threads.c` asks `anti_rt_conf_threads`, and takes
the processors of the machine for 0. The seed goes through
`anti_rt_hash_seed_set` of `src/rt/hash.c`, which any thread reads.

A library for C has no `main` of Anti, so it reads no option.
