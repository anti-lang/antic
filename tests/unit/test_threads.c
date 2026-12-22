/* The worker pool of src/rt/threads.c, which `thread.parallel` and
   `thread.start` of the rules K-4 and K-5 stand on. The program runs the case its first argument names, with
   the options of the runtime after it, and
   tests/runners/run_rt_threads.cmake compares what each case reports. The
   runtime builds with the seam of src/rt/fault.h, so a case refuses its
   memory or a thread through the variable ANTI_FAULT. */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../binary_stdio.h"
#include "atomic.h"
#include "check.h"
#include "conf.h"
#include "platform.h"
#include "threads.h"

int check_failures;

enum { ITEMS = 10, JOBS = 64, CALLERS = 4 };

static const int64_t items[ITEMS] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};

/* A count that the functions of a case raise and wait for. */
static struct anti_rt_monitor *seen;
static int64_t reached;

static void raise_count(void)
{
    anti_rt_monitor_hold(seen);
    reached++;
    anti_rt_monitor_wake_all(seen, 0);
    anti_rt_monitor_release(seen);
}

static void await(int64_t want)
{
    anti_rt_monitor_hold(seen);
    while (reached < want) {
        anti_rt_monitor_wait(seen, 0);
    }
    anti_rt_monitor_release(seen);
}

/* What one chunk saw: its first element, its length and its sum, with the
   number of the context added. */
struct part {
    int64_t first;
    int64_t length;
    int64_t sum;
};

static void sum_chunk(void *context, const void *ptr, int64_t len, void *out)
{
    const int64_t *values = ptr;
    const int64_t *plus = context;
    struct part *part = out;
    int64_t i;

    part->first = values[0];
    part->length = len;
    part->sum = *plus;
    for (i = 0; i < len; i++) {
        part->sum += values[i];
    }
}

/* Run the function over the count items in chunks of size, and give the
   results, which the caller frees, and their count. */
static void *run_chunks(int64_t count, int64_t size, int64_t result_size,
                        anti_rt_chunk_body *run, void *context, int64_t *got)
{
    void *results;

    *got = (count + size - 1) / size;
    results = calloc((size_t)(*got + 1), (size_t)result_size);
    CHECK(results != NULL);
    anti_rt_parallel(items, count, sizeof items[0], size, results,
                     result_size, run, context);
    return results;
}

/* Split the first count items into chunks of size through sum_chunk, and
   check the count of the chunks, their lengths and what they saw, in
   order. */
static void split(int64_t count, int64_t size, int64_t want)
{
    int64_t plus = 100;
    int64_t got;
    struct part *parts = run_chunks(count, size, sizeof(struct part),
                                    sum_chunk, &plus, &got);
    int64_t at = 0;
    int64_t i;
    int64_t k;

    CHECK(got == want);
    for (i = 0; i < got; i++) {
        int64_t length = count - at < size ? count - at : size;
        int64_t sum = plus;
        for (k = 0; k < length; k++) {
            sum += items[at + k];
        }
        CHECK(parts[i].first == items[at]);
        CHECK(parts[i].length == length);
        CHECK(parts[i].sum == sum);
        at += length;
    }
    CHECK(at == count);
    free(parts);
}

/* [K-4]. The results stand in the order of the chunks, and the last chunk
   is the shorter one. */
static void chunks(void)
{
    split(ITEMS, 4, 3);
    split(ITEMS, 5, 2);
    split(ITEMS, 1, ITEMS);
    split(ITEMS, ITEMS, 1);
    split(ITEMS, ITEMS + 5, 1);
    split(0, 4, 0);
}

static void nested_chunk(void *context, const void *ptr, int64_t len,
                         void *out)
{
    (void)context;
    (void)ptr;
    (void)len;
    split(ITEMS, 4, 3);
    *(int64_t *)out = 1;
}

/* A chunk that splits a slice itself runs its chunks on its own thread. */
static void chunks_in_a_chunk(void)
{
    int64_t got;
    int64_t *results = run_chunks(ITEMS, 2, sizeof(int64_t), nested_chunk,
                                  NULL, &got);
    int64_t i;

    CHECK(got == 5);
    for (i = 0; i < got; i++) {
        CHECK(results[i] == 1);
    }
    free(results);
}

/* Two chunks that wait for each other need two threads at once. */
static void meeting_chunk(void *context, const void *ptr, int64_t len,
                          void *out)
{
    (void)context;
    (void)ptr;
    raise_count();
    await(2);
    *(int64_t *)out = len;
}

static void chunks_at_once(void)
{
    int64_t got;
    int64_t *results = run_chunks(2, 1, sizeof(int64_t), meeting_chunk,
                                  NULL, &got);

    CHECK(got == 2);
    free(results);
}

/* A job of the test with the arguments and the result that a `JobCall` of
   anti.thread keeps. */
typedef void test_body(void *context, void *out);

struct test_job {
    void *task;
    test_body *body;
    int64_t in[2];
    int64_t out[2];
};

static void run_job(void *context)
{
    struct test_job *job = context;

    job->body(job->in, job->out);
}

static struct test_job *start_job(test_body *body, int64_t a, int64_t b)
{
    struct test_job *job = calloc(1, sizeof *job);

    CHECK(job != NULL);
    job->body = body;
    job->in[0] = a;
    job->in[1] = b;
    job->task = anti_rt_job_start(run_job, job);
    return job;
}

/* Wait for the job, give the first word of its result and free it. */
static int64_t join_job(struct test_job *job)
{
    int64_t result;

    anti_rt_job_wait(job->task);
    result = job->out[0];
    free(job);
    return result;
}

/* The arguments and the result of a job. */
struct pair {
    int64_t a;
    int64_t b;
};

static void swap_pair(void *context, void *out)
{
    const struct pair *in = context;
    struct pair *result = out;

    result->a = in->b;
    result->b = in->a;
}

static struct test_job *start_pair(int64_t a, int64_t b)
{
    return start_job(swap_pair, a, b);
}

static void join_pair(struct test_job *job, int64_t a, int64_t b)
{
    anti_rt_job_wait(job->task);
    CHECK(job->out[0] == b && job->out[1] == a);
    free(job);
}

/* More jobs than the pool has threads, joined in the order they started
   and in the reverse of it. */
static void jobs(void)
{
    struct test_job *started[JOBS];
    int i;

    for (i = 0; i < JOBS; i++) {
        started[i] = start_pair(i, i * 2);
    }
    for (i = 0; i < JOBS; i++) {
        join_pair(started[i], i, i * 2);
    }
    for (i = 0; i < JOBS; i++) {
        started[i] = start_pair(i, i + 7);
    }
    for (i = JOBS - 1; i >= 0; i--) {
        join_pair(started[i], i, i + 7);
    }
}

static void count_up(void *context, void *out)
{
    (void)context;
    (void)out;
    raise_count();
}

/* A job without arguments and without a result. */
static void job_of_nothing(void)
{
    join_job(start_job(count_up, 0, 0));
    CHECK(reached == 1);
}

/* [K-10]. A job runs before the program joins it, also in a pool of one
   thread. */
static void job_before_its_join(void)
{
    struct test_job *job = start_job(count_up, 0, 0);

    await(1);
    join_job(job);
}

/* A job that starts a job and waits for it, down to depth 0. */
static void nested_job(void *context, void *out)
{
    int64_t depth = *(int64_t *)context;
    int64_t below = 0;

    if (depth > 0) {
        below = join_job(start_job(nested_job, depth - 1, 0));
    }
    *(int64_t *)out = below + depth;
}

static void jobs_in_a_job(void)
{
    CHECK(join_job(start_job(nested_job, 20, 0)) == 210);
}

static void meeting_job(void *context, void *out)
{
    (void)context;
    (void)out;
    raise_count();
    await(3);
}

/* Three jobs that wait for each other need three threads of the pool. */
static void jobs_at_once(void)
{
    struct test_job *started[3];
    int i;

    for (i = 0; i < 3; i++) {
        started[i] = start_job(meeting_job, 0, 0);
    }
    await(3);
    for (i = 0; i < 3; i++) {
        join_job(started[i]);
    }
}

static void meeting_pair(void *context, void *out)
{
    (void)context;
    (void)out;
    raise_count();
    await(2);
}

/* [K-10]. A pool of two threads runs two jobs at once while the program
   waits for the first of them. */
static void two_jobs_at_once(void)
{
    struct test_job *first = start_job(meeting_pair, 0, 0);
    struct test_job *second;

    await(1);
    second = start_job(meeting_pair, 0, 0);
    join_job(first);
    join_job(second);
}

/* The chunks that run now, and the most that ran at once. */
static int64_t running;
static int64_t most;

static void counted_chunk(void *context, const void *ptr, int64_t len,
                          void *out)
{
    (void)context;
    (void)ptr;
    anti_rt_monitor_hold(seen);
    running++;
    most = running > most ? running : most;
    anti_rt_monitor_release(seen);
    anti_rt_sleep(2000000);
    anti_rt_monitor_hold(seen);
    running--;
    anti_rt_monitor_release(seen);
    *(int64_t *)out = len;
}

/* [K-10]. The caller of anti_rt_parallel and the threads that help it are no
   more than the pool has, also once a job made the pool whole. */
static void chunks_within_the_pool(void)
{
    int64_t got;
    int round;

    join_job(start_job(count_up, 0, 0));
    for (round = 0; round < 5; round++) {
        free(run_chunks(ITEMS, 1, sizeof(int64_t), counted_chunk, NULL,
                        &got));
        CHECK(got == ITEMS);
    }
    CHECK(most <= anti_rt_conf_threads());
}

/* A thread of the pool runs a job while the chunks of a slice wait, and every
   chunk still runs. */
static void job_beside_chunks(void)
{
    int round;

    for (round = 0; round < 20; round++) {
        struct test_job *job = start_job(count_up, 0, 0);
        split(ITEMS, 1, ITEMS);
        join_job(job);
    }
}

static void job_chunk(void *context, const void *ptr, int64_t len, void *out)
{
    int64_t value = *(const int64_t *)ptr;

    (void)context;
    join_pair(start_pair(value, len), value, len);
    *(int64_t *)out = value;
}

/* Jobs that the chunks of a slice start and join. */
static void jobs_of_chunks(void)
{
    int64_t got;
    int64_t *results = run_chunks(ITEMS, 1, sizeof(int64_t), job_chunk, NULL,
                                  &got);
    int64_t i;

    CHECK(got == ITEMS);
    for (i = 0; i < got; i++) {
        CHECK(results[i] == items[i]);
    }
    free(results);
}

static void call_pool(void)
{
    int i;

    for (i = 0; i < JOBS; i++) {
        struct test_job *job = start_pair(i, 3);
        split(ITEMS, 3, 4);
        join_pair(job, i, 3);
    }
    raise_count();
}

/* Threads that the pool did not start use it at once. */
static void several_callers(void)
{
    int i;

    for (i = 0; i < CALLERS; i++) {
        CHECK(anti_rt_thread_start(call_pool) == 0);
    }
    await(CALLERS);
}

/* The state of the case below: whether the slow chunk runs, whether the
   spinner runs, whether the joiner is about to wait, and the end of the
   job it waits for. */
static int64_t slow_runs;
static int64_t spin_runs;
static int64_t joiner_waits;
static int64_t stop_spinning;
static int64_t joiner_first;

static void pause_until(const int64_t *flag)
{
    while (anti_rt_atomic_load(flag, 8) == 0) {
        anti_rt_sleep(100000);
    }
}

static void spin(void *context, void *out)
{
    (void)context;
    anti_rt_atomic_store(&spin_runs, 8, 1);
    pause_until(&stop_spinning);
    *(int64_t *)out = 1;
}

/* Wait for the spinner, before the caller of the chunks waits for the slow
   one or after it. A thread of the pool runs the spinner before the joiner
   waits, so the joiner waits on the pool and does not run the spinner
   itself. */
static void join_spinner(void *context, void *out)
{
    struct test_job *job;

    (void)context;
    if (anti_rt_atomic_load(&joiner_first, 8) == 0) {
        pause_until(&slow_runs);
        anti_rt_sleep(20000000);
    }
    job = start_job(spin, 0, 0);
    pause_until(&spin_runs);
    anti_rt_atomic_store(&joiner_waits, 8, 1);
    *(int64_t *)out = join_job(job);
}

/* The second chunk is slow and ends once the joiner waits. The first one
   takes long enough that a thread of the pool takes the second. */
static void slow_chunk(void *context, const void *ptr, int64_t len, void *out)
{
    (void)context;
    if (*(const int64_t *)ptr == items[0]) {
        anti_rt_sleep(5000000);
    } else {
        anti_rt_atomic_store(&slow_runs, 8, 1);
        pause_until(&joiner_waits);
        anti_rt_sleep(20000000);
    }
    *(int64_t *)out = len;
}

/* A joiner and the caller of anti_rt_parallel wait for the pool at once, in
   either order. The end of a chunk wakes both, and the one whose work is
   not done waits again. */
static void joiner_beside_a_caller(void)
{
    int round;

    for (round = 0; round < 6; round++) {
        int64_t *results;
        int64_t got;
        struct test_job *job;

        anti_rt_atomic_store(&joiner_first, 8, round % 2);
        anti_rt_atomic_store(&slow_runs, 8, 0);
        anti_rt_atomic_store(&spin_runs, 8, 0);
        anti_rt_atomic_store(&joiner_waits, 8, 0);
        anti_rt_atomic_store(&stop_spinning, 8, 0);
        job = start_job(join_spinner, 0, 0);
        results = run_chunks(ITEMS, 5, sizeof(int64_t), slow_chunk, NULL,
                             &got);
        CHECK(got == 2);
        free(results);
        anti_rt_atomic_store(&stop_spinning, 8, 1);
        CHECK(join_job(job) == 1);
    }
}

static void wait_for_good(void *context, void *out)
{
    (void)context;
    (void)out;
    raise_count();
    await(INT64_MAX);
}

/* The program ends while a job runs, and waits for no job. */
static void ends_with_a_job(void)
{
    start_job(wait_for_good, 0, 0);
    await(1);
}

/* The exit drops a job that is done and one that nobody took, whose blocks
   the caller frees, and leaves the blocks of a job that runs. One thread of
   the pool takes the jobs in their order, so the first is done when the
   second runs. */
static void drops(void)
{
    struct test_job *done = start_job(count_up, 0, 0);
    struct test_job *runs = start_job(wait_for_good, 0, 0);
    struct test_job *waits = start_job(count_up, 0, 0);

    await(2);
    CHECK(anti_rt_job_drop(waits->task) == 1);
    CHECK(anti_rt_job_drop(done->task) == 1);
    CHECK(anti_rt_job_drop(runs->task) == 0);
    free(waits);
    free(done);
}

static const struct {
    const char *name;
    void (*run)(void);
} cases[] = {
    {"chunks", chunks},
    {"chunks_in_a_chunk", chunks_in_a_chunk},
    {"chunks_at_once", chunks_at_once},
    {"jobs", jobs},
    {"job_of_nothing", job_of_nothing},
    {"job_before_its_join", job_before_its_join},
    {"jobs_in_a_job", jobs_in_a_job},
    {"jobs_at_once", jobs_at_once},
    {"two_jobs_at_once", two_jobs_at_once},
    {"chunks_within_the_pool", chunks_within_the_pool},
    {"job_beside_chunks", job_beside_chunks},
    {"jobs_of_chunks", jobs_of_chunks},
    {"joiner_beside_a_caller", joiner_beside_a_caller},
    {"several_callers", several_callers},
    {"ends_with_a_job", ends_with_a_job},
    {"drops", drops}
};

int main(int argc, char **argv)
{
    size_t i;
    int k;

    for (k = 2; k < argc; k++) {
        CHECK(anti_rt_conf_option(argv[k]) == 1);
    }
    for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        if (argc > 1 && strcmp(argv[1], cases[i].name) == 0) {
            seen = anti_rt_monitor_new();
            CHECK(seen != NULL);
            cases[i].run();
            return check_failures != 0;
        }
    }
    fprintf(stderr, "no such case\n");
    return 2;
}
