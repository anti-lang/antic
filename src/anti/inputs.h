#ifndef ANTI_INPUTS_H
#define ANTI_INPUTS_H

/* The interface of inputs.c: the files a key names, beside what the compile
   of that key read. */

#include <stdbool.h>
#include <stddef.h>

#include "driver.h"
#include "platform.h"
#include "text.h"

/* What a file of a key is, which decides how it is looked at again. */
enum input_kind {
    /* A file of the user: a source, a licence text. */
    INPUT_USER,
    /* A file that anti itself writes and antic reads: a library file, the
       source of a runner. */
    INPUT_BUILT,
    /* A file of the runtime archive, which the linker reads. */
    INPUT_ARCHIVE
};

struct input {
    struct text path;
    enum input_kind kind;
    /* The state of the file before the key took its digest. known is false
       where the system gave none. */
    struct platform_identity identity;
    bool known;
    char hex[65];
};

/* One file that antic read during the compile, with the bytes it read.

   PERF DECISION: a compile reads every library file of the project, twice,
   and its key names the few that it reaches. So the bytes are kept and a
   digest is taken for a file of the key alone. The bytes go with the
   compile. */
struct input_read {
    struct text path;
    struct text bytes;
};

/* DESIGN: T1349 and T1350 of docs/audit/tests-findings.md. A key takes the
   digests of its inputs at one time and antic reads the files at another.
   An edit or another build between the two put an output of one version
   under the key of the other, and every later build then took it. So each
   file that goes into a key is noted here with its digest and its state,
   and inputs_unchanged looks at every one of them again after the compile
   and before the key is stored.

   A file of the user is unchanged when it has the same bytes and is the
   same file: its size, its time of change and its identity. An edit that
   is undone during the compile then counts as a change, since antic may
   have read the text in between.

   A file that anti builds is put in its place as a whole, and another build
   of the unchanged project may put equal bytes there under a new identity.
   That is no change, so its state decides nothing. Its digest alone would
   miss a file that was replaced and then replaced back during the compile.
   antic reads these files in this process, so inputs_watch keeps the bytes
   it read, and the digest of each read has to agree with the key.

   A file of the runtime archive is compared by its state alone, as the
   file of digests of cache_runtime does. */
struct inputs {
    struct input *items;
    size_t count;
    size_t capacity;
    struct input_read *reads;
    size_t read_count;
    size_t read_capacity;
    size_t repeated;            /* the read that the next one may repeat */
};

/* The digest of the file at path into hex. With in, which may be NULL, the
   file is noted there as well. Returns false when it cannot be read. */
bool inputs_digest(struct inputs *in, enum input_kind kind, const char *path,
                   char hex[65]);

/* Note a file whose state and digest the caller took. in may be NULL. */
void inputs_note(struct inputs *in, enum input_kind kind, const char *path,
                 const struct platform_identity *identity, const char hex[65]);

/* Make a compile with the options o note in in what antic reads. */
void inputs_watch(struct inputs *in, struct options *o);

/* Whether every file noted in in is what the compile read. Returns false
   with a message that names the first one that is not. */
bool inputs_unchanged(struct inputs *in);

/* Say that the file at path changed during the run. */
void inputs_say_changed(const char *path);

/* Free what in holds of the files it noted. */
void inputs_free(struct inputs *in);

#endif
