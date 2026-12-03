/* The worker pool of the runtime. anti_rt_parallel runs a function over
   the chunks of a slice, and anti_rt_job_start one function that
   anti_rt_job_join waits for. The pool is built at the first call and
   lives for the program.

   DESIGN: the caller of anti_rt_parallel blocks until every chunk is
   done, so the array it splits cannot change while the workers read it.
   The runtime does the splitting, so no two chunks overlap. */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "conf.h"
#include "fail.h"
#include "fault.h"
#include "platform.h"
#include "threads.h"

/* One job. The pool runs it and anti_rt_job_join waits for it. */
struct job {
    anti_rt_job_body *run;
    void *context;
    unsigned char *result;
    struct job *next;           /* the queue of jobs not yet taken */
    int done;
};

/* One call of anti_rt_parallel, shared by the caller and the pool. */
struct chunks {
    anti_rt_chunk_body *run;
    void *context;
    const unsigned char *base;
    int64_t element_size;
    int64_t result_size;
    int64_t count;
    int64_t chunks;
    unsigned char *results;
};

/* The pool stands on the monitor ANTI_RT_LOCK_POOL. The workers wait on
   WORK_READY, and the callers of anti_rt_parallel and anti_rt_job_join on
   WORK_DONE. */
enum { WORK_READY, WORK_DONE };

static void hold(void) { anti_rt_lock_hold(ANTI_RT_LOCK_POOL); }
static void release(void) { anti_rt_lock_release(ANTI_RT_LOCK_POOL); }
static void wait_ready(void)
{
    anti_rt_monitor_wait(anti_rt_monitor_of(ANTI_RT_LOCK_POOL), WORK_READY);
}
static void wait_done(void)
{
    anti_rt_monitor_wait(anti_rt_monitor_of(ANTI_RT_LOCK_POOL), WORK_DONE);
}
static void wake_all(void)
{
    anti_rt_monitor_wake_all(anti_rt_monitor_of(ANTI_RT_LOCK_POOL),
                             WORK_READY);
}
static void wake_caller(void)
{
    anti_rt_monitor_wake_all(anti_rt_monitor_of(ANTI_RT_LOCK_POOL),
                             WORK_DONE);
}

/* DESIGN: two kinds of thread wait on WORK_DONE, the caller of
   anti_rt_parallel and each caller of anti_rt_job_join. The end of a chunk
   or of a job wakes all of them, and each checks its own condition. One
   wake-up could go to a waiter whose work is not done, and the other would
   sleep for good. */

/* The state the lock guards. started is 1 once the workers run. */
static int started;
static struct chunks *active;
static int64_t taken;
static int64_t finished;

/* DESIGN: the count comes from the machine that runs the program, not
   from the machine that compiled it. `--anti.threads` on the command line
   overrides it, so a measurement can pin the count without a rebuild. */
static int64_t worker_count(void)
{
    int32_t n = anti_rt_conf_threads();

    return n > 0 ? n : anti_rt_processors();
}

/* The first element and the length of chunk index. The first
   count % chunks chunks hold one element more than the others, so every
   element belongs to exactly one chunk. */
static void slice_of(const struct chunks *j, int64_t index, int64_t *first,
                     int64_t *length)
{
    int64_t base = j->count / j->chunks;
    int64_t extra = j->count % j->chunks;

    *length = base + (index < extra ? 1 : 0);
    *first = index * base + (index < extra ? index : extra);
}

static void run_chunk(const struct chunks *j, int64_t index)
{
    int64_t first;
    int64_t length;

    slice_of(j, index, &first, &length);
    j->run(j->context, j->base + first * j->element_size, length,
           j->results + index * j->result_size);
}

/* The queue of the jobs no thread has taken yet, read and written under
   the lock of the pool. */
static struct job *queued;
static struct job *queued_last;

/* DESIGN: a worker of the pool runs until exit. The leak check of a
   program of --memory-checks finds no pointer to the block of its
   thread-local variables where the system keeps them on the heap, so
   the worker marks the block as kept as it starts. */
static void worker_main(void)
{
    const void *block = anti_rt_thread_block();

    if (block != NULL) {
        anti_rt_memory_kept(block);
    }
    for (;;) {
        struct chunks *j;
        struct job *single;
        int64_t index;

        hold();
        while (queued == NULL &&
               (active == NULL || taken == active->chunks)) {
            wait_ready();
        }
        /* A job comes first, because its caller may already be waiting
           for it while chunks are left. */
        if (queued != NULL) {
            single = queued;
            queued = single->next;
            if (queued == NULL) {
                queued_last = NULL;
            }
            release();
            single->run(single->context, single->result);
            hold();
            single->done = 1;
            wake_caller();
            release();
            continue;
        }
        j = active;
        index = taken++;
        release();

        run_chunk(j, index);

        hold();
        finished++;
        wake_caller();
        release();
    }
}

/* Start the workers on the first call. The caller holds the lock, so a
   worker waits for it before it looks for work. */
static void start_locked(void)
{
    int64_t n;
    int64_t i;

    if (started) {
        return;
    }
    started = 1;
    n = worker_count() - 1;
    for (i = 0; i < n; i++) {
        if (anti_rt_thread_start(worker_main) != 0) {
            break;
        }
    }
}

/* Split base into chunks, run one worker over each through the pool, and
   write the pointer and the count of the results. Blocks until every
   chunk is done. The results are malloc memory, which the caller frees. */
void anti_rt_parallel(const void *base, int64_t count, int64_t element_size,
                      int64_t chunks, int64_t result_size,
                      anti_rt_chunk_body *run, void *context,
                      void **results_out, int64_t *chunks_out)
{
    struct chunks j;
    int64_t index;

    if (chunks <= 0) {
        chunks = worker_count();
    }
    if (chunks > count) {
        chunks = count;
    }
    j.run = run;
    j.context = context;
    j.base = (const unsigned char *)base;
    j.element_size = element_size;
    j.result_size = result_size;
    j.count = count;
    j.chunks = chunks;
    j.results = NULL;
    if (chunks > 0) {
        /* The bound is the one of anti_rt_chan_new. A product past it
           would wrap, and the workers would write past the block. */
        if (result_size < 0 ||
            (result_size > 0 && chunks > (INT64_MAX / 2) / result_size)) {
            anti_rt_fail_abort("anti: the results of %lld chunks of %lld "
                               "bytes each do not fit in memory",
                               (long long)chunks, (long long)result_size);
        }
        j.results =
            ANTI_FAULT(ALLOC, NULL, malloc((size_t)(chunks * result_size)));
        if (j.results == NULL) {
            /* DESIGN: the language has no way to report this, and a
               program that cannot hold its results cannot go on. */
            anti_rt_fail_memory("for the results of %lld chunks",
                                (long long)chunks);
        }
    }
    *results_out = j.results;
    *chunks_out = chunks;
    if (chunks == 0) {
        return;
    }

    hold();
    start_locked();
    /* DESIGN: one call splits its slice over the pool at a time. A second
       one comes from a worker or from another thread. It runs its chunks
       in the thread that asked for them, rather than waiting for a pool
       that is already busy. */
    if (active != NULL) {
        release();
        for (index = 0; index < chunks; index++) {
            run_chunk(&j, index);
        }
        return;
    }
    active = &j;
    taken = 0;
    finished = 0;
    wake_all();
    /* The caller takes chunks as well, so a pool of one thread still
       runs every chunk. */
    while (taken < chunks) {
        index = taken++;
        release();
        run_chunk(&j, index);
        hold();
        finished++;
    }
    while (finished < chunks) {
        wait_done();
    }
    active = NULL;
    release();
}

/* DESIGN: the job holds a copy of the context_size bytes at context, the
   arguments of the function. The caller writes them into its frame, which
   may end before the job starts. The copy is malloc memory, so a context
   needs no alignment above 16. The result waits in the job until
   anti_rt_job_join takes it, which frees the job. */
void *anti_rt_job_start(anti_rt_job_body *run, const void *context,
                        int64_t context_size, int64_t result_size)
{
    struct job *job = ANTI_FAULT(ALLOC, NULL, calloc(1, sizeof *job));

    if (job == NULL) {
        anti_rt_fail_memory("for a job");
    }
    job->run = run;
    if (context_size > 0) {
        job->context = ANTI_FAULT(ALLOC, NULL, malloc((size_t)context_size));
        if (job->context == NULL) {
            anti_rt_fail_memory("for the arguments of a job");
        }
        memcpy(job->context, context, (size_t)context_size);
    }
    if (result_size > 0) {
        job->result = ANTI_FAULT(ALLOC, NULL, malloc((size_t)result_size));
        if (job->result == NULL) {
            anti_rt_fail_memory("for the result of a job");
        }
    }
    hold();
    start_locked();
    if (queued_last == NULL) {
        queued = job;
    } else {
        queued_last->next = job;
    }
    queued_last = job;
    wake_all();
    release();
    return job;
}

/* Take the job out of the queue and give 1, or give 0 when a thread took
   it before. The caller holds the lock. */
static int unqueue(struct job *job)
{
    struct job *before = NULL;
    struct job *at = queued;

    while (at != NULL && at != job) {
        before = at;
        at = at->next;
    }
    if (at == NULL) {
        return 0;
    }
    if (before == NULL) {
        queued = job->next;
    } else {
        before->next = job->next;
    }
    if (queued_last == job) {
        queued_last = before;
    }
    return 1;
}

/* Wait for the job, write its result into out and end the job. */
void anti_rt_job_join(void *handle, int64_t result_size, void *out)
{
    struct job *job = handle;

    hold();
    /* DESIGN: the caller runs the job itself when no thread has taken it,
       so a pool of one thread still finishes it. */
    if (unqueue(job)) {
        release();
        job->run(job->context, job->result);
    } else {
        while (!job->done) {
            wait_done();
        }
        release();
    }
    if (result_size > 0) {
        memcpy(out, job->result, (size_t)result_size);
    }
    free(job->context);
    free(job->result);
    free(job);
}
