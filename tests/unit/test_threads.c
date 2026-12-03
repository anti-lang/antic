/* The worker pool of src/rt/threads.c, which `thread.parallel` and
   `thread.start` of the rules K-4 and K-5 stand on and no Anti program
   reaches yet. The program runs the case its first argument names, with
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

/* Split the first count items into chunks of sum_chunk, and check the
   count of the chunks, their lengths and what they saw, in order. */
static void split(int64_t count, int64_t chunks, int64_t want)
{
    int64_t plus = 100;
    void *results = &plus;
    struct part *parts;
    int64_t got = -1;
    int64_t at = 0;
    int64_t i;
    int64_t k;

    anti_rt_parallel(items, count, sizeof items[0], chunks,
                     sizeof(struct part), sum_chunk, &plus, &results, &got);
    CHECK(got == want);
    if (want == 0) {
        CHECK(results == NULL);
        return;
    }
    parts = results;
    for (i = 0; i < got; i++) {
        int64_t length = count / want + (i < count % want ? 1 : 0);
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
    free(results);
}

/* The results stand in the order of the chunks. The first chunks hold one
   element more where the count does not divide, and no chunk is empty. */
static void chunks(void)
{
    split(ITEMS, 4, 4);
    split(ITEMS, 1, 1);
    split(ITEMS, ITEMS, ITEMS);
    split(ITEMS, ITEMS + 5, ITEMS);
    split(0, 4, 0);
}

/* [K-10]. Without a count of its own a call takes the threads of the pool,
   which the runner sets to three. */
static void chunks_of_the_option(void)
{
    split(ITEMS, 0, 3);
    split(ITEMS, -1, 3);
    split(2, 0, 2);
}

/* [K-10]. Without the option the pool takes the processors. */
static void chunks_of_the_machine(void)
{
    int64_t n = anti_rt_processors();

    CHECK(anti_rt_conf_threads() == 0);
    split(ITEMS, 0, n < ITEMS ? n : ITEMS);
}

static void nested_chunk(void *context, const void *ptr, int64_t len,
                         void *out)
{
    (void)context;
    (void)ptr;
    (void)len;
    split(ITEMS, 4, 4);
    *(int64_t *)out = 1;
}

/* A chunk that splits a slice itself runs its chunks on its own thread. */
static void chunks_in_a_chunk(void)
{
    void *results = NULL;
    int64_t got = 0;
    int64_t i;

    anti_rt_parallel(items, ITEMS, sizeof items[0], 5, sizeof(int64_t),
                     nested_chunk, NULL, &results, &got);
    CHECK(got == 5);
    for (i = 0; i < got; i++) {
        CHECK(((int64_t *)results)[i] == 1);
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
    void *results = NULL;
    int64_t got = 0;

    anti_rt_parallel(items, 2, sizeof items[0], 2, sizeof(int64_t),
                     meeting_chunk, NULL, &results, &got);
    CHECK(got == 2);
    free(results);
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

static void *start_pair(int64_t a, int64_t b)
{
    struct pair in = {a, b};
    void *job = anti_rt_job_start(swap_pair, &in, sizeof in, sizeof in);

    /* The job holds its own copy of the arguments. */
    in.a = -1;
    in.b = -1;
    CHECK(in.a == in.b);
    return job;
}

static void join_pair(void *job, int64_t a, int64_t b)
{
    struct pair out = {0, 0};

    anti_rt_job_join(job, sizeof out, &out);
    CHECK(out.a == b && out.b == a);
}

/* More jobs than the pool has threads, joined in the order they started
   and in the reverse of it. */
static void jobs(void)
{
    void *started[JOBS];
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
    void *job = anti_rt_job_start(count_up, NULL, 0, 0);

    anti_rt_job_join(job, 0, NULL);
    CHECK(reached == 1);
}

/* A job that starts a job and waits for it, down to depth 0. */
static void nested_job(void *context, void *out)
{
    int64_t depth = *(int64_t *)context;
    int64_t below = 0;

    if (depth > 0) {
        int64_t next = depth - 1;
        void *job =
            anti_rt_job_start(nested_job, &next, sizeof next, sizeof below);
        anti_rt_job_join(job, sizeof below, &below);
    }
    *(int64_t *)out = below + depth;
}

static void jobs_in_a_job(void)
{
    int64_t depth = 20;
    int64_t sum = 0;
    void *job =
        anti_rt_job_start(nested_job, &depth, sizeof depth, sizeof sum);

    anti_rt_job_join(job, sizeof sum, &sum);
    CHECK(sum == 210);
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
    void *started[3];
    int i;

    for (i = 0; i < 3; i++) {
        started[i] = anti_rt_job_start(meeting_job, NULL, 0, 0);
    }
    await(3);
    for (i = 0; i < 3; i++) {
        anti_rt_job_join(started[i], 0, NULL);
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
    void *results = NULL;
    int64_t got = 0;
    int64_t i;

    anti_rt_parallel(items, ITEMS, sizeof items[0], ITEMS, sizeof(int64_t),
                     job_chunk, NULL, &results, &got);
    CHECK(got == ITEMS);
    for (i = 0; i < got; i++) {
        CHECK(((int64_t *)results)[i] == items[i]);
    }
    free(results);
}

static void call_pool(void)
{
    int i;

    for (i = 0; i < JOBS; i++) {
        void *job = start_pair(i, 3);
        split(ITEMS, 3, 3);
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
    void *job;

    (void)context;
    if (anti_rt_atomic_load(&joiner_first, 8) == 0) {
        pause_until(&slow_runs);
        anti_rt_sleep(20000000);
    }
    job = anti_rt_job_start(spin, NULL, 0, sizeof(int64_t));
    pause_until(&spin_runs);
    anti_rt_atomic_store(&joiner_waits, 8, 1);
    anti_rt_job_join(job, sizeof(int64_t), out);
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
        int64_t answer = 0;
        void *results = NULL;
        int64_t got = 0;
        void *job;

        anti_rt_atomic_store(&joiner_first, 8, round % 2);
        anti_rt_atomic_store(&slow_runs, 8, 0);
        anti_rt_atomic_store(&spin_runs, 8, 0);
        anti_rt_atomic_store(&joiner_waits, 8, 0);
        anti_rt_atomic_store(&stop_spinning, 8, 0);
        job = anti_rt_job_start(join_spinner, NULL, 0, sizeof answer);
        anti_rt_parallel(items, ITEMS, sizeof items[0], 2, sizeof(int64_t),
                         slow_chunk, NULL, &results, &got);
        CHECK(got == 2);
        free(results);
        anti_rt_atomic_store(&stop_spinning, 8, 1);
        anti_rt_job_join(job, sizeof answer, &answer);
        CHECK(answer == 1);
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
    anti_rt_job_start(wait_for_good, NULL, 0, 0);
    await(1);
}

/* Results whose product of count and size would wrap. */
static void too_large(void)
{
    void *results = NULL;
    int64_t got = 0;

    anti_rt_parallel(items, ITEMS, sizeof items[0], 4, INT64_MAX / 4,
                     sum_chunk, NULL, &results, &got);
}

static const struct {
    const char *name;
    void (*run)(void);
} cases[] = {
    {"chunks", chunks},
    {"chunks_of_the_option", chunks_of_the_option},
    {"chunks_of_the_machine", chunks_of_the_machine},
    {"chunks_in_a_chunk", chunks_in_a_chunk},
    {"chunks_at_once", chunks_at_once},
    {"jobs", jobs},
    {"job_of_nothing", job_of_nothing},
    {"jobs_in_a_job", jobs_in_a_job},
    {"jobs_at_once", jobs_at_once},
    {"jobs_of_chunks", jobs_of_chunks},
    {"joiner_beside_a_caller", joiner_beside_a_caller},
    {"several_callers", several_callers},
    {"ends_with_a_job", ends_with_a_job},
    {"too_large", too_large}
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
