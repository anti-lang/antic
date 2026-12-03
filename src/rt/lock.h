/* The locks of a dev build and the record of their orders, src/rt/lock.c.

   DESIGN: no Anti program reaches them yet. `thread.Locked<T>` takes them
   by rule K-11 of docs/v2-spec.md, and the unit test of
   tests/unit/test_lock.c runs them until then. A release build takes the
   word itself, anti_rt_word_lock of platform.h. The word of every system
   is zero while no thread holds it and fits the eight bytes of an `int`.
   A field of type `int` can hold it, and the IR names no size of it. */

#ifndef ANTI_RT_LOCK_H
#define ANTI_RT_LOCK_H

/* Take the lock whose word is at word, and wait while another thread
   holds it. site is a text that names the place. It records the order in
   which the thread takes its locks, and writes one note to standard error
   when two locks are taken in opposite orders. A thread that holds the
   lock already ends the program with the two sites. The texts of the
   sites outlive the record. */
void anti_rt_mutex_lock_at(void *word, const char *site);

/* Give back the lock whose word is at word, which the thread holds, and
   take it off the record of the thread. */
void anti_rt_mutex_unlock_at(void *word);

/* Forget the orders of the lock whose word is at word, whose memory may
   hold another lock later. The word holds nothing of the system. */
void anti_rt_mutex_destroy(void *word);

#endif
