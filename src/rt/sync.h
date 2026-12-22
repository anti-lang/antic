/* The channels of the runtime, src/rt/sync.c: a queue of a fixed count of
   values that threads share.

   DESIGN: `thread.Channel<T>` of src/std/anti/thread.anti stands on them,
   by the rule K-8 of docs/v2-spec.md. The library allocates the values,
   whose alignment it knows. */

#ifndef ANTI_RT_SYNC_H
#define ANTI_RT_SYNC_H

#include <stdint.h>

/* A new channel of capacity values of size bytes each, on the heap.
   anti_rt_chan_delete frees it. A capacity below 1 ends the program. */
void *anti_rt_chan_new(int64_t size, int64_t capacity);

/* Give the channel the memory of its values, capacity times size bytes,
   before its first use. The caller frees it after the channel. */
void anti_rt_chan_room(void *handle, void *values);

/* Send the value at value, waiting while the channel is full. A send on
   a closed channel stops the program. */
void anti_rt_chan_send(void *handle, const void *value);

/* Wait for a value and give its address, which stays until
   anti_rt_chan_recv_end takes the value. No other thread reaches the
   channel between the two. The result is NULL once the channel is closed
   and empty, and there is then no value to take. */
void *anti_rt_chan_recv_begin(void *handle);

/* Take the value that anti_rt_chan_recv_begin gave out of the channel,
   and let another thread reach the channel. */
void anti_rt_chan_recv_end(void *handle);

/* Close the channel. What it holds is still received. A second close
   changes nothing. */
void anti_rt_chan_close(void *handle);

/* Free the channel. A NULL one is none. */
void anti_rt_chan_delete(void *handle);

#endif
