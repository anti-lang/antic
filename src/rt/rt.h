/* The start of the runtime in src/rt/init.c, and the option of the
   backtrace that src/rt/conf.c sets. */

#ifndef ANTI_RT_H
#define ANTI_RT_H

#include <stdint.h>

/* The state of the runtime. An executable initialises it in main. A
   static or a shared library for C initialises it in a constructor that
   runs when it loads. A call after the first does nothing. */
void anti_rt_init(void);

/* 1 after anti_rt_init, else 0. The one caller is geo_ready of the
   library for C of tests/clib, whose constructor starts the runtime, and
   the C programs of the test ask it whether the start ran. */
int anti_rt_ready(void);

/* 1 on the thread that ran the first anti_rt_init, the main thread of an
   executable, else 0. `open` of anti.graphics asks it, since macOS takes
   a window from the main thread alone. */
int anti_rt_main_thread(void);

/* The nanoseconds since anti_rt_init, on the clock of anti_rt_monotonic.
   `now` of anti.time gives them. */
int64_t anti_rt_since_start(void);

/* 1 when the command line holds `--anti.backtrace`, else 0. src/rt/conf.c
   writes it before main. */
extern int anti_rt_option_backtrace;

#endif
