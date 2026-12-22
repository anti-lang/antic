/* The table of the handles of the library: an index and a generation name
   an entry, a stale handle ends the program, and the entries still open at
   exit are closed. */

#include <stdbool.h>
#include <stdlib.h>

#include "fail.h"
#include "fault.h"
#include "grow.h"
#include "handle.h"
#include "platform.h"
#include "trace.h"

/* No entry. */
#define NONE (-1)

/* The entries the first growth makes room for. */
#define FIRST_ROOM 16

/* The most frames that a stale handle writes, as anti.lang.StackTrace
   keeps. */
#define FRAMES 64

/* DESIGN: a closed entry keeps its place and its generation grows by one,
   so a handle that named the entry before never matches again. The
   generation is of 64 bits and no program closes one entry often enough to
   come back to an old one. An entry starts at the generation 1, so the
   empty handle `Handle { }`, whose two members are 0, names none.

   DESIGN: the members of `Handle` are visible to a program, as those of
   every struct are, so a program can write any two numbers into one. The
   kind, an address that the module of the type keeps private, is compared
   as well. A handle of another type is therefore a stale one, and no
   operation reads the value of an entry as a value of the wrong type. */
struct entry {
    int64_t generation;
    const void *kind;       /* NULL while the entry is closed */
    void *value;
    anti_rt_handle_close *close;
    const unsigned char *report;
    int64_t report_length;
    int64_t older;          /* the open entry opened before this one */
    int64_t newer;          /* the one after it, or the next closed entry */
};

/* DESIGN: the lock ANTI_RT_LOCK_HANDLES guards everything below. A handle
   is not sendable, by K-1, yet a program may hold one in a module variable
   that a function of another thread reads, so every call takes the lock. A
   call on an open entry holds it for the compare alone and allocates
   nothing. The lock covers the entry and not the value: a thread that
   closes a value while another uses it is a race of the program. */
static struct entry *entries;
static int64_t room;            /* the bytes at entries */
static int64_t count;
static int64_t newest = NONE;   /* the open entry opened last */
static int64_t closed = NONE;   /* the closed entry that opens next */
static bool registered;         /* whether close_all runs at exit */
static bool exiting;            /* whether close_all ever began */

/* The number of the thread that runs close_all, once exiting is set.

   DESIGN: the table holds it and no thread-local variable does. The first
   access of one takes a block of the heap where the system keeps them
   there, and the leak check would report the block of a thread that is
   neither the one of main nor a worker of the pool, such as the one that
   runs the functions of the signals. Two threads that exit at once run
   close_all one after the other, since it registers again at its end
   alone. The later one is then the thread that closes, and the earlier
   one may wait, as the process ends with the later one. */
static uint64_t closer;

/* The nanoseconds of one wait of a thread that the exit outruns. */
#define EXIT_WAIT 1000000000

/* Whether the build is a dev build. The pass over the whole program writes
   the default of the backtraces, which is on in dev mode alone. */
static bool dev_build(void)
{
    return anti_rt_backtrace_default.on != 0;
}

/* End the program for a handle that names no open entry of its kind. The
   caller holds no lock.

   DESIGN: B-2 gives a trap the word `trap:`, its check and the frames,
   and an abort. The runtime knows no position of the call, so the frames
   stand for it. A release build writes the line of every failure of the
   runtime and aborts too, as `send` on a closed channel does by K-8. The
   handles still open are not closed, since no exit runs. */
static _Noreturn void stale(const unsigned char *operation, int64_t length)
{
    uint64_t addresses[FRAMES];
    struct anti_raw_frame frames[FRAMES];
    unsigned char *text = NULL;
    int width = anti_rt_print_width(length);
    int64_t n;
    int64_t i;

    if (anti_rt_backtrace_on()) {
        n = anti_rt_trace_walk(addresses, FRAMES, 0);
        for (i = 0; i < n; i++) {
            anti_rt_trace_frame(addresses[i], &frames[i]);
        }
        text = anti_rt_trace_text(frames, n);
    }
    anti_rt_fail_abort("%s: stale handle in `%.*s`%s%s",
                       dev_build() ? "trap" : "anti", width,
                       (const char *)operation,
                       text != NULL && text[0] != 0 ? "\n" : "",
                       text != NULL ? (const char *)text : "");
}

/* What a call does whose handle names no open entry of its kind. The
   caller holds the lock, which this gives back.

   DESIGN: an exit closes the handles while other threads still run, so a
   handle that was right a moment ago is stale on them, and no fault of the
   program made it so. By E-6 and K-10 the process ends with the status it
   was given, which an abort here would replace. Such a thread waits for the
   process to end and never returns to the program. The wait also covers a
   handle that was stale before the exit, since the table keeps no record
   of why an entry closed. The thread that closes is the one the process
   waits for, so a stale handle there ends the program as ever. */
static _Noreturn void refuse(const unsigned char *operation, int64_t length)
{
    bool waits = exiting && closer != anti_rt_thread_number();

    anti_rt_lock_release(ANTI_RT_LOCK_HANDLES);
    if (waits) {
        for (;;) {
            anti_rt_sleep(EXIT_WAIT);
        }
    }
    stale(operation, length);
}

/* The open entry of kind that the two numbers name, or NULL. */
static struct entry *find(const void *kind, int64_t index, int64_t generation)
{
    struct entry *e;

    if (index < 0 || index >= count) {
        return NULL;
    }
    e = &entries[index];
    return e->generation == generation && e->kind == kind ? e : NULL;
}

/* End the entry e, which is open, and give its value. */
static void *close_entry(struct entry *e)
{
    int64_t index = e - entries;

    if (e->newer == NONE) {
        newest = e->older;
    } else {
        entries[e->newer].older = e->older;
    }
    if (e->older != NONE) {
        entries[e->older].newer = e->newer;
    }
    e->generation++;
    e->kind = NULL;
    e->newer = closed;
    closed = index;
    return e->value;
}

/* DESIGN: the handles close in the order opposite to the one they opened
   in, so a texture closes before the window it stands on. The lock is
   given back before each close, which may use handles of its own. An entry
   that a close opens is the newest and closes next. The function registers
   again for a handle that opens after it, in an exit function that the
   program registered earlier. exiting stays set after the last close, since
   the exit goes on. */
static void close_all(void)
{
    struct entry e;

    for (;;) {
        anti_rt_lock_hold(ANTI_RT_LOCK_HANDLES);
        exiting = true;
        closer = anti_rt_thread_number();
        if (newest == NONE) {
            registered = false;
            anti_rt_lock_release(ANTI_RT_LOCK_HANDLES);
            return;
        }
        e = entries[newest];
        close_entry(&entries[newest]);
        anti_rt_lock_release(ANTI_RT_LOCK_HANDLES);
        if (e.report_length > 0 && dev_build()) {
            anti_rt_note("anti: %.*s", anti_rt_print_width(e.report_length),
                         (const char *)e.report);
        }
        e.close(e.value);
    }
}

/* DESIGN: the first handle registers close_all, after main began. The leak
   check of --memory-checks registers before main, so it runs after every
   close, and what a close frees is no leak. */
struct anti_handle anti_rt_handle_open(const void *kind, void *value,
                                       anti_rt_handle_close *close,
                                       const unsigned char *report,
                                       int64_t report_length)
{
    struct anti_handle made;
    struct entry *e;

    anti_rt_lock_hold(ANTI_RT_LOCK_HANDLES);
    if (!registered) {
        if (ANTI_FAULT(ALLOC, -1, atexit(close_all)) != 0) {
            anti_rt_fail_memory("for the close of the handles");
        }
        registered = true;
    }
    made.index = closed;
    if (closed != NONE) {
        closed = entries[closed].newer;
    } else {
        int64_t size = (int64_t)sizeof *entries;
        void *grown = anti_rt_reserve(entries, &room, count * size, size,
                                      FIRST_ROOM * size);
        if (grown == NULL) {
            anti_rt_fail_memory("for the table of the handles");
        }
        entries = grown;
        made.index = count++;
        entries[made.index].generation = 1;
    }
    e = &entries[made.index];
    e->kind = kind;
    e->value = value;
    e->close = close;
    e->report = report;
    e->report_length = report_length;
    e->older = newest;
    e->newer = NONE;
    if (newest != NONE) {
        entries[newest].newer = made.index;
    }
    newest = made.index;
    made.generation = e->generation;
    anti_rt_lock_release(ANTI_RT_LOCK_HANDLES);
    return made;
}

void *anti_rt_handle_get(const void *kind, int64_t index,
                         int64_t generation, const unsigned char *operation,
                         int64_t operation_length)
{
    const struct entry *e;
    void *value;

    anti_rt_lock_hold(ANTI_RT_LOCK_HANDLES);
    e = find(kind, index, generation);
    if (e == NULL) {
        refuse(operation, operation_length);
    }
    value = e->value;
    anti_rt_lock_release(ANTI_RT_LOCK_HANDLES);
    return value;
}

void *anti_rt_handle_take(const void *kind, int64_t index,
                          int64_t generation, const unsigned char *operation,
                          int64_t operation_length)
{
    struct entry *e;
    void *value;

    anti_rt_lock_hold(ANTI_RT_LOCK_HANDLES);
    e = find(kind, index, generation);
    if (e == NULL) {
        refuse(operation, operation_length);
    }
    value = close_entry(e);
    anti_rt_lock_release(ANTI_RT_LOCK_HANDLES);
    return value;
}
