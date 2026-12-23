/* The start of the runtime: the flags that say it began and ran, the
   clock of the program, the seed of the hashing collections, and the
   option of the backtrace that src/rt/conf.c sets. */

#include "atomic.h"
#include "hash.h"
#include "platform.h"
#include "rt.h"

/* 1 once anti_rt_init began, and 1 once it ran. main, or the constructor
   of a library for C, calls it before the program starts a thread. Two
   libraries for C in one program each bring the constructor, so the
   second call returns at once. A thread of the host may read ready while
   a library loads, so both are atomic. */
static int64_t started;
static int64_t ready;

/* The reading of the monotonic clock at the start. main, or the
   constructor of a library for C, writes it before the program starts a
   thread. */
static int64_t origin;

int anti_rt_option_backtrace;

/* DESIGN: the thread of the first anti_rt_init marks itself, since main
   calls it before the program starts a thread. A flag of the thread asks
   the system nothing, so the one answer holds on all six targets. */
static _Thread_local int main_thread;

void anti_rt_init(void)
{
    if (anti_rt_atomic_compare_swap(&started, (int64_t)sizeof started, 0,
                                    1) == 0) {
        return;
    }
    main_thread = 1;
    origin = anti_rt_monotonic();
    anti_rt_hash_seed_start();
    anti_rt_atomic_store(&ready, (int64_t)sizeof ready, 1);
}

int64_t anti_rt_since_start(void)
{
    return anti_rt_monotonic() - origin;
}

int anti_rt_ready(void)
{
    return (int)anti_rt_atomic_load(&ready, (int64_t)sizeof ready);
}

int anti_rt_main_thread(void)
{
    return main_thread;
}
