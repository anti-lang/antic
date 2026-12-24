#ifndef ANTI_LINKED_H
#define ANTI_LINKED_H

/* The interface of linked.c: a link of `anti build` or `anti test` in a
   directory of the process, whose files then take their places. */

#include <stdbool.h>

#include "driver.h"
#include "inputs.h"
#include "target.h"
#include "text.h"

/* DESIGN: antic, the linker, dsymutil and llvm-strip write in place, and
   two builds at once would share a program and the files beside it. A link
   therefore writes into a directory of the process beside the program. Each
   file then replaces the one at its place as a whole, by T1348 of
   docs/audit/tests-findings.md. The directory and not the name of the
   program holds the number of the process, since the linker puts the name
   into the signature and the build id. A process that runs the old program
   keeps it: the new one is another file, so the system never finds other
   bytes under the signature of the old. */
struct linked {
    const char *place;          /* the program, which the caller owns */
    enum target target;
    struct text dir;            /* the directory of the process */
    struct text program;        /* the program in it */
    struct text object;         /* the place of the object of a dev link */
    struct text files;          /* the lines of the key for its files */
    struct inputs *in;          /* takes the files read at a shared place */
    /* The directory of the objects that the link reads, absolute, and the
       path of each of them. */
    struct text objects_dir;
    struct text *objects;
    const char **object_paths;
    size_t object_count;
};

/* The SHA-256 digest of an object in hexadecimal. */
struct linked_digest {
    char hex[65];
};

/* Make the directory of the process for a link of the program at place, and
   remove those of processes that run no more. in takes the files that the
   link reads. Returns false with a message when it cannot be made. */
bool linked_open(struct linked *l, const char *place, enum target target,
                 struct inputs *in);

/* Give each object of o a second name in the directory of l, which
   linked_run then hands to the link. digests[i] is the digest that the key
   holds for objects[i] of o. Returns false with a message that names an
   object which has another.

   DESIGN: another build may replace an object at its place while the
   linker reads it, and the linker does not say what it read. A second name
   keeps the file it names, whatever takes the first one, so the link reads
   the bytes that the key names. T1348 of docs/audit/tests-findings.md. The
   name below the directory is the absolute path of the object, and
   objects_root of driver.h leaves that path in the debug map, where a
   debugger finds the object. A file system without second names lets the
   link read the object at its place, and l->in then compares its state. */
bool linked_objects(struct linked *l, const struct options *o,
                    const struct linked_digest *digests);

/* Run antic on the options o with the program in the directory of l as
   its output. Returns the status of antic.

   DESIGN: the debug map of a link that keeps its debug information names
   the object of the program by its absolute path, so the object of such a
   link, with stays, takes its place before the link reads it, by a second
   name as linked_objects gives the others. The debug map of a release link names it below the directory of the link, by
   debug_map_root of driver.h, and the object moves with the program. The
   second names that linked_objects gave stay until linked_install then,
   since dsymutil reads the debug information of a C object by the name that
   the debug map holds. */
int linked_run(struct linked *l, const struct options *o, bool stays);

/* Put every file of the directory of l at its place. Returns false with a
   message when one cannot be put there. */
bool linked_install(struct linked *l);

/* linked_install, and then store key beside the program with a line
   `output <digest> <path>` for every file of the link, by cache_holds_files
   of cache.h. Returns false with a message, and leaves every place as it
   was, when a file noted in l->in is not what the link read. */
bool linked_store(struct linked *l, const struct text *key);

/* Remove the directory of l with what it still holds. */
void linked_close(struct linked *l);

#endif
