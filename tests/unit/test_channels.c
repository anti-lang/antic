/* The channels of src/rt/sync.c, which `thread.Channel<T>` of the rule K-8
   stands on. The program runs the case its
   argument names, and tests/runners/run_rt_channels.cmake compares what each
   case reports. The runtime builds with the seam of src/rt/fault.h, so a
   case refuses its memory or its lock through the variable ANTI_FAULT. */

#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../binary_stdio.h"
#include "atomic.h"
#include "check.h"
#include "fail.h"
#include "platform.h"
#include "sync.h"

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

enum { THREADS = 4, EACH = 2000 };

/* A value of three words, which a channel copies whole. */
struct reading {
    int64_t sensor;
    double value;
    const char *unit;
};

static void *shared;

/* A channel with the memory of its values, as `Channel` of anti.thread makes
   it, and its end. A size or a capacity that the runtime refuses never
   reaches the memory. */
static void *values;

static void *new_channel(int64_t size, int64_t capacity)
{
    void *c = anti_rt_chan_new(size, capacity);

    values = malloc((size_t)(size * capacity));
    CHECK(values != NULL);
    anti_rt_chan_room(c, values);
    return c;
}

static void delete_channel(void *c)
{
    anti_rt_chan_delete(c);
    free(values);
    values = NULL;
}

/* Copy the next value into out and give out, or NULL once the channel is
   closed and empty. */
static void *receive(void *c, void *out, size_t size)
{
    const void *at = anti_rt_chan_recv_begin(c);

    if (at == NULL) {
        return NULL;
    }
    memcpy(out, at, size);
    anti_rt_chan_recv_end(c);
    return out;
}

/* What the threads of a case say about themselves, under the lock of
   seen. */
static struct anti_rt_monitor *seen;
static int64_t sent;
static int64_t ended;
static int64_t sum;
static int64_t nothing;

static void say(int64_t *count, int64_t add)
{
    anti_rt_monitor_hold(seen);
    *count += add;
    anti_rt_monitor_wake_all(seen, 0);
    anti_rt_monitor_release(seen);
}

/* Wait until count is want or more, and give it. */
static int64_t await(const int64_t *count, int64_t want)
{
    int64_t got;

    anti_rt_monitor_hold(seen);
    while (*count < want) {
        anti_rt_monitor_wait(seen, 0);
    }
    got = *count;
    anti_rt_monitor_release(seen);
    return got;
}

static void send_one(int64_t value)
{
    anti_rt_chan_send(shared, &value);
}

/* The next value of shared, or -1 once it is closed and empty. */
static int64_t next(void)
{
    int64_t value = 0;
    void *got = receive(shared, &value, sizeof value);

    CHECK(got == NULL || got == &value);
    return got == NULL ? -1 : value;
}

static void start(void (*body)(void))
{
    CHECK(anti_rt_thread_start(body) == 0);
}

/* The oldest value comes first, past the end of the ring as well. */
static void order(void)
{
    int64_t round;
    int64_t i;

    shared = new_channel(sizeof(int64_t), 3);
    for (round = 0; round < 5; round++) {
        for (i = 0; i < 2; i++) {
            send_one(round * 10 + i);
        }
        for (i = 0; i < 2; i++) {
            CHECK(next() == round * 10 + i);
        }
    }
    delete_channel(shared);
}

/* A value is copied in and out by its size, so the sender may change its
   own after the send. */
static void copies(void)
{
    struct reading in = {7, 20.5, "C"};
    struct reading out = {0, 0.0, NULL};
    void *c = new_channel(sizeof in, 1);

    anti_rt_chan_send(c, &in);
    in.sensor = 8;
    CHECK(receive(c, &out, sizeof out) == &out);
    CHECK(out.sensor == 7 && out.value > 20.4 && out.value < 20.6);
    CHECK(strcmp(out.unit, "C") == 0);
    delete_channel(c);
    anti_rt_chan_delete(NULL);
}

static void send_five(void)
{
    int64_t i;

    for (i = 0; i < 5; i++) {
        send_one(i);
        say(&sent, 1);
    }
    say(&ended, 1);
}

/* A sender stops at a channel that is full and goes on once a value
   left it. */
static void full(void)
{
    int64_t i;

    shared = new_channel(sizeof(int64_t), 2);
    start(send_five);
    CHECK(await(&sent, 2) == 2);
    CHECK(next() == 0);
    CHECK(await(&sent, 3) == 3);
    for (i = 1; i < 5; i++) {
        CHECK(next() == i);
    }
    await(&ended, 1);
    delete_channel(shared);
}

static void receive_all(void)
{
    int64_t value;

    while ((value = next()) >= 0) {
        say(&sum, value);
    }
    say(&nothing, 1);
    say(&ended, 1);
}

/* A receiver of an empty channel waits for the value of a later send. */
static void empty(void)
{
    shared = new_channel(sizeof(int64_t), 2);
    start(receive_all);
    send_one(41);
    CHECK(await(&sum, 41) == 41);
    send_one(1);
    CHECK(await(&sum, 42) == 42);
    anti_rt_chan_close(shared);
    await(&ended, 1);
    CHECK(nothing == 1);
    delete_channel(shared);
}

/* A close keeps what the channel holds, and a second one changes
   nothing. */
static void close_keeps_the_values(void)
{
    shared = new_channel(sizeof(int64_t), 4);
    send_one(1);
    send_one(2);
    anti_rt_chan_close(shared);
    anti_rt_chan_close(shared);
    CHECK(next() == 1);
    CHECK(next() == 2);
    CHECK(next() == -1);
    CHECK(next() == -1);
    delete_channel(shared);
}

/* A close wakes every receiver that waits, and each gets nothing. */
static void close_wakes_the_receivers(void)
{
    int i;

    shared = new_channel(sizeof(int64_t), 1);
    for (i = 0; i < THREADS; i++) {
        start(receive_all);
    }
    anti_rt_chan_close(shared);
    await(&ended, THREADS);
    CHECK(nothing == THREADS && sum == 0);
    delete_channel(shared);
}

static void send_two(void)
{
    send_one(1);
    say(&sent, 1);
    send_one(2);
    say(&ended, 1);
}

/* A sender that waits for room ends the program once the channel is
   closed, as a send after the close does. */
static void close_ends_a_waiting_sender(void)
{
    shared = new_channel(sizeof(int64_t), 1);
    start(send_two);
    CHECK(await(&sent, 1) == 1);
    anti_rt_chan_close(shared);
    await(&ended, 1);
}

static void send_after_close(void)
{
    shared = new_channel(sizeof(int64_t), 1);
    anti_rt_chan_close(shared);
    send_one(1);
}

/* The thread that sends the values from base up. */
static int64_t bases;

static void send_each(void)
{
    int64_t base = anti_rt_atomic_add(&bases, 8, EACH);
    int64_t i;

    for (i = 0; i < EACH; i++) {
        send_one(base + i);
    }
    say(&sent, EACH);
}

static void receive_each(void)
{
    int64_t value;
    int64_t own = 0;

    while ((value = next()) >= 0) {
        own += value;
    }
    say(&sum, own);
    say(&ended, 1);
}

/* Each value of several senders reaches one of several receivers. */
static void several(void)
{
    int64_t all = (int64_t)THREADS * EACH;
    int i;

    shared = new_channel(sizeof(int64_t), 3);
    for (i = 0; i < THREADS; i++) {
        start(send_each);
        start(receive_each);
    }
    await(&sent, all);
    anti_rt_chan_close(shared);
    await(&ended, THREADS);
    CHECK(sum == all * (all - 1) / 2);
    delete_channel(shared);
}

static void no_room(void) { new_channel(sizeof(int64_t), 0); }
static void room_below_zero(void) { new_channel(sizeof(int64_t), -3); }

/* A queue that no memory holds. The product of the two would wrap. */
static void too_large(void) { new_channel(16, INT64_MAX / 8); }

static void send_without_a_queue(void) { send_one(1); }
static void recv_without_a_queue(void) { next(); }
static void close_without_a_queue(void) { anti_rt_chan_close(NULL); }

static const struct {
    const char *name;
    void (*run)(void);
} cases[] = {
    {"order", order},
    {"copies", copies},
    {"full", full},
    {"empty", empty},
    {"close_keeps_the_values", close_keeps_the_values},
    {"close_wakes_the_receivers", close_wakes_the_receivers},
    {"close_ends_a_waiting_sender", close_ends_a_waiting_sender},
    {"send_after_close", send_after_close},
    {"several", several},
    {"no_room", no_room},
    {"room_below_zero", room_below_zero},
    {"too_large", too_large},
    {"send_without_a_queue", send_without_a_queue},
    {"recv_without_a_queue", recv_without_a_queue},
    {"close_without_a_queue", close_without_a_queue}
};

int main(int argc, char **argv)
{
    size_t i;

    for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        if (argc == 2 && strcmp(argv[1], cases[i].name) == 0) {
            seen = anti_rt_monitor_new();
            CHECK(seen != NULL);
            cases[i].run();
            return check_failures != 0;
        }
    }
    fprintf(stderr, "no such case\n");
    return 2;
}
