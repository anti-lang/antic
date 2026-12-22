/* The worker pool of the runtime. anti_rt_parallel runs a function over
   the chunks of a slice, and anti_rt_job_start one function that
   anti_rt_job_wait waits for. The pool is built at the first call and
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

/* One job. The pool runs it and anti_rt_job_wait waits for it. */
struct job {
    anti_rt_job_body *run;
    void *context;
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
    int64_t size;
    int64_t chunks;
    unsigned char *results;
};

/* The pool stands on the monitor ANTI_RT_LOCK_POOL. The workers wait on
   WORK_READY, and the callers of anti_rt_parallel and anti_rt_job_wait on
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
   anti_rt_parallel and each caller of anti_rt_job_wait. The end of a chunk
   or of a job wakes all of them, and each checks its own condition. One
   wake-up could go to a waiter whose work is not done, and the other would
   sleep for good. */

/* The state the lock guards. started counts the threads of the pool, and
   refused is 1 once the system gave no thread. helpers counts the threads
   of the pool that run a chunk now. */
static int64_t started;
static int refused;
static int64_t helpers;
static int64_t helpers_max;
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

/* The first element and the length of chunk index. Every chunk holds size
   elements and the last one what is left. */
static void slice_of(const struct chunks *j, int64_t index, int64_t *first,
                     int64_t *length)
{
    *first = index * j->size;
    *length = j->count - *first < j->size ? j->count - *first : j->size;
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

/* Whether a thread of the pool may take a chunk. The caller holds the lock. */
static int chunk_waits(void)
{
    return active != NULL && taken < active->chunks && helpers < helpers_max;
}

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
        while (queued == NULL && !chunk_waits()) {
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
            /* This thread may have left a chunk for the job, which another
               one takes. */
            if (chunk_waits()) {
                wake_all();
            }
            release();
            single->run(single->context);
            hold();
            single->done = 1;
            wake_caller();
            release();
            continue;
        }
        j = active;
        index = taken++;
        helpers++;
        release();

        run_chunk(j, index);

        hold();
        helpers--;
        finished++;
        wake_caller();
        release();
    }
}

/* Give the pool n threads. The caller holds the lock, so a worker waits for
   it before it looks for work.

   DESIGN: K-10 of docs/v2-spec.md gives a pool of `--anti.threads` threads.
   With a count N of 2 or more, N jobs run at once, and the thread that joins
   one sleeps beside them. The caller of anti_rt_parallel takes chunks as
   well, so N - 1 threads of the pool help it, and the chunks of one call run
   on N threads. A pool that ran no job starts N - 1 threads alone. With N of
   1 the pool runs one job at a time, in the order the jobs started, and a
   join runs its job in the calling thread when the pool has not taken it.
   Two jobs that wait for each other need N of 2. anti_rt_parallel then runs
   every chunk in the calling thread. */
static void start_locked(int64_t n)
{
    helpers_max = worker_count() - 1;
    while (started < n && !refused) {
        if (anti_rt_thread_start(worker_main) != 0) {
            refused = 1;
        } else {
            started++;
        }
    }
}

void anti_rt_parallel(const void *base, int64_t count, int64_t element_size,
                      int64_t size, void *results, int64_t result_size,
                      anti_rt_chunk_body *run, void *context)
{
    struct chunks j;
    int64_t index;

    j.run = run;
    j.context = context;
    j.base = (const unsigned char *)base;
    j.element_size = element_size;
    j.result_size = result_size;
    j.count = count;
    j.size = size;
    j.chunks = count / size + (count % size != 0 ? 1 : 0);
    j.results = results;
    if (j.chunks == 0) {
        return;
    }

    hold();
    if (worker_count() > 1) {
        start_locked(worker_count() - 1);
    }
    /* DESIGN: one call splits its slice over the pool at a time. A second
       one comes from a worker or from another thread. It runs its chunks
       in the thread that asked for them, rather than waiting for a pool
       that is already busy. */
    if (active != NULL || worker_count() == 1) {
        release();
        for (index = 0; index < j.chunks; index++) {
            run_chunk(&j, index);
        }
        return;
    }
    active = &j;
    taken = 0;
    finished = 0;
    wake_all();
    /* The caller takes chunks as well, so a pool whose threads did not
       start still runs every chunk. */
    while (taken < j.chunks) {
        index = taken++;
        release();
        run_chunk(&j, index);
        hold();
        finished++;
    }
    while (finished < j.chunks) {
        wait_done();
    }
    active = NULL;
    release();
}

void *anti_rt_job_start(anti_rt_job_body *run, void *context)
{
    struct job *job = ANTI_FAULT(ALLOC, NULL, calloc(1, sizeof *job));

    if (job == NULL) {
        anti_rt_fail_memory("for a job");
    }
    job->run = run;
    job->context = context;
    hold();
    start_locked(worker_count());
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

void anti_rt_job_wait(void *handle)
{
    struct job *job = handle;

    hold();
    /* DESIGN: the caller runs the job itself when no thread has taken it,
       so a pool whose threads did not start still finishes it. */
    if (unqueue(job)) {
        release();
        job->run(job->context);
    } else {
        while (!job->done) {
            wait_done();
        }
        release();
    }
    free(job);
}

/* DESIGN: the program ends with `main`, also while a job runs, by K-10 of
   docs/v2-spec.md. The exit therefore waits for no job: its worker may wait
   for a value or a lock that nobody gives it any more. The blocks of a job
   that runs stay, since its worker still writes them, and the leak check of
   --memory-checks passes over them. */
int8_t anti_rt_job_drop(void *handle)
{
    struct job *job = handle;
    int ended;

    hold();
    ended = unqueue(job) || job->done;
    release();
    if (!ended) {
        anti_rt_memory_kept(job);
        anti_rt_memory_kept(job->context);
        return 0;
    }
    free(job);
    return 1;
}
