/* The channels of the runtime. Each operation takes the handle of a
   channel, the object that anti_rt_chan_new made.

   DESIGN: a channel stands on a monitor of the platform layer, a lock
   and condition variables of the system, as the pool of src/rt/threads.c
   does. */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "fail.h"
#include "fault.h"
#include "platform.h"
#include "sync.h"

/* DESIGN: the language has no way to report these, and a program that
   reaches one cannot go on, as src/rt/threads.c decides for memory. */
static _Noreturn void fatal(const char *message)
{
    anti_rt_fail_abort("anti: %s", message);
}

/* DESIGN: a channel is a ring of capacity values of size bytes each,
   behind the lock of its monitor. A receiver waits on NOT_EMPTY and a
   sender on NOT_FULL. A close wakes both, so a receiver takes what is
   left and then gets NULL. */
enum { NOT_EMPTY, NOT_FULL };

struct channel {
    struct anti_rt_monitor *monitor;
    int64_t size;
    int64_t capacity;
    int64_t head;               /* the oldest value */
    int64_t count;
    int closed;
    unsigned char *values;
};

static struct channel *channel_of(void *handle, const char *what)
{
    if (handle == NULL) {
        fatal(what);
    }
    return handle;
}

/* A new channel of capacity values of size bytes each, on the heap.
   anti_rt_chan_delete frees it. */
void *anti_rt_chan_new(int64_t size, int64_t capacity)
{
    struct channel *ch = NULL;

    if (capacity < 1) {
        anti_rt_fail_abort("anti: a channel holds one value or more, and "
                           "this one was made for %lld",
                           (long long)capacity);
    }
    /* The bound keeps the offset of every value inside an int64_t. */
    if (size == 0 || capacity <= (INT64_MAX / 2) / size) {
        ch = ANTI_FAULT(ALLOC, NULL, malloc(sizeof *ch));
    }
    if (ch == NULL) {
        anti_rt_fail_memory("for a channel of %lld values",
                            (long long)capacity);
    }
    ch->monitor = anti_rt_monitor_new();
    if (ch->monitor == NULL) {
        fatal("no mutex for a channel");
    }
    ch->size = size;
    ch->capacity = capacity;
    ch->head = 0;
    ch->count = 0;
    ch->closed = 0;
    ch->values = NULL;
    return ch;
}

void anti_rt_chan_room(void *handle, void *values)
{
    ((struct channel *)handle)->values = values;
}

/* DESIGN: a value sent after a close would never be received. The send
   stops the program there, where a send on a full channel would
   otherwise wait for ever. */
void anti_rt_chan_send(void *handle, const void *value)
{
    struct channel *ch = channel_of(handle, "`send` on a channel that "
                                            "holds no queue");
    int64_t at;

    anti_rt_monitor_hold(ch->monitor);
    while (ch->count == ch->capacity && !ch->closed) {
        anti_rt_monitor_wait(ch->monitor, NOT_FULL);
    }
    if (ch->closed) {
        anti_rt_monitor_release(ch->monitor);
        anti_rt_trap("`send` on a closed channel");
    }
    at = (ch->head + ch->count) % ch->capacity;
    memcpy(ch->values + at * ch->size, value, (size_t)ch->size);
    ch->count++;
    anti_rt_monitor_wake_one(ch->monitor, NOT_EMPTY);
    anti_rt_monitor_release(ch->monitor);
}

/* DESIGN: the library copies the value itself, since only it knows the type
   and the runtime has no place of that type to write to. The lock stays held
   for that copy alone. */
void *anti_rt_chan_recv_begin(void *handle)
{
    struct channel *ch = channel_of(handle, "`recv` on a channel that "
                                            "holds no queue");

    anti_rt_monitor_hold(ch->monitor);
    while (ch->count == 0 && !ch->closed) {
        anti_rt_monitor_wait(ch->monitor, NOT_EMPTY);
    }
    if (ch->count > 0) {
        return ch->values + ch->head * ch->size;
    }
    anti_rt_monitor_release(ch->monitor);
    return NULL;
}

void anti_rt_chan_recv_end(void *handle)
{
    struct channel *ch = handle;

    ch->head = (ch->head + 1) % ch->capacity;
    ch->count--;
    anti_rt_monitor_wake_one(ch->monitor, NOT_FULL);
    anti_rt_monitor_release(ch->monitor);
}

/* A second close changes nothing. */
void anti_rt_chan_close(void *handle)
{
    struct channel *ch = channel_of(handle, "`close` on a channel that "
                                            "holds no queue");

    anti_rt_monitor_hold(ch->monitor);
    ch->closed = 1;
    anti_rt_monitor_wake_all(ch->monitor, NOT_EMPTY);
    anti_rt_monitor_wake_all(ch->monitor, NOT_FULL);
    anti_rt_monitor_release(ch->monitor);
}

void anti_rt_chan_delete(void *handle)
{
    struct channel *ch = handle;

    if (ch == NULL) {
        return;
    }
    anti_rt_monitor_free(ch->monitor);
    free(ch);
}
