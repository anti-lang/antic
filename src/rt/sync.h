/* The channels of the runtime, src/rt/sync.c: a queue of a fixed count of
   values that threads share.

   DESIGN: no Anti program reaches them yet. `thread.Channel<T>` stands on
   them by rule K-8 of docs/v2-spec.md, and the unit test of
   tests/unit/test_channels.c runs them until then. */

#ifndef ANTI_RT_SYNC_H
#define ANTI_RT_SYNC_H

#include <stdint.h>

/* A new channel of capacity values of size bytes each, on the heap.
   anti_rt_chan_delete frees it. */
void *anti_rt_chan_new(int64_t size, int64_t capacity);

/* Send the value at value, waiting while the channel is full. A send on
   a closed channel stops the program. */
void anti_rt_chan_send(void *handle, const void *value);

/* Wait for a value and write it to out, which the result then names.
   The result is NULL once the channel is closed and empty. */
void *anti_rt_chan_recv(void *handle, void *out);

/* Close the channel. What it holds is still received. A second close
   changes nothing. */
void anti_rt_chan_close(void *handle);

/* Free the channel and the memory of its queue. A NULL one is none. */
void anti_rt_chan_delete(void *handle);

#endif
