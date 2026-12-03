/* The worker pool of the runtime, src/rt/threads.c: one function over the
   chunks of a slice, and one function as a job that its caller waits for.
   --anti.threads sets the threads of the pool, the one that waits
   included, and without it the pool takes the processors of the machine.

   DESIGN: no Anti program reaches them yet. L6 builds `thread.parallel`
   and `thread.start` of the rules K-4, K-5 and K-10 of docs/v2-spec.md on
   them, and the unit test of tests/unit/test_threads.c runs them until
   then. L6 has to change the split first. K-4 cuts chunks of a given size
   with a shorter last one and traps a size below 1. anti_rt_parallel
   spreads the elements evenly over a count of chunks and takes a count
   below 1 as the threads of the pool. */

#ifndef ANTI_RT_THREADS_H
#define ANTI_RT_THREADS_H

#include <stdint.h>

/* The function of one chunk: the elements at ptr, len of them, with the
   result written to out. */
typedef void anti_rt_chunk_body(void *context, const void *ptr, int64_t len,
                                void *out);

/* The function of a job, with the result written to out. */
typedef void anti_rt_job_body(void *context, void *out);

/* Split the count elements at base into chunks, run the function over each
   through the pool, and write the pointer and the count of the results,
   in the order of the chunks. count is 0 or more. A count of chunks below 1 takes the threads
   of the pool, and no chunk is empty. result_size is above zero. Blocks
   until every chunk is done. The results are malloc memory, which the
   caller frees. */
void anti_rt_parallel(const void *base, int64_t count, int64_t element_size,
                      int64_t chunks, int64_t result_size,
                      anti_rt_chunk_body *run, void *context,
                      void **results_out, int64_t *chunks_out);

/* Give run to the pool as a job, and give the job back. It runs on a copy
   of the context_size bytes at context. anti_rt_job_join frees it. A
   program that ends with a job running does not wait for it. */
void *anti_rt_job_start(anti_rt_job_body *run, const void *context,
                        int64_t context_size, int64_t result_size);

/* Wait for the job, write its result into out and end the job. */
void anti_rt_job_join(void *handle, int64_t result_size, void *out);

#endif
