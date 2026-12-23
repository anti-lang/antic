/* Fault injection for the tests: the n-th call of a kind fails with an
   error that the variable ANTI_FAULT names. fault.h states the form of
   the variable and the seam. Only a build of ANTIC_FAULTS compiles this
   file, into antic_faults, anti_faults and the runtime of
   runtime-faults/, see tools/faults.cmake. */

#include "fault.h"

#include <errno.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* The names of the kinds in the variable, in the order of the enum. */
static const char *const kind_names[ANTI_RT_FAULT_KINDS] = {
    "alloc", "open", "read",  "write", "close", "remove", "rename", "mkdir",
    "stat",  "seek", "run",   "wait",  "thread", "lock",  "sleep", "env",
};

/* The errno values a test may name. Each stands in the errno.h of every
   system Anti runs on.

   DESIGN: a call of Windows reports its error through GetLastError,
   which the Windows halves of the platform layers print and test, so a
   failed call of the seam sets that error as well, through
   ANTI_FAULT_SYSTEM of fault.h. windows is the number of the error of
   Windows that a refused call of the same kind gives, written as a
   number since this file branches on no host, by rule 22 of
   docs/c-guidelines.md. The comment beside each names it. */
static const struct {
    const char *name;
    int code;
    unsigned long windows;
} errors[] = {
    {"EPERM", EPERM, 5},            /* ERROR_ACCESS_DENIED */
    {"ENOENT", ENOENT, 2},          /* ERROR_FILE_NOT_FOUND */
    {"EINTR", EINTR, 31},           /* ERROR_GEN_FAILURE */
    {"EIO", EIO, 31},               /* ERROR_GEN_FAILURE */
    {"EBADF", EBADF, 6},            /* ERROR_INVALID_HANDLE */
    {"ECHILD", ECHILD, 31},         /* ERROR_GEN_FAILURE */
    {"EAGAIN", EAGAIN, 170},        /* ERROR_BUSY */
    {"ENOMEM", ENOMEM, 8},          /* ERROR_NOT_ENOUGH_MEMORY */
    {"EACCES", EACCES, 5},          /* ERROR_ACCESS_DENIED */
    {"EBUSY", EBUSY, 170},          /* ERROR_BUSY */
    {"EEXIST", EEXIST, 183},        /* ERROR_ALREADY_EXISTS */
    {"EXDEV", EXDEV, 17},           /* ERROR_NOT_SAME_DEVICE */
    {"ENOTDIR", ENOTDIR, 267},      /* ERROR_DIRECTORY */
    {"EISDIR", EISDIR, 5},          /* ERROR_ACCESS_DENIED */
    {"EINVAL", EINVAL, 87},         /* ERROR_INVALID_PARAMETER */
    {"ENFILE", ENFILE, 4},          /* ERROR_TOO_MANY_OPEN_FILES */
    {"EMFILE", EMFILE, 4},          /* ERROR_TOO_MANY_OPEN_FILES */
    {"EFBIG", EFBIG, 112},          /* ERROR_DISK_FULL */
    {"ENOSPC", ENOSPC, 112},        /* ERROR_DISK_FULL */
    {"EROFS", EROFS, 19},           /* ERROR_WRITE_PROTECT */
    {"EPIPE", EPIPE, 109},          /* ERROR_BROKEN_PIPE */
    {"ENAMETOOLONG", ENAMETOOLONG, 206}, /* ERROR_FILENAME_EXCED_RANGE */
    {"ELOOP", ELOOP, 1921},         /* ERROR_CANT_RESOLVE_FILENAME */
};

/* The word that runs a command in place of an error, and its code. */
#define RUN_WORD "RUN"
#define RUN_CODE (-1)

/* ERROR_GEN_FAILURE, for an errno value the table does not hold. */
#define WINDOWS_GENERAL_FAILURE 31

/* The entries a variable may hold. */
#define FAULTS_MAX 8

struct fault {
    enum anti_rt_fault_kind kind;
    int64_t at;
    int code;
};

/* DESIGN: the state of the seam is global, since a count runs over the
   whole process. Every thread of a program may reach a seam, so each
   value is an atomic of C11, which rule 1 of docs/c-guidelines.md lets
   stand outside atomic.c, as no extension of the compiler. The variable is
   read once, by the first call: state goes from 0 to 1 while that call
   reads it and to 2 when the entries stand, and a call that finds 1
   waits for 2. The entries are written before state becomes 2 and never
   after. */
static atomic_int state;
static struct fault faults[FAULTS_MAX];
static int fault_count;
static _Atomic int64_t counts[ANTI_RT_FAULT_KINDS];
/* The depth of anti_rt_fault_hold, above 0 while the calls go uncounted. */
static atomic_int holds;

/* The streams whose read or write failed, until fclose. */
#define STREAMS_MAX 8
static _Atomic(FILE *) failed_streams[STREAMS_MAX];

/* DESIGN: a malformed variable is a mistake of the test that sets it,
   and a seam that went on without it would let that test pass for the
   wrong reason. So the process ends, with a status no other path of
   antic, anti or a program gives. */
static _Noreturn void malformed(const char *text, const char *why)
{
    fprintf(stderr, "ANTI_FAULT=%s: %s\n", text, why);
    exit(125);
}

/* The kind named by the len bytes at name, or ANTI_RT_FAULT_KINDS. */
static enum anti_rt_fault_kind kind_named(const char *name, size_t len)
{
    int i;

    for (i = 0; i < ANTI_RT_FAULT_KINDS; i++) {
        if (strlen(kind_names[i]) == len &&
            memcmp(kind_names[i], name, len) == 0) {
            return (enum anti_rt_fault_kind)i;
        }
    }
    return ANTI_RT_FAULT_KINDS;
}

/* The errno value named by the len bytes at name, RUN_CODE for RUN_WORD,
   or 0. */
static int code_named(const char *name, size_t len)
{
    size_t i;

    if (len == strlen(RUN_WORD) && memcmp(name, RUN_WORD, len) == 0) {
        return RUN_CODE;
    }
    for (i = 0; i < sizeof errors / sizeof errors[0]; i++) {
        if (strlen(errors[i].name) == len &&
            memcmp(errors[i].name, name, len) == 0) {
            return errors[i].code;
        }
    }
    return 0;
}

/* The count of the len digits at text, or 0 for none, another byte or a
   count past 10^9. */
static int64_t count_of(const char *text, size_t len)
{
    int64_t n = 0;
    size_t i;

    if (len == 0 || len > 9) {
        return 0;
    }
    for (i = 0; i < len; i++) {
        if (text[i] < '0' || text[i] > '9') {
            return 0;
        }
        n = n * 10 + (text[i] - '0');
    }
    return n;
}

/* Read the entries of the variable into faults. */
static void read_variable(void)
{
    const char *text = getenv("ANTI_FAULT");
    const char *at = text;

    if (text == NULL || text[0] == '\0') {
        return;
    }
    while (*at != '\0') {
        const char *end = strchr(at, ',');
        const char *first;
        const char *second;
        size_t len;
        struct fault f;

        if (end == NULL) {
            end = at + strlen(at);
        }
        len = (size_t)(end - at);
        first = memchr(at, ':', len);
        second = first != NULL ? memchr(first + 1, ':', (size_t)(end - first - 1))
                               : NULL;
        if (second == NULL) {
            malformed(text, "an entry is not <kind>:<n>:<error>");
        }
        f.kind = kind_named(at, (size_t)(first - at));
        f.at = count_of(first + 1, (size_t)(second - first - 1));
        f.code = code_named(second + 1, (size_t)(end - second - 1));
        if (f.kind == ANTI_RT_FAULT_KINDS) {
            malformed(text, "an entry names no kind of fault.h");
        }
        if (f.at == 0) {
            malformed(text, "an entry counts from 1");
        }
        if (f.code == 0) {
            malformed(text, "an entry names no error of fault.c");
        }
        if (fault_count == FAULTS_MAX) {
            malformed(text, "more than 8 entries");
        }
        faults[fault_count++] = f;
        at = *end == ',' ? end + 1 : end;
    }
}

/* Read the variable on the first call, and wait for that read on any
   other call that comes before it ends. */
static void ready(void)
{
    int expected = 0;

    if (atomic_load_explicit(&state, memory_order_acquire) == 2) {
        return;
    }
    if (atomic_compare_exchange_strong_explicit(&state, &expected, 1,
                                                memory_order_acq_rel,
                                                memory_order_acquire)) {
        read_variable();
        atomic_store_explicit(&state, 2, memory_order_release);
        return;
    }
    while (atomic_load_explicit(&state, memory_order_acquire) != 2) {
    }
}

void anti_rt_fault_hold(bool hold)
{
    atomic_fetch_add_explicit(&holds, hold ? 1 : -1, memory_order_relaxed);
}

/* Run the command of ANTI_FAULT_RUN. One that is missing or fails is a
   mistake of the test, as a malformed variable is. */
static void run_command(void)
{
    const char *command = getenv("ANTI_FAULT_RUN");

    fflush(NULL);
    if (command == NULL || system(command) != 0) {
        malformed(getenv("ANTI_FAULT"),
                  "the command of ANTI_FAULT_RUN failed");
    }
}

bool anti_rt_fault(enum anti_rt_fault_kind kind)
{
    int64_t n;
    int i;

    ready();
    if (fault_count == 0 ||
        atomic_load_explicit(&holds, memory_order_relaxed) > 0) {
        return false;
    }
    n = atomic_fetch_add_explicit(&counts[kind], 1, memory_order_relaxed) + 1;
    for (i = 0; i < fault_count; i++) {
        if (faults[i].kind == kind && faults[i].at == n) {
            if (faults[i].code == RUN_CODE) {
                run_command();
                return false;
            }
            errno = faults[i].code;
            return true;
        }
    }
    return false;
}

/* Mark f as a stream whose read or write failed. A table that is full
   leaves the mark out, and ferror then reads the stream alone. */
static void mark(FILE *f)
{
    int i;

    for (i = 0; i < STREAMS_MAX; i++) {
        FILE *empty = NULL;
        if (atomic_compare_exchange_strong_explicit(
                &failed_streams[i], &empty, f, memory_order_acq_rel,
                memory_order_acquire)) {
            return;
        }
    }
}

/* Whether f is marked, and with forget its mark taken away. */
static bool marked(FILE *f, bool forget)
{
    int i;

    for (i = 0; i < STREAMS_MAX; i++) {
        FILE *held = f;
        if (forget) {
            if (atomic_compare_exchange_strong_explicit(
                    &failed_streams[i], &held, NULL, memory_order_acq_rel,
                    memory_order_acquire)) {
                return true;
            }
        } else if (atomic_load_explicit(&failed_streams[i],
                                        memory_order_acquire) == f) {
            return true;
        }
    }
    return false;
}

size_t anti_rt_fault_fread(void *p, size_t size, size_t n, FILE *f)
{
    if (anti_rt_fault(ANTI_RT_FAULT_READ)) {
        mark(f);
        return 0;
    }
    return fread(p, size, n, f);
}

size_t anti_rt_fault_fwrite(const void *p, size_t size, size_t n, FILE *f)
{
    if (anti_rt_fault(ANTI_RT_FAULT_WRITE)) {
        mark(f);
        return 0;
    }
    return fwrite(p, size, n, f);
}

int anti_rt_fault_ferror(FILE *f)
{
    return ferror(f) || marked(f, false);
}

/* The stream is closed in either case, as fclose closes it when it
   fails, so no test leaks it. */
int anti_rt_fault_fclose(FILE *f)
{
    bool failed = anti_rt_fault(ANTI_RT_FAULT_CLOSE);
    int saved = errno;
    int closed;

    marked(f, true);
    closed = fclose(f);
    if (failed) {
        errno = saved;
        return EOF;
    }
    return closed;
}

unsigned long anti_rt_fault_system_error(void)
{
    int code = errno;
    size_t i;

    for (i = 0; i < sizeof errors / sizeof errors[0]; i++) {
        if (errors[i].code == code) {
            return errors[i].windows;
        }
    }
    return WINDOWS_GENERAL_FAILURE;
}
