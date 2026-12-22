/* The record of the lock orders of src/rt/lock.c, which a dev build takes
   its locks through. The program runs the case its argument names, and
   tests/runners/run_rt_lock.cmake compares what each case reports. The
   sites are texts of the test, since the runtime prints them as they come.
   lock.c builds with calloc named after the stand-in below, which refuses
   on request. */

#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../binary_stdio.h"
#include "check.h"
#include "fail.h"
#include "lock.h"
#include "platform.h"

int check_failures;

/* The trap of src/rt/trap.c, without its frames. */
void anti_rt_trap(const char *format, ...)
{
    va_list rest;

    va_start(rest, format);
    fputs("trap: ", stderr);
    vfprintf(stderr, format, rest);
    fputc('\n', stderr);
    va_end(rest);
    abort();
}

void *refused_calloc(size_t count, size_t size);

static int refuse;

void *refused_calloc(size_t count, size_t size)
{
    return refuse ? NULL : calloc(count, size);
}

/* DEEP is more than the 32 locks of a thread whose order is recorded, and
   MANY locks held at once make 66 pairs, past the half of the first table
   of 64. */
enum { LOCKS = 4, DEEP = 40, MANY = 12, ROUNDS = 20000 };

static struct anti_rt_word lock[LOCKS];
static struct anti_rt_word many[DEEP];

/* The names of the four locks. */
static const char *const names[LOCKS] = {"red", "blue", "green", "white"};

static void lock_at(struct anti_rt_word *word, const char *name,
                    const char *site)
{
    anti_rt_lock_place(name, site, 7);
    anti_rt_mutex_lock(word);
}

static void take(int which, const char *site)
{
    lock_at(&lock[which], names[which], site);
}

static void give(int which) { anti_rt_mutex_unlock(&lock[which]); }

/* Take first and then second while it is held, and give both back. */
static void nest(int first, const char *at_first, int second,
                 const char *at_second)
{
    take(first, at_first);
    take(second, at_second);
    give(second);
    give(first);
}

/* Two threads, one after the other. ended counts those that returned,
   under the lock of the monitor. */
static struct anti_rt_monitor *shared;
static int ended;
static int64_t counted;

static void end_thread(void)
{
    anti_rt_monitor_hold(shared);
    ended++;
    anti_rt_monitor_wake_all(shared, 0);
    anti_rt_monitor_release(shared);
}

static void await(int threads)
{
    anti_rt_monitor_hold(shared);
    while (ended < threads) {
        anti_rt_monitor_wait(shared, 0);
    }
    anti_rt_monitor_release(shared);
}

static void forward(void)
{
    nest(0, "forward:1", 1, "forward:2");
    end_thread();
}

static void backward(void)
{
    nest(1, "backward:1", 0, "backward:2");
    end_thread();
}

static void two_threads(void)
{
    CHECK(anti_rt_thread_start(forward) == 0);
    await(1);
    CHECK(anti_rt_thread_start(backward) == 0);
    await(2);
}

static void count(void)
{
    int i;

    for (i = 0; i < ROUNDS; i++) {
        take(0, "count");
        counted++;
        give(0);
    }
    end_thread();
}

/* Two threads add under one lock, and no addition is lost. */
static void excludes(void)
{
    CHECK(anti_rt_thread_start(count) == 0);
    CHECK(anti_rt_thread_start(count) == 0);
    await(2);
    take(0, "main");
    CHECK(counted == 2 * ROUNDS);
    give(0);
}

/* Each pair of a ring of three locks is taken in one order alone. */
static void ring(void)
{
    nest(0, "ring:1", 1, "ring:2");
    nest(1, "ring:3", 2, "ring:4");
    nest(2, "ring:5", 0, "ring:6");
}

/* Both orders of a pair run twice, and a second pair of the same locks
   with a third has a conflict of its own. */
static void once(void)
{
    nest(0, "once:1", 1, "once:2");
    nest(1, "once:3", 0, "once:4");
    nest(0, "once:5", 1, "once:6");
    nest(1, "once:7", 0, "once:8");
    nest(0, "once:9", 2, "once:10");
    nest(2, "once:11", 0, "once:12");
}

/* A lock that its owner ended has no order left, and its memory may hold
   another one. */
static void destroyed(void)
{
    anti_rt_mutex_destroy(&lock[3]);
    nest(0, "destroyed:1", 1, "destroyed:2");
    anti_rt_mutex_destroy(&lock[0]);
    nest(1, "destroyed:3", 0, "destroyed:4");
}

/* The locks of a thread leave its stack in any order, so the third one
   here is taken under the second alone. */
static void given_out_of_order(void)
{
    take(0, "given:1");
    take(1, "given:2");
    give(0);
    take(2, "given:3");
    give(1);
    give(2);
    nest(2, "given:4", 0, "given:5");
}

/* A thread that takes a lock it holds would wait for itself. */
static void same_twice(void)
{
    take(1, "twice:1");
    take(0, "twice:2");
    take(1, "twice:3");
}

/* [K-11]. A lock without a place, as a release module takes it, leaves no
   record. */
static void without_a_place(void)
{
    anti_rt_mutex_lock(&lock[0]);
    take(1, "without:1");
    give(1);
    anti_rt_mutex_unlock(&lock[0]);
    nest(1, "without:2", 0, "without:3");
    anti_rt_mutex_lock(&lock[0]);
    anti_rt_mutex_unlock(&lock[0]);
}

/* The locks past the 32nd are given back without a record. */
static void deep(void)
{
    int round;
    int i;

    for (round = 0; round < 2; round++) {
        for (i = 0; i < DEEP; i++) {
            lock_at(&many[i], "many", "deep");
        }
        for (i = DEEP - 1; i >= 0; i--) {
            anti_rt_mutex_unlock(&many[i]);
        }
    }
    lock_at(&many[DEEP - 1], "many", "deep:last");
    lock_at(&many[DEEP - 2], "many", "deep:before");
    anti_rt_mutex_unlock(&many[DEEP - 2]);
    anti_rt_mutex_unlock(&many[DEEP - 1]);
}

/* The table grows past its first 64 records and keeps the ones it held. */
static void grows(void)
{
    static char sites[MANY][8];
    int i;

    for (i = 0; i < MANY; i++) {
        snprintf(sites[i], sizeof sites[i], "grow:%d", i);
        lock_at(&many[i], "many", sites[i]);
    }
    for (i = MANY - 1; i >= 0; i--) {
        anti_rt_mutex_unlock(&many[i]);
    }
    lock_at(&many[1], "many", "back:1");
    lock_at(&many[0], "many", "back:0");
    anti_rt_mutex_unlock(&many[0]);
    anti_rt_mutex_unlock(&many[1]);
}

/* A table without memory ends the program before the thread waits. */
static void no_memory(void)
{
    refuse = 1;
    nest(0, "memory:1", 1, "memory:2");
}

static const struct {
    const char *name;
    void (*run)(void);
} cases[] = {
    {"two_threads", two_threads}, {"excludes", excludes},
    {"ring", ring},               {"once", once},
    {"destroyed", destroyed},     {"given_out_of_order", given_out_of_order},
    {"same_twice", same_twice},   {"deep", deep},
    {"grows", grows},             {"no_memory", no_memory},
    {"without_a_place", without_a_place}
};

int main(int argc, char **argv)
{
    size_t i;

    shared = anti_rt_monitor_new();
    CHECK(shared != NULL);
    for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        if (argc == 2 && strcmp(argv[1], cases[i].name) == 0) {
            cases[i].run();
            return check_failures != 0;
        }
    }
    fprintf(stderr, "no such case\n");
    return 2;
}
