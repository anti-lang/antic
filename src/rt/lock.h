/* The locks of a dev build and the record of their orders, src/rt/lock.c.

   DESIGN: `with` of `thread.Locked<T>` takes them, by the rules K-7 and
   K-11 of docs/v2-spec.md. antic writes a call of anti_rt_lock_place before
   each call of `with` in a dev module, and a lock without a place is the
   word itself, so a release build records nothing. The word of every system
   is zero while no thread holds it and fits the eight bytes of an `int`.
   A field of type `int` can hold it, and the IR names no size of it. */

#ifndef ANTI_RT_LOCK_H
#define ANTI_RT_LOCK_H

#include <stdint.h>

/* Name the lock that the thread takes next and the place that takes it,
   `<file>:<line>` with the column beside it. Both texts outlive the
   record. */
void anti_rt_lock_place(const char *name, const char *site, int64_t column);

/* Take the lock whose word is at word, and wait while another thread
   holds it. With a place it records the order in which the thread takes
   its locks, and writes one note to standard error when two locks are taken
   in opposite orders. A thread that holds the lock already then ends the
   program. */
void anti_rt_mutex_lock(void *word);

/* Give back the lock whose word is at word, which the thread holds, and
   take it off the record of the thread. */
void anti_rt_mutex_unlock(void *word);

/* Forget the orders of the lock whose word is at word, whose memory may
   hold another lock later. The word holds nothing of the system. */
void anti_rt_mutex_destroy(void *word);

#endif
