/* The platform layer of the runtime, src/rt/platform.h, on the host. It
   checks the steps of a long sleep and the environment in full length
   and in UTF-8. It also checks the forms of a Windows path, the clocks
   and the entropy. Then the locks, the condition variables, the threads
   and the word of a lock across threads it starts. Last the files and
   the directories under a name outside ASCII, the walk of the stack, the
   module of an address and the debugger library of the system. Then the
   memory at an alignment, the arguments and the environment of the
   process and what the processor reports. */

#if defined(__APPLE__)
#define _DARWIN_C_SOURCE
#elif !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#endif

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../binary_stdio.h"
#include "../../src/rt/cpu_level.h"
#include "../../src/rt/platform.h"
#include "check.h"

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

int check_failures;

#define LIBRARY_UTF8 LIBRARY_DIR "/platform-\xc3\xbc/" LIBRARY_NAME
#define FILE_UTF8 LIBRARY_DIR "/platform-\xc3\xbc/file-\xc3\xa9.txt"
#define MADE_DIR LIBRARY_DIR "/platform-made-\xc3\xa9"
#define MADE_LINK LIBRARY_DIR "/platform-link"
#define MOVED_UTF8 LIBRARY_DIR "/platform-\xc3\xbc/moved-\xc3\xa9.txt"

/* The nanoseconds a wait of total sleeps in its steps, which is at least
   total and less than a millisecond more. Each step waits at most a day
   and none is INFINITE. The count of steps goes to steps. */
static int64_t slept(int64_t total, int64_t *steps)
{
    int64_t left = total;
    int64_t done = 0;

    *steps = 0;
    while (left > 0) {
        uint32_t step = anti_rt_sleep_step(left);

        CHECK(step > 0);
        CHECK(step <= ANTI_RT_SLEEP_STEP_MAX);
        CHECK(step != 0xFFFFFFFFu);
        left -= (int64_t)step * 1000000;
        done += (int64_t)step * 1000000;
        (*steps)++;
    }
    return done;
}

static void sleep_steps(void)
{
    int64_t steps;
    /* 2^32 milliseconds, which a Sleep of 32 bits takes as 0. */
    int64_t wrapped = (int64_t)4294967296 * 1000000;
    /* 4294967295 milliseconds, which a Sleep takes as INFINITE. */
    int64_t infinite = (int64_t)4294967295 * 1000000;

    CHECK(anti_rt_sleep_step(1) == 1);
    CHECK(anti_rt_sleep_step(999999) == 1);
    CHECK(anti_rt_sleep_step(1000000) == 1);
    CHECK(anti_rt_sleep_step(1000001) == 2);
    CHECK(anti_rt_sleep_step(wrapped) == ANTI_RT_SLEEP_STEP_MAX);
    CHECK(anti_rt_sleep_step(INT64_MAX) == ANTI_RT_SLEEP_STEP_MAX);
    CHECK(slept(1, &steps) == 1000000 && steps == 1);
    CHECK(slept(wrapped, &steps) == wrapped);
    CHECK(steps == 50);
    CHECK(slept(infinite, &steps) == infinite);
    CHECK(slept(infinite + 1, &steps) == infinite + 1000000);
}

/* Set the variable name to value on the host, in UTF-8 bytes. */
static void put(const char *name, const char *value)
{
#if defined(_WIN32)
    wchar_t wide_name[64];
    wchar_t *wide = malloc((strlen(value) + 1) * sizeof *wide);

    CHECK(wide != NULL);
    if (wide == NULL) {
        return;
    }
    MultiByteToWideChar(CP_UTF8, 0, name, -1, wide_name, 64);
    MultiByteToWideChar(CP_UTF8, 0, value, -1, wide, (int)strlen(value) + 1);
    SetEnvironmentVariableW(wide_name, wide);
    free(wide);
#else
    setenv(name, value, 1);
#endif
}

static void environment(void)
{
    enum { LENGTH = 5000 };
    char *long_value = malloc(LENGTH + 1);
    char *value = NULL;

    CHECK(long_value != NULL);
    if (long_value == NULL) {
        return;
    }
    /* A value past the 1024 bytes of the ANSI reader of old. */
    memset(long_value, 'a', LENGTH);
    long_value[LENGTH] = '\0';
    put("ANTI_RT_PLATFORM_TEST", long_value);
    CHECK(anti_rt_getenv("ANTI_RT_PLATFORM_TEST", &value) == 0);
    CHECK(value != NULL && strcmp(value, long_value) == 0);
    free(value);
    free(long_value);

    /* A value outside ASCII, which the ANSI code page does not hold. */
    put("ANTI_RT_PLATFORM_TEST", "/tmp/\xc3\xbc\xe2\x82\xac/anti.toml");
    value = NULL;
    CHECK(anti_rt_getenv("ANTI_RT_PLATFORM_TEST", &value) == 0);
    CHECK(value != NULL &&
          strcmp(value, "/tmp/\xc3\xbc\xe2\x82\xac/anti.toml") == 0);
    free(value);

    value = NULL;
    CHECK(anti_rt_getenv("ANTI_RT_PLATFORM_UNSET", &value) == 0);
    CHECK(value == NULL);
}

/* The monotonic clock never goes back, and the wall clock stands after
   2026-01-01. A sleep of a millisecond passes at least one on the
   monotonic clock. The entropy fills every byte it is asked for, and two
   draws of 32 bytes differ. */
static void clocks_and_entropy(void)
{
    int64_t before = anti_rt_monotonic();
    int64_t after;
    unsigned char one[32];
    unsigned char two[32];

    anti_rt_sleep(1000000);
    after = anti_rt_monotonic();
    CHECK(after - before >= 1000000);
    CHECK(anti_rt_wall() > (int64_t)1767225600 * 1000000000);
    memset(one, 0, sizeof one);
    memset(two, 0, sizeof two);
    CHECK(anti_rt_entropy(one, sizeof one) == 0);
    CHECK(anti_rt_entropy(two, 5) == 0);
    CHECK(anti_rt_entropy(two + 5, sizeof two - 5) == 0);
    CHECK(memcmp(one, two, sizeof one) != 0);
}

/* The state the threads below share. stage moves 0, 1, 2 under the
   lock of the monitor, and each side waits on its own condition. */
enum { TO_THREAD, TO_MAIN };
enum { ROUNDS = 20000 };

static struct anti_rt_monitor *shared;
static int stage;
static struct anti_rt_word word;
static int64_t counted;

static void counter(void)
{
    int64_t i;

    for (i = 0; i < ROUNDS; i++) {
        anti_rt_word_lock(&word);
        counted++;
        anti_rt_word_unlock(&word);
    }
    anti_rt_monitor_hold(shared);
    stage++;
    anti_rt_monitor_wake_all(shared, TO_MAIN);
    anti_rt_monitor_release(shared);
}

static void answer(void)
{
    anti_rt_monitor_hold(shared);
    while (stage == 0) {
        anti_rt_monitor_wait(shared, TO_THREAD);
    }
    stage = 2;
    anti_rt_monitor_wake_one(shared, TO_MAIN);
    anti_rt_monitor_release(shared);
}

/* A thread waits on one condition until main wakes it, and main waits on
   the other until it answers. Two threads count under the word of a
   lock beside main, and none of the counts is lost. A named lock holds
   and gives back. */
static void locks_and_threads(void)
{
    int64_t i;

    CHECK(anti_rt_processors() >= 1);
#if defined(__APPLE__)
    CHECK(anti_rt_thread_block() != NULL);
#else
    CHECK(anti_rt_thread_block() == NULL);
#endif
    shared = anti_rt_monitor_new();
    CHECK(shared != NULL);
    if (shared == NULL) {
        return;
    }
    CHECK(anti_rt_thread_start(answer) == 0);
    anti_rt_monitor_hold(shared);
    stage = 1;
    anti_rt_monitor_wake_all(shared, TO_THREAD);
    while (stage != 2) {
        anti_rt_monitor_wait(shared, TO_MAIN);
    }
    stage = 0;
    anti_rt_monitor_release(shared);

    CHECK(anti_rt_thread_start(counter) == 0);
    CHECK(anti_rt_thread_start(counter) == 0);
    for (i = 0; i < ROUNDS; i++) {
        anti_rt_word_lock(&word);
        counted++;
        anti_rt_word_unlock(&word);
    }
    anti_rt_monitor_hold(shared);
    while (stage != 2) {
        anti_rt_monitor_wait(shared, TO_MAIN);
    }
    anti_rt_monitor_release(shared);
    anti_rt_word_lock(&word);
    CHECK(counted == 3 * ROUNDS);
    anti_rt_word_unlock(&word);
    anti_rt_monitor_free(shared);

    for (i = 0; i < ANTI_RT_LOCK_COUNT; i++) {
        anti_rt_lock_hold((enum anti_rt_lock)i);
        anti_rt_lock_release((enum anti_rt_lock)i);
    }
}

/* What a listing saw: the two names the test looks for, and the count
   of entries after which it stops. */
struct seen {
    int file;
    int library;
    int stop_after;
    int entries;
};

static int saw(void *context, const unsigned char *name, size_t length)
{
    struct seen *s = context;

    s->entries++;
    if (length == strlen("file-\xc3\xa9.txt") &&
        memcmp(name, "file-\xc3\xa9.txt", length) == 0) {
        s->file++;
    }
    if (length == strlen(LIBRARY_NAME) &&
        memcmp(name, LIBRARY_NAME, length) == 0) {
        s->library++;
    }
    if (s->entries == s->stop_after) {
        errno = ENOMEM;
        return -1;
    }
    return 0;
}

#if defined(_WIN32)
/* The file the walk of a drive looks for in the working directory. */
#define DRIVE_PROBE "rt-platform-drive-probe"

static int saw_probe(void *context, const unsigned char *name, size_t length)
{
    int *found = context;

    if (length == strlen(DRIVE_PROBE) &&
        memcmp(name, DRIVE_PROBE, length) == 0) {
        (*found)++;
    }
    return 0;
}

/* `C:` names the current directory of the drive, as Windows reads a
   path, and never its root, in the listing as in the opendir of the
   static C runtime. The working directory of the test lies below the
   root, and the listing of its drive names the file the test writes
   there. */
static void drive_relative(void)
{
    char here[MAX_PATH];
    char drive[3];
    int found = 0;
    DWORD written = GetCurrentDirectoryA(sizeof here, here);
    FILE *f;

    CHECK(written > 3 && written < sizeof here && here[1] == ':');
    if (written <= 3 || written >= sizeof here || here[1] != ':') {
        return;
    }
    f = anti_rt_file_open(DRIVE_PROBE, ANTI_FILE_WRITE);
    CHECK(f != NULL);
    if (f == NULL) {
        return;
    }
    CHECK(fclose(f) == 0);
    drive[0] = here[0];
    drive[1] = ':';
    drive[2] = '\0';
    CHECK(anti_rt_directory_list(drive, saw_probe, &found) == 0);
    CHECK(found == 1);
    CHECK(anti_rt_file_remove(DRIVE_PROBE) == 0);
}
#endif

/* A file name that is no UTF-8 keeps its bytes, so the name a listing
   gives opens the file, by decision 7 of "Decisions of 2026-10-11".
   Linux takes any bytes but `/` and NUL in a name. Windows takes any
   units, a surrogate alone among them, which the layer writes as the
   three bytes of its value. macOS refuses a name that is no UTF-8 with
   EILSEQ, so it has none to list. */
#if defined(_WIN32)
#define RAW_NAME "raw-\xed\xa0\x80.txt"
#else
#define RAW_NAME "raw-\xff.txt"
#endif
#define RAW_DIR LIBRARY_DIR "/platform-\xc3\xbc"

static int saw_raw(void *context, const unsigned char *name, size_t length)
{
    int *found = context;

    if (length == strlen(RAW_NAME) && memcmp(name, RAW_NAME, length) == 0) {
        (*found)++;
    }
    return 0;
}

static void names_kept(void)
{
    int found = 0;
    FILE *f;

#if defined(_WIN32)
    /* The name is made through the wide function of the system, so that
       the layer reads one it did not write. */
    static const wchar_t name[] = L"/raw-\xD800.txt";
    wchar_t wide[4096];
    HANDLE made;
    int units = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, RAW_DIR,
                                    -1, wide, 4000);

    CHECK(units > 0);
    if (units <= 0) {
        return;
    }
    memcpy(wide + units - 1, name, sizeof name);
    made = CreateFileW(wide, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(made != INVALID_HANDLE_VALUE);
    if (made == INVALID_HANDLE_VALUE) {
        return;
    }
    CHECK(CloseHandle(made));
#else
    f = fopen(RAW_DIR "/" RAW_NAME, "wb");
#if defined(__APPLE__)
    CHECK(f == NULL && errno == EILSEQ);
    if (f != NULL) {
        fclose(f);
        remove(RAW_DIR "/" RAW_NAME);
    }
    return;
#else
    CHECK(f != NULL);
    if (f == NULL) {
        return;
    }
    CHECK(fclose(f) == 0);
#endif
#endif
    CHECK(anti_rt_directory_list(RAW_DIR, saw_raw, &found) == 0);
    CHECK(found == 1);
    f = anti_rt_file_open(RAW_DIR "/" RAW_NAME, ANTI_FILE_READ);
    CHECK(f != NULL);
    if (f != NULL) {
        CHECK(fclose(f) == 0);
    }
    CHECK(anti_rt_file_remove(RAW_DIR "/" RAW_NAME) == 0);
}

/* A directory under a name outside ASCII is made and removed. Each refusal
   has the one errno value that platform.h gives it on every system. */
static void directories(void)
{
    FILE *f;

    CHECK(anti_rt_directory_make(MADE_DIR) == 0);
    errno = 0;
    CHECK(anti_rt_directory_make(MADE_DIR) == -1);
    CHECK(errno == EEXIST);
    errno = 0;
    CHECK(anti_rt_directory_make("/") == -1);
    CHECK(errno == EEXIST);
    f = anti_rt_file_open(MADE_DIR "/file", ANTI_FILE_WRITE);
    CHECK(f != NULL);
    if (f != NULL) {
        CHECK(fclose(f) == 0);
    }
    errno = 0;
    CHECK(anti_rt_directory_remove(MADE_DIR) == -1);
    CHECK(errno == EEXIST);
    errno = 0;
    CHECK(anti_rt_directory_remove(MADE_DIR "/file") == -1);
    CHECK(errno == ENOTDIR);
    CHECK(anti_rt_file_remove(MADE_DIR "/file") == 0);
    errno = 0;
    CHECK(anti_rt_file_remove(MADE_DIR) == -1);
    CHECK(errno == EISDIR);
    CHECK(anti_rt_directory_remove(MADE_DIR) == 0);
    errno = 0;
    CHECK(anti_rt_directory_remove(MADE_DIR) == -1);
    CHECK(errno == ENOENT);
#if !defined(_WIN32)
    {
        struct stat info;
        mode_t old = umask(027);

        CHECK(anti_rt_directory_make(MADE_DIR) == 0);
        umask(old);
        CHECK(stat(MADE_DIR, &info) == 0);
        CHECK((info.st_mode & 0777) == 0750);
        /* A link is no directory: remove_dir refuses it, and remove takes
           the link and leaves the directory. */
        CHECK(symlink(MADE_DIR, MADE_LINK) == 0);
        errno = 0;
        CHECK(anti_rt_directory_make(MADE_LINK) == -1);
        CHECK(errno == EEXIST);
        errno = 0;
        CHECK(anti_rt_directory_remove(MADE_LINK) == -1);
        CHECK(errno == ENOTDIR);
        /* With a `/` after it the path names the directory. */
        errno = 0;
        CHECK(anti_rt_file_remove(MADE_LINK "/") == -1);
        CHECK(errno == EISDIR);
        CHECK(anti_rt_file_remove(MADE_LINK) == 0);
        CHECK(stat(MADE_DIR, &info) == 0);
        CHECK(anti_rt_directory_remove(MADE_DIR) == 0);
    }
#endif
}

/* A file under a name outside ASCII is written, measured, listed,
   renamed and removed, and each failure reports through errno. */
static void files(void)
{
    struct seen s = {0, 0, 0, 0};
    FILE *f = anti_rt_file_open(FILE_UTF8, ANTI_FILE_WRITE);
    FILE *dir;

    CHECK(f != NULL);
    if (f == NULL) {
        return;
    }
    CHECK(fwrite("abcdef", 1, 6, f) == 6);
    CHECK(anti_rt_file_tell(f) == 6);
    CHECK(anti_rt_file_seek(f, 2, SEEK_SET) == 0);
    CHECK(anti_rt_file_tell(f) == 2);
    CHECK(anti_rt_file_seek(f, 0, SEEK_END) == 0);
    CHECK(anti_rt_file_tell(f) == 6);
    CHECK(anti_rt_file_is_directory(f) == 0);
    CHECK(fclose(f) == 0);

    /* Append keeps the six bytes and writes after them, and a mode that
       is none of the three is refused. */
    f = anti_rt_file_open(FILE_UTF8, ANTI_FILE_APPEND);
    CHECK(f != NULL);
    if (f != NULL) {
        CHECK(fwrite("gh", 1, 2, f) == 2);
        CHECK(anti_rt_file_seek(f, 0, SEEK_END) == 0);
        CHECK(anti_rt_file_tell(f) == 8);
        CHECK(fclose(f) == 0);
    }
    errno = 0;
    CHECK(anti_rt_file_open(FILE_UTF8, ANTI_FILE_APPEND + 1) == NULL);
    CHECK(errno == EINVAL);
    errno = 0;
    CHECK(anti_rt_file_open(FILE_UTF8, -1) == NULL);
    CHECK(errno == EINVAL);

    CHECK(anti_rt_directory_list(LIBRARY_DIR "/platform-\xc3\xbc", saw, &s) ==
          0);
    CHECK(s.file == 1);
    CHECK(s.library == 1);
    s.entries = 0;
    s.stop_after = 1;
    errno = 0;
    CHECK(anti_rt_directory_list(LIBRARY_DIR "/platform-\xc3\xbc", saw, &s) ==
          -1);
    CHECK(errno == ENOMEM);
    CHECK(s.entries == 1);
    errno = 0;
    CHECK(anti_rt_directory_list(LIBRARY_DIR "/platform-missing", saw, &s) ==
          -1);
    CHECK(errno == ENOENT);
    errno = 0;
    CHECK(anti_rt_directory_list("", saw, &s) == -1);
    CHECK(errno == ENOENT);
    /* A file is no directory, and the listing says so on every system. */
    errno = 0;
    CHECK(anti_rt_directory_list(FILE_UTF8, saw, &s) == -1);
    CHECK(errno == ENOTDIR);

    /* POSIX opens a directory as a stream, and Windows opens none. */
    dir = anti_rt_file_open(LIBRARY_DIR, ANTI_FILE_READ);
    if (dir != NULL) {
        CHECK(anti_rt_is_windows() == 0);
        CHECK(anti_rt_file_is_directory(dir) == 1);
        fclose(dir);
    }

    CHECK(anti_rt_file_rename(FILE_UTF8, MOVED_UTF8) == 0);
    errno = 0;
    CHECK(anti_rt_file_open(FILE_UTF8, ANTI_FILE_READ) == NULL);
    CHECK(errno == ENOENT);
    f = anti_rt_file_open(MOVED_UTF8, ANTI_FILE_READ);
    CHECK(f != NULL);
    if (f != NULL) {
        CHECK(anti_rt_file_seek(f, 0, SEEK_END) == 0);
        CHECK(anti_rt_file_tell(f) == 8);
        fclose(f);
    }
    CHECK(anti_rt_file_remove(MOVED_UTF8) == 0);
    errno = 0;
    CHECK(anti_rt_file_remove(MOVED_UTF8) == -1);
    CHECK(errno == ENOENT);
    errno = 0;
    CHECK(anti_rt_file_rename(FILE_UTF8, MOVED_UTF8) == -1);
    CHECK(errno == ENOENT);
    if (anti_rt_is_windows() != 0) {
        /* Windows reads a path as UTF-16, and bytes that are no UTF-8
           name no file. */
        errno = 0;
        CHECK(anti_rt_file_open("\xff.txt", ANTI_FILE_WRITE) == NULL);
        CHECK(errno == EINVAL);
    }
}

/* The walk gives the return address into this function first. The module
   of a function of the program is the program, and of a function of a
   library that library. The debugger library knows nothing on the
   systems that have none. */
/* A walk from depth calls of walk_deep below the caller. Each call goes
   through a volatile pointer and stores its result after the call, so
   no call is inlined or made a jump, and each keeps its frame. */
static int64_t walk_deep(int depth, uint64_t *into, int64_t room);
static int64_t (*volatile deeper)(int, uint64_t *, int64_t) = walk_deep;

static int64_t walk_deep(int depth, uint64_t *into, int64_t room)
{
    volatile int64_t n;

    if (depth == 0) {
        n = anti_rt_trace_walk(into, room, 0);
    } else {
        n = deeper(depth - 1, into, room);
    }
    return n;
}

/* What a call takes is gone from the rest of the stack. */
static size_t left_below(volatile unsigned char *mark)
{
    volatile unsigned char room[4096];

    room[0] = mark[0];
    mark[0] = room[0];
    return anti_rt_stack_left();
}

static void stack_left(void)
{
    volatile unsigned char mark[1] = {0};
    size_t left = anti_rt_stack_left();
    size_t below = left_below(mark);

    CHECK(left > 64 * 1024);
    CHECK(below < left && left - below >= 4096);
}

#if !defined(_WIN32)
/* The lowest number that no open file of this process has. */
static int lowest_file(void)
{
    int file = dup(2);

    close(file);
    return file;
}
#endif

/* A file goes into pages whole, and what is no file with bytes into none.
   Windows reads no file so. */
static void pages(void)
{
    static const char bytes[] = "a file of pages";
    static const char path[] = "pages.bin";
    struct anti_rt_pages p;
    struct anti_rt_monitor *m = anti_rt_monitor_of(ANTI_RT_LOCK_TEST);
    FILE *f = anti_rt_file_open(path, ANTI_FILE_WRITE);
#if !defined(_WIN32)
    int free_file;
#endif

    CHECK(f != NULL && fwrite(bytes, 1, sizeof bytes, f) == sizeof bytes);
    CHECK(f != NULL && fclose(f) == 0);
#if defined(_WIN32)
    CHECK(!anti_rt_pages_read(path, false, &p));
#else
    /* The read closes its descriptor, and the read of a trap leaves it. */
    free_file = lowest_file();
    CHECK(anti_rt_pages_read(path, false, &p) && p.size == sizeof bytes);
    CHECK(p.bytes != NULL && memcmp(p.bytes, bytes, sizeof bytes) == 0);
    CHECK(lowest_file() == free_file);
#if defined(__APPLE__)
    /* The file is newer than this process, and a time of long ago is older
       than both. */
    CHECK(!anti_rt_older_than_program(p.changed, path));
    CHECK(anti_rt_older_than_program(1, path));
    CHECK(!anti_rt_older_than_program(p.changed + 1000000000, path));
    CHECK(!anti_rt_older_than_program(1, "no-such-file"));
#endif
    anti_rt_pages_free(&p);
    CHECK(anti_rt_pages_read(path, true, &p));
    CHECK(lowest_file() > free_file);
    anti_rt_pages_free(&p);
#endif
    CHECK(anti_rt_file_remove(path) == 0);
    CHECK(!anti_rt_pages_read(path, false, &p) && p.bytes == NULL);
    CHECK(!anti_rt_pages_read(".", false, &p) && p.bytes == NULL);
    /* The lock that a thread holds is refused to this one as well. */
    CHECK(anti_rt_monitor_try(m));
    CHECK(!anti_rt_monitor_try(m));
    anti_rt_monitor_release(m);
}

/* The walk keeps as many frames as its room holds, on every system, and
   counts a skip below zero as zero. Windows stopped at 64 and gave
   nothing for a skip below zero. */
static void deep_traces(void)
{
    static uint64_t frames[200];
    int64_t n = deeper(100, frames, 200);
    uint64_t first[8];
    int64_t here = anti_rt_trace_walk(first, 8, 0);

    CHECK(n > 100);
    CHECK(deeper(100, frames, 70) == 70);
    CHECK(here >= 1);
    CHECK(anti_rt_trace_walk(first, 8, -1) == here);
    CHECK(anti_rt_trace_walk(first, -1, 0) == 0);
}

/* The address of the symbol of the shared library of the build, loaded
   from its path outside ASCII through the loader of the system, or 0.
   The program holds the library until it ends. */
static uint64_t library_symbol(void)
{
#if defined(_WIN32)
    union {
        FARPROC from;
        const void *to;
    } cast;
    wchar_t path[MAX_PATH];
    HMODULE handle;

    MultiByteToWideChar(CP_UTF8, 0, LIBRARY_UTF8, -1, path, MAX_PATH);
    handle = LoadLibraryW(path);
    if (handle == NULL) {
        return 0;
    }
    cast.from = GetProcAddress(handle, "shared_library_value");
    return (uint64_t)(uintptr_t)cast.to;
#else
    void *handle = dlopen(LIBRARY_UTF8, RTLD_NOW | RTLD_LOCAL);

    return handle == NULL
               ? 0
               : (uint64_t)(uintptr_t)dlsym(handle, "shared_library_value");
#endif
}

static void traces(void)
{
    struct anti_rt_module program;
    struct anti_rt_module library;
    struct anti_rt_debug_answer answer;
    uint64_t frames[8];
    uint64_t here = (uint64_t)(uintptr_t)traces;
    int64_t n = anti_rt_trace_walk(frames, 8, 0);
    uint64_t symbol = library_symbol();

    CHECK(n >= 1);
    CHECK(anti_rt_trace_walk(frames, 0, 0) == 0);
    CHECK(anti_rt_trace_walk(frames, 8, 1) == n - 1 || n == 8);

    CHECK(!anti_rt_module_at(0, &program));
    CHECK(anti_rt_module_at(here, &program));
    CHECK(strstr(program.path, "rt_platform_tests") != NULL);
    CHECK(program.base != 0 || program.format == ANTI_RT_IMAGE_ELF);
    if (n >= 1) {
        CHECK(anti_rt_module_at(frames[0] - 1, &library));
        CHECK(library.base == program.base);
    }
#if defined(__APPLE__)
    CHECK(program.format == ANTI_RT_IMAGE_MACHO);
    CHECK(!program.notice_read);
#elif defined(_WIN32)
    CHECK(program.format == ANTI_RT_IMAGE_PE);
    /* The program has no notice, and the linker takes the empty default
       of the platform file. */
    CHECK(program.notice_read);
    CHECK(program.notice != NULL && program.notice[0] == '\0');
#else
    CHECK(program.format == ANTI_RT_IMAGE_ELF);
    CHECK(program.headers != NULL && program.header_count > 0);
    CHECK(program.notice_read);
    CHECK(program.notice == NULL);
#endif

    CHECK(symbol != 0);
    CHECK(anti_rt_module_at(symbol, &library));
    CHECK(strstr(library.path, LIBRARY_NAME) != NULL);
    CHECK(strstr(library.path, "platform-\xc3\xbc") != NULL);
    CHECK(library.base != program.base);
    CHECK(library.format == program.format);
    CHECK(library.notice_read == (library.format == ANTI_RT_IMAGE_PE));
    CHECK(library.notice == NULL);

    anti_rt_debug_lookup(here, program.base, &answer);
    if (program.format != ANTI_RT_IMAGE_PE) {
        CHECK(answer.function[0] == '\0');
        CHECK(answer.file[0] == '\0');
        CHECK(answer.line == 0);
    }
}

/* Memory at every alignment from 1 to 4096 lies on it, holds what is
   written to it and goes back. The runtime may mark it as kept. */
static void aligned_memory(void)
{
    size_t align;

    for (align = 1; align <= 4096; align *= 2) {
        unsigned char *p = anti_rt_malloc_aligned(100, align);
        CHECK(p != NULL);
        if (p == NULL) {
            continue;
        }
        /* The memory of Windows stands at the alignment of malloc. */
#if defined(_WIN32)
        CHECK((uintptr_t)p % (align < 16 ? align : 16) == 0);
#else
        CHECK((uintptr_t)p % align == 0);
#endif
        memset(p, 0xA5, 100);
        CHECK(p[0] == 0xA5 && p[99] == 0xA5);
        anti_rt_memory_kept(p);
        free(p);
    }
}

/* A list of the layer and its count strings. A program keeps them until
   exit, and the test gives them back. */
static void free_list(char **list, size_t count)
{
    size_t i;

    for (i = 0; list != NULL && i < count; i++) {
        free(list[i]);
    }
    free(list);
}

/* The arguments of the process as UTF-8, which unit_platform passes as
   `one`, `two words` and u with diaeresis. macOS and Linux take them from
   argv and repair a byte that is no UTF-8. Windows reads them from the
   command line in UTF-16. */
static void process_arguments(int argc, char **argv)
{
    size_t count = 0;
    char **list = anti_rt_process_arguments(argc, argv, &count);

    CHECK(list != NULL);
    if (list == NULL) {
        return;
    }
    CHECK(count == 4);
    CHECK(count == (size_t)argc);
    if (count == 4) {
        CHECK(list[0][0] != '\0');
        CHECK_STR(list[1], "one");
        CHECK_STR(list[2], "two words");
        CHECK_STR(list[3], "\xc3\xbc");
    }
    free_list(list, count);
#if !defined(_WIN32)
    {
        char name[] = "program";
        char broken[] = "a\xff" "b";
        char *given[3] = {name, broken, NULL};

        count = 0;
        list = anti_rt_process_arguments(2, given, &count);
        CHECK(list != NULL && count == 2);
        if (list != NULL && count == 2) {
            CHECK_STR(list[0], "program");
            CHECK_STR(list[1], "a\xef\xbf\xbd" "b");
        }
        free_list(list, count);
    }
#endif
}

/* The environment of the process holds a variable set by the program,
   with its value outside ASCII, as name=value in UTF-8. */
static void process_environment(void)
{
    size_t count = 0;
    size_t i;
    int found = 0;
    char **list;

    put("ANTI_RT_PLATFORM_START", "\xc3\xbc\xe2\x82\xac");
    list = anti_rt_process_environment(&count);
    CHECK(list != NULL && count > 0);
    for (i = 0; list != NULL && i < count; i++) {
        if (strcmp(list[i], "ANTI_RT_PLATFORM_START=\xc3\xbc\xe2\x82\xac") ==
            0) {
            found = 1;
        }
    }
    CHECK(found);
    free_list(list, count);
}

/* What the processor reports. CPUID of x86_64 gives leaf 1 at least, and
   XCR0 has the x87 state set whenever the system turned XSAVE on. ARM64
   gives one level of the table, armv8.5 on Apple Silicon. */
static void processor(void)
{
#if defined(ANTI_RT_X86_64)
    uint32_t zero[4] = {0, 0, 0, 0};
    uint32_t one[4] = {0, 0, 0, 0};

    anti_rt_cpuid(0, 0, zero);
    CHECK(zero[0] >= 1);
    CHECK(zero[1] != 0);
    anti_rt_cpuid(1, 0, one);
    if ((one[2] & 1u << 27) != 0) {
        CHECK((anti_rt_xcr0() & 1u) != 0);
    }
#elif defined(ANTI_RT_ARM64)
    int32_t level = anti_rt_arm64_level();

    CHECK(level == ANTI_CPU_ARMV8_0 || level == ANTI_CPU_ARMV8_2 ||
          level == ANTI_CPU_ARMV8_5);
#if defined(__APPLE__)
    CHECK(level == ANTI_CPU_ARMV8_5);
#endif
#else
#error "the platform layer names no processor of the host"
#endif
}

int main(int argc, char **argv)
{
    sleep_steps();
    environment();
    clocks_and_entropy();
    locks_and_threads();
    files();
    directories();
    names_kept();
#if defined(_WIN32)
    drive_relative();
#endif
    traces();
    deep_traces();
    pages();
    stack_left();
    aligned_memory();
    process_arguments(argc, argv);
    process_environment();
    processor();
    if (check_failures != 0) {
        fprintf(stderr, "%d check(s) failed\n", check_failures);
        return 1;
    }
    return 0;
}
