/* The locks of a dev build and the record of the orders in which a
   program takes them.

   DESIGN: a lock is one word of the program's own memory, the word of the
   platform layer, whose unlocked state is zero. See struct anti_rt_word
   in platform.h. */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "atomic.h"
#include "fail.h"
#include "fault.h"
#include "lock.h"
#include "platform.h"

/* The order of the locks, taken by a dev build */

/* DESIGN: a thread keeps the locks it holds on a stack of its own. Each
   time it takes one while holding others, the program records an order,
   the lock held and the lock taken, with the site of each, once per
   pair. An order whose reverse is recorded already is a conflict, which
   is reported once with both places, before the thread waits. The
   records stand in a table that ANTI_RT_LOCK_ORDERS guards, open
   addressed by the pair of addresses. A lock deeper than HELD_MAX is
   taken without a record. */
#define HELD_MAX 32

struct held {
    const void *lock;
    const char *name;
};

static _Thread_local struct held held[HELD_MAX];
static _Thread_local int64_t held_count;

/* The name and the place of the next lock, or NULL. */
static _Thread_local const char *next_name;
static _Thread_local const char *next_site;
static _Thread_local int64_t next_column;

struct order {
    const void *first;
    const void *second;
    const char *second_site;
    int reported;
};

/* A record that order_forget cleared. A search goes on past it. */
#define GONE ((const void *)1)

static struct order *orders;
static size_t order_count;
static size_t order_capacity;

static size_t order_slot(const void *first, const void *second)
{
    uint64_t h = (uint64_t)(uintptr_t)first * 0x9e3779b97f4a7c15ULL ^
                 (uint64_t)(uintptr_t)second;

    return (size_t)(h ^ (h >> 29)) & (order_capacity - 1);
}

static struct order *order_find(const void *first, const void *second)
{
    size_t i;

    if (order_capacity == 0) {
        return NULL;
    }
    for (i = order_slot(first, second); orders[i].first != NULL;
         i = (i + 1) & (order_capacity - 1)) {
        if (orders[i].first == first && orders[i].second == second) {
            return &orders[i];
        }
    }
    return NULL;
}

static void order_put(const struct order *o);

/* Double the table, which is kept at most half full. */
static void orders_grow(void)
{
    struct order *old = orders;
    size_t old_capacity = order_capacity;
    size_t capacity = old_capacity == 0 ? 64 : old_capacity * 2;
    size_t i;

    orders = ANTI_FAULT(ALLOC, NULL, calloc(capacity, sizeof *orders));
    if (orders == NULL) {
        anti_rt_fail_memory("for the order of the locks");
    }
    anti_rt_atomic_store(&order_capacity, (int64_t)sizeof order_capacity,
                         (int64_t)capacity);
    order_count = 0;
    for (i = 0; i < old_capacity; i++) {
        if (old[i].first != NULL && old[i].first != GONE) {
            order_put(&old[i]);
        }
    }
    free(old);
}

static void order_put(const struct order *o)
{
    size_t i;

    if ((order_count + 1) * 2 > order_capacity) {
        orders_grow();
    }
    for (i = order_slot(o->first, o->second); orders[i].first != NULL;
         i = (i + 1) & (order_capacity - 1)) {
    }
    orders[i] = *o;
    order_count++;
}

/* Record that the thread takes the lock called name at site while it holds
   what its stack holds, and report an order that conflicts with one
   recorded. */
static void order_take(const void *lock, const char *name, const char *site)
{
    int64_t i;
    int64_t count = held_count;

    if (count > 0) {
        anti_rt_lock_hold(ANTI_RT_LOCK_ORDERS);
        for (i = 0; i < count; i++) {
            const struct held *h = &held[i];
            struct order *reverse;
            struct order *forward;
            struct order one;
            if (h->lock == lock) {
                continue;
            }
            /* DESIGN: the mark of a reported conflict stands on both
               orders of the pair, so the pair is reported once whichever
               order runs again, by T063. */
            reverse = order_find(lock, h->lock);
            forward = order_find(h->lock, lock);
            if (reverse != NULL && !reverse->reported) {
                reverse->reported = 1;
                if (forward != NULL) {
                    forward->reported = 1;
                }
                anti_rt_note("anti: the lock of `%s` taken after `%s` at "
                             "%s, and before it at %s",
                             name, h->name, site, reverse->second_site);
            }
            if (forward == NULL) {
                one.first = h->lock;
                one.second = lock;
                one.second_site = site;
                one.reported = reverse != NULL;
                order_put(&one);
            }
        }
        anti_rt_lock_release(ANTI_RT_LOCK_ORDERS);
    }
    if (held_count < HELD_MAX) {
        held[held_count].lock = lock;
        held[held_count].name = name;
        held_count++;
    }
}

/* Take lock off the thread's stack, which does not hold a lock that was
   taken without a place or past HELD_MAX. */
static void order_give(const void *lock)
{
    int64_t i;

    for (i = held_count - 1; i >= 0; i--) {
        if (held[i].lock == lock) {
            memmove(&held[i], &held[i + 1],
                    (size_t)(held_count - 1 - i) * sizeof held[0]);
            held_count--;
            return;
        }
    }
}

/* Forget every order that names lock, whose memory may hold another
   lock later. */
static void order_forget(const void *lock)
{
    size_t i;

    anti_rt_lock_hold(ANTI_RT_LOCK_ORDERS);
    for (i = 0; i < order_capacity; i++) {
        if (orders[i].first == lock || orders[i].second == lock) {
            orders[i].first = GONE;
            orders[i].second = GONE;
        }
    }
    anti_rt_lock_release(ANTI_RT_LOCK_ORDERS);
}

/* The locks */

/* DESIGN: a lock does not count how deep its thread holds it, so a
   thread that takes one it holds would wait for itself. A dev build
   stops it here, by K-7 of docs/v2-spec.md. The stack of the thread
   holds every lock a dev module took. */
static void held_already(const void *lock, const char *site)
{
    int64_t i;

    for (i = 0; i < held_count; i++) {
        if (held[i].lock == lock) {
            anti_rt_trap("the lock is held by this thread at %s:%lld", site,
                         (long long)next_column);
        }
    }
}

void anti_rt_lock_place(const char *name, const char *site, int64_t column)
{
    next_name = name;
    next_site = site;
    next_column = column;
}

void anti_rt_mutex_lock(void *word)
{
    const char *site = next_site;

    if (site != NULL) {
        next_site = NULL;
        held_already(word, site);
        order_take(word, next_name, site);
    }
    anti_rt_word_lock(word);
}

void anti_rt_mutex_unlock(void *word)
{
    order_give(word);
    anti_rt_word_unlock(word);
}

void anti_rt_mutex_destroy(void *word)
{
    if (anti_rt_atomic_load(&order_capacity,
                            (int64_t)sizeof order_capacity) != 0) {
        order_forget(word);
    }
}
