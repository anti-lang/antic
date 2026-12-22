/* The worker pool of the runtime, src/rt/threads.c: one function over the
   chunks of a slice, and one function as a job that its caller waits for.
   --anti.threads sets the threads of the pool, the one that waits
   included, and without it the pool takes the processors of the machine.

   DESIGN: `thread.parallel` and `thread.start` of src/std/anti/thread.anti
   stand on these, by the rules K-4, K-5 and K-10 of docs/v2-spec.md. The
   library holds the arguments and the results, whose types it knows. */

#ifndef ANTI_RT_THREADS_H
#define ANTI_RT_THREADS_H

#include <stdint.h>

/* The function of one chunk: the elements at ptr, len of them, with the
   result written to out. */
typedef void anti_rt_chunk_body(void *context, const void *ptr, int64_t len,
                                void *out);

/* The function of a job. It reads its arguments and writes its result
   through context. */
typedef void anti_rt_job_body(void *context);

/* Split the count elements at base into chunks of size, the last one
   shorter, and run the function over each through the pool. Chunk i writes
   its result at results + i * result_size. count is 0 or more and size 1 or
   more. Blocks until every chunk is done. */
void anti_rt_parallel(const void *base, int64_t count, int64_t element_size,
                      int64_t size, void *results, int64_t result_size,
                      anti_rt_chunk_body *run, void *context);

/* Give run to the pool as a job, and give the job back. context stays as it
   is until the job ends. anti_rt_job_wait or anti_rt_job_drop ends it. */
void *anti_rt_job_start(anti_rt_job_body *run, void *context);

/* Wait for the job and end it. The caller then owns its context again. */
void anti_rt_job_wait(void *handle);

/* End the job at the exit of the program without waiting for it, and give
   whether no thread uses its context any more. The context of a job that
   runs stays for good. */
int8_t anti_rt_job_drop(void *handle);

#endif
