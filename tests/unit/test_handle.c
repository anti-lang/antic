/* The table of the handles, src/rt/handle.c, behind `anti.lang.Handle` of
   the rules LIB-2 and LIB-3. The program runs the case its argument names,
   and tests/runners/run_rt_handles.cmake compares what each case reports.
   The runtime builds with the seam of src/rt/fault.h, so a case refuses the
   memory of the table through the variable ANTI_FAULT. The program is a dev
   build, by the default of the backtraces that it defines. */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../binary_stdio.h"
#include "atomic.h"
#include "check.h"
#include "handle.h"
#include "platform.h"
#include "trace.h"

int check_failures;

/* What the pass over the whole program writes into a dev build. */
const struct anti_backtrace_default anti_rt_backtrace_default = {1};

/* DESIGN: the frames of a stale handle hold addresses, and the runner
   compares whole texts, so this program captures none. The test
   handles_stale reads the frames of an Anti program. */
bool anti_rt_backtrace_on(void)
{
    return false;
}

void anti_rt_trace_frame(uint64_t address, struct anti_raw_frame *out)
{
    memset(out, 0, sizeof *out);
    out->address = address;
}

unsigned char *anti_rt_trace_text(const struct anti_raw_frame *frames,
                                  int64_t count)
{
    CHECK(frames != NULL && count >= 0);
    return NULL;
}

enum { THREADS = 4, ROUNDS = 2000, HELD = 8, FIRST_ROOM = 16 };

static const char *const names[] = {"one", "two", "three", "four"};

static void close_named(void *value)
{
    printf("close %s\n", (const char *)value);
}

static void close_nothing(void *value)
{
    CHECK(value != NULL);
}

/* Two types that close alike. */
static const char lamps;
static const char bulbs;
static const char reels;

static struct anti_handle lamp(const char *name)
{
    return anti_rt_handle_open(&lamps, (void *)(uintptr_t)name, close_named,
                               NULL, 0);
}

static const char *get(const void *kind, struct anti_handle h)
{
    return anti_rt_handle_get(kind, h.index, h.generation,
                              (const unsigned char *)"Lamp.on", 7);
}

static const char *take(const void *kind, struct anti_handle h)
{
    return anti_rt_handle_take(kind, h.index, h.generation,
                               (const unsigned char *)"Lamp.unload", 11);
}

/* Each handle gives its own value, and an entry that closed opens again
   under another generation. */
static void values(void)
{
    struct anti_handle h[3];
    struct anti_handle again;
    int i;

    for (i = 0; i < 3; i++) {
        h[i] = lamp(names[i]);
        CHECK(h[i].generation > 0);
    }
    for (i = 0; i < 3; i++) {
        CHECK(get(&lamps, h[i]) == names[i]);
    }
    CHECK(take(&lamps, h[1]) == names[1]);
    CHECK(get(&lamps, h[0]) == names[0]);
    CHECK(get(&lamps, h[2]) == names[2]);
    again = lamp(names[3]);
    CHECK(again.index == h[1].index);
    CHECK(again.generation != h[1].generation);
    CHECK(get(&lamps, again) == names[3]);
    CHECK(take(&lamps, h[0]) == names[0]);
    CHECK(take(&lamps, h[2]) == names[2]);
    CHECK(take(&lamps, again) == names[3]);
}

/* The entries still open close at exit, the newest first, and one with a
   report is named. The entry that was taken does not close. */
static void close_at_exit(void)
{
    static const char report[] = "a `Reel` was never closed";
    struct anti_handle taken;

    lamp(names[0]);
    taken = lamp(names[1]);
    anti_rt_handle_open(&reels, (void *)(uintptr_t)names[2], close_named,
                        (const unsigned char *)report,
                        (int64_t)sizeof report - 1);
    lamp(names[3]);
    take(&lamps, taken);
}

/* A close that opens a handle, which closes next. */
static void close_and_open(void *value)
{
    close_named(value);
    lamp("the one of a close");
}

static void close_opens(void)
{
    lamp(names[0]);
    anti_rt_handle_open(&reels, (void *)(uintptr_t)names[1], close_and_open,
                        NULL, 0);
}

/* A handle that an exit function of the program opens after the table
   closed the others. */
static void open_late(void)
{
    printf("late\n");
    lamp(names[1]);
}

static void open_at_exit(void)
{
    CHECK(atexit(open_late) == 0);
    lamp(names[0]);
}

/* Entries that open and close in turn use the room they have. */
static void no_room_taken(void)
{
    struct anti_handle h[FIRST_ROOM];
    int round;
    int i;

    for (round = 0; round < 100; round++) {
        for (i = 0; i < FIRST_ROOM; i++) {
            h[i] = lamp(names[i % 4]);
        }
        for (i = 0; i < FIRST_ROOM; i++) {
            CHECK(get(&lamps, h[i]) == names[i % 4]);
            CHECK(take(&lamps, h[i]) == names[i % 4]);
        }
    }
}

/* One entry more than the first room holds. */
static void grows(void)
{
    struct anti_handle h[FIRST_ROOM + 1];
    int i;

    for (i = 0; i <= FIRST_ROOM; i++) {
        h[i] = lamp(names[i % 4]);
    }
    for (i = 0; i <= FIRST_ROOM; i++) {
        CHECK(take(&lamps, h[i]) == names[i % 4]);
    }
}

static int64_t ended;
static int64_t wrong;

/* Open, read and close handles of values of this thread alone, while the
   other threads do the same, so the table grows and shrinks under every
   call. */
static void turn(void)
{
    int64_t values_held[HELD];
    struct anti_handle h[HELD];
    int64_t bad = 0;
    int round;
    int i;

    for (round = 0; round < ROUNDS; round++) {
        for (i = 0; i < HELD; i++) {
            h[i] = anti_rt_handle_open(&lamps, &values_held[i],
                                       close_nothing, NULL, 0);
        }
        for (i = 0; i < HELD; i++) {
            bad += (const void *)get(&lamps, h[i]) != &values_held[i];
        }
        for (i = HELD - 1; i >= 0; i--) {
            bad += (const void *)take(&lamps, h[i]) != &values_held[i];
        }
    }
    anti_rt_atomic_add(&wrong, (int64_t)sizeof wrong, bad);
    anti_rt_atomic_add(&ended, (int64_t)sizeof ended, 1);
}

static void threads(void)
{
    int i;

    for (i = 0; i < THREADS; i++) {
        CHECK(anti_rt_thread_start(turn) == 0);
    }
    while (anti_rt_atomic_load(&ended, (int64_t)sizeof ended) < THREADS) {
        anti_rt_sleep(1000000);
    }
    CHECK(anti_rt_atomic_load(&wrong, (int64_t)sizeof wrong) == 0);
}

/* The stale handles, each of which ends the program. */

static void stale_closed(void)
{
    struct anti_handle h = lamp(names[0]);

    take(&lamps, h);
    get(&lamps, h);
}

static void stale_reopened(void)
{
    struct anti_handle h = lamp(names[0]);

    take(&lamps, h);
    lamp(names[1]);
    get(&lamps, h);
}

static void stale_closed_twice(void)
{
    struct anti_handle h = lamp(names[0]);

    take(&lamps, h);
    take(&lamps, h);
}

static void stale_empty(void)
{
    struct anti_handle none = {0, 0};

    lamp(names[0]);
    get(&lamps, none);
}

static void stale_empty_without_a_table(void)
{
    struct anti_handle none = {0, 0};

    get(&lamps, none);
}

static void stale_kind(void)
{
    get(&bulbs, lamp(names[0]));
}

static void stale_below(void)
{
    struct anti_handle h = lamp(names[0]);

    h.index = -1;
    get(&lamps, h);
}

static void stale_past_the_end(void)
{
    struct anti_handle h = lamp(names[0]);

    h.index = 1;
    get(&lamps, h);
}

/* The generation that the closed entry opens with next. */
static void stale_not_open_yet(void)
{
    struct anti_handle h = lamp(names[0]);

    take(&lamps, h);
    h.generation++;
    get(&lamps, h);
}

static const struct {
    const char *name;
    void (*run)(void);
} cases[] = {
    {"values", values},
    {"close_at_exit", close_at_exit},
    {"close_opens", close_opens},
    {"open_at_exit", open_at_exit},
    {"no_room_taken", no_room_taken},
    {"grows", grows},
    {"threads", threads},
    {"stale_closed", stale_closed},
    {"stale_reopened", stale_reopened},
    {"stale_closed_twice", stale_closed_twice},
    {"stale_empty", stale_empty},
    {"stale_empty_without_a_table", stale_empty_without_a_table},
    {"stale_kind", stale_kind},
    {"stale_below", stale_below},
    {"stale_past_the_end", stale_past_the_end},
    {"stale_not_open_yet", stale_not_open_yet},
};

int main(int argc, char **argv)
{
    size_t i;

    for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        if (argc == 2 && strcmp(argv[1], cases[i].name) == 0) {
            cases[i].run();
            return check_failures != 0;
        }
    }
    fprintf(stderr, "no such case\n");
    return 2;
}
