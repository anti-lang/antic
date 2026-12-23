/* anti_rt_fs_read of src/rt/fs.c, the reader of a whole file that the
   trace of the runtime calls, and anti_rt_fs_list, the listing of a
   directory of anti.fs. */

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/antic/platform.h"
#include "../binary_stdio.h"
#include "check.h"
#include "files.h"
#include "std.h"

#define LISTED "unit-fs-list"

static void write_bytes(const char *name, const char *bytes, size_t n)
{
    FILE *f = platform_open(name, true);

    CHECK(f != NULL);
    if (f != NULL) {
        CHECK(fwrite(bytes, 1, n, f) == n);
        CHECK(fclose(f) == 0);
    }
}

/* Whether the n texts at names hold name. */
static bool holds(const struct anti_text *names, int64_t n, const char *name)
{
    size_t length = strlen(name);
    int64_t i;

    for (i = 0; i < n; i++) {
        if ((size_t)names[i].len == length &&
            memcmp(names[i].ptr, name, length) == 0) {
            return true;
        }
    }
    return false;
}

/* A directory has no size. The end of its stream lies at the largest offset
   on some systems, for which a caller would ask 2^63 bytes. */
static void size_of_a_directory(void)
{
#if !defined(_WIN32)
    void *dir = anti_rt_fs_open((const unsigned char *)".", 1, 0);

    CHECK(dir != NULL);
    if (dir != NULL) {
        errno = 0;
        CHECK(anti_rt_fs_size(dir) == -1);
        CHECK(errno == EISDIR);
        CHECK(fclose(dir) == 0);
    }
#endif
}

/* The listing passes over `.` and `..` alone. A name of one byte that is
   no dot, a name of two bytes that starts with no dot and one of a dot
   and another byte are entries. */
static void list_short_names(void)
{
    static const char *const names[] = {"a", "ab", ".a"};
    struct anti_text *listed;
    int64_t count = -1;
    size_t i;

    CHECK(files_make_dirs(LISTED));
    listed = anti_rt_fs_list((const unsigned char *)LISTED,
                             (int64_t)strlen(LISTED), &count);
    CHECK(listed != NULL);
    CHECK(count == 0);
    free(listed);
    count = -1;
    for (i = 0; i < sizeof names / sizeof names[0]; i++) {
        char path[64];
        snprintf(path, sizeof path, "%s/%s", LISTED, names[i]);
        write_bytes(path, "x", 1);
    }
    listed = anti_rt_fs_list((const unsigned char *)LISTED,
                             (int64_t)strlen(LISTED), &count);
    CHECK(listed != NULL);
    if (listed != NULL) {
        CHECK(count == 3);
        for (i = 0; i < sizeof names / sizeof names[0]; i++) {
            CHECK(holds(listed, count, names[i]));
        }
        free(listed);
    }
    for (i = 0; i < sizeof names / sizeof names[0]; i++) {
        char path[64];
        snprintf(path, sizeof path, "%s/%s", LISTED, names[i]);
        CHECK(remove(path) == 0);
    }
    CHECK(remove(LISTED) == 0);
}

void test_fs(void)
{
    static const char name[] = "fs_read.bin";
    unsigned char *bytes;
    int64_t length = -1;

    /* The bytes, a NUL byte among them, with a NUL after the last. */
    write_bytes(name, "ab\0c", 4);
    bytes = anti_rt_fs_read(name, &length);
    CHECK(bytes != NULL);
    if (bytes != NULL) {
        CHECK(length == 4);
        CHECK(memcmp(bytes, "ab\0c", 5) == 0);
        free(bytes);
    }
    /* An empty file gives a buffer of one NUL. */
    write_bytes(name, "", 0);
    length = -1;
    bytes = anti_rt_fs_read(name, &length);
    CHECK(bytes != NULL);
    if (bytes != NULL) {
        CHECK(length == 0);
        CHECK(bytes[0] == '\0');
        free(bytes);
    }
    remove(name);
    /* A file that is not there, and a directory, give NULL. A directory
       is refused before its size is read: Linux opens one as a stream
       whose end lies at the largest offset, and the read asked malloc
       for 2^63 bytes, which ASan stops. */
    CHECK(anti_rt_fs_read(name, &length) == NULL);
    errno = 0;
    CHECK(anti_rt_fs_read(".", &length) == NULL);
#if !defined(_WIN32)
    CHECK(errno == EISDIR);
#endif
    size_of_a_directory();
    list_short_names();
}
