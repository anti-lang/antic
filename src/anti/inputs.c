/* The files that the key of an output names, and whether the compile of
   that output read them as the key has them. */

#include "inputs.h"

#include <stdlib.h>
#include <string.h>

#include "digest.h"
#include "fault.h"
#include "files.h"
#include "say.h"
#include "sha256.h"

void inputs_note(struct inputs *in, enum input_kind kind, const char *path,
                 const struct platform_identity *identity, const char hex[65])
{
    struct input *one;

    if (in == NULL) {
        return;
    }
    if (in->count == in->capacity) {
        in->items = files_grow(in->items, &in->capacity, sizeof *in->items);
    }
    one = &in->items[in->count++];
    memset(one, 0, sizeof *one);
    text_append(&one->path, path);
    one->kind = kind;
    one->known = identity != NULL;
    if (identity != NULL) {
        one->identity = *identity;
    }
    memcpy(one->hex, hex, sizeof one->hex);
}

bool inputs_digest(struct inputs *in, enum input_kind kind, const char *path,
                   char hex[65])
{
    struct platform_identity identity;
    /* The state comes before the digest. A write after it then shows as
       another state, whichever bytes the digest took. */
    bool known = in != NULL && platform_identity(path, &identity);

    if (!sha256_file(path, hex)) {
        return false;
    }
    inputs_note(in, kind, path, known ? &identity : NULL, hex);
    return true;
}

/* The driver calls this for each file it read. */
static void read_note(void *context, const char *path, const char *bytes,
                      size_t length)
{
    struct inputs *in = context;
    struct input_read *one;

    /* The second pass over the library files follows the order of the
       first. */
    if (in->repeated < in->read_count) {
        one = &in->reads[in->repeated];
        if (strcmp(text_cstr(&one->path), path) == 0 &&
            one->bytes.length == length &&
            memcmp(text_cstr(&one->bytes), bytes, length) == 0) {
            in->repeated++;
            return;
        }
        in->repeated = 0;
    }
    if (in->read_count == in->read_capacity) {
        in->reads = files_grow(in->reads, &in->read_capacity,
                               sizeof *in->reads);
    }
    one = &in->reads[in->read_count++];
    memset(one, 0, sizeof *one);
    text_append(&one->path, path);
    text_append_bytes(&one->bytes, bytes, length);
}

void inputs_watch(struct inputs *in, struct options *o)
{
    o->file_read = read_note;
    o->file_context = in;
}

static int read_order(const void *a, const void *b)
{
    const struct input_read *x = a;
    const struct input_read *y = b;

    return strcmp(text_cstr(&x->path), text_cstr(&y->path));
}

/* Whether the file has the state and the digest that one holds. */
static bool same_file(const struct input *one, bool digest)
{
    struct platform_identity now;
    char hex[65];

    if (!one->known || !platform_identity(text_cstr(&one->path), &now) ||
        !platform_same_identity(&now, &one->identity)) {
        return false;
    }
    return !digest || (sha256_file(text_cstr(&one->path), hex) &&
                       strcmp(hex, one->hex) == 0);
}

/* Whether every read of one agrees with it. A file that antic did not read
   under this path is compared as a file of the user. */
static bool same_reads(const struct inputs *in, const struct input *one)
{
    size_t low = 0;
    size_t high = in->read_count;
    size_t i;

    while (low < high) {
        size_t middle = low + (high - low) / 2;
        if (strcmp(text_cstr(&in->reads[middle].path),
                   text_cstr(&one->path)) < 0) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    for (i = low; i < in->read_count &&
                  strcmp(text_cstr(&in->reads[i].path),
                         text_cstr(&one->path)) == 0; i++) {
        struct anti_sha256 digest;
        char hex[65];

        anti_rt_sha256_init(&digest);
        anti_rt_sha256_update(&digest, in->reads[i].bytes.data,
                              in->reads[i].bytes.length);
        anti_rt_sha256_hex(&digest, hex);
        if (strcmp(hex, one->hex) != 0) {
            return false;
        }
    }
    return i > low || same_file(one, true);
}

bool inputs_unchanged(struct inputs *in)
{
    size_t i;

    if (in->read_count > 1) {
        qsort(in->reads, in->read_count, sizeof *in->reads, read_order);
    }
    for (i = 0; i < in->count; i++) {
        const struct input *one = &in->items[i];
        bool same;
        if (one->kind == INPUT_ARCHIVE) {
            /* Their number follows the host, as in cache_runtime. */
            ANTI_FAULT_HOLD(true);
            same = same_file(one, false);
            ANTI_FAULT_HOLD(false);
        } else {
            same = one->kind == INPUT_BUILT ? same_reads(in, one)
                                            : same_file(one, true);
        }
        if (!same) {
            inputs_say_changed(text_cstr(&one->path));
            return false;
        }
    }
    return true;
}

void inputs_say_changed(const char *path)
{
    say_anti("`%s` changed while the build read it, build again\n", path);
}

void inputs_free(struct inputs *in)
{
    size_t i;

    for (i = 0; i < in->count; i++) {
        text_free(&in->items[i].path);
    }
    for (i = 0; i < in->read_count; i++) {
        text_free(&in->reads[i].path);
        text_free(&in->reads[i].bytes);
    }
    free(in->items);
    free(in->reads);
    memset(in, 0, sizeof *in);
}
