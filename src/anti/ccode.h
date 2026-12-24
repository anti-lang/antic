#ifndef ANTI_CCODE_H
#define ANTI_CCODE_H

/* The interface of ccode.c: the C code of a project, which `[c]` of the
   manifest names, by `TOOL-17` of docs/v2-spec.md. */

#include <stdbool.h>
#include <stddef.h>

#include "files.h"
#include "linked.h"
#include "manifest.h"
#include "target.h"
#include "text.h"

/* The objects and the archives of the C code of a project for one target:
   the object of each source in the order of `sources`, and then `objects`.
   digests[i] is the digest of paths[i], for linked_objects. */
struct ccode_objects {
    struct text *paths;
    struct linked_digest *digests;
    size_t count;
};

/* Whether `[c]` of m has what a build for t needs. manifest_path stands in
   the message.

   [provisional] DESIGN: the keys of `[c]` serve the host, and `[c.<target>]`
   replaces each one for its target. `flags` alone hold for every target,
   since `-O2` and `-Ic` say nothing of a machine. A compiler and an object
   do, and one of the host would fail at the link, after every compile, with
   a message of the linker. So a build for another target whose `[c]` has
   sources needs a `compiler` of its own, and one whose `[c]` has objects
   needs `objects`, which may be an empty list. */
bool ccode_fits(const struct manifest *m, const char *manifest_path,
                enum target t);

/* Compile the sources of `[c]` of m for t, where the object that stands does
   not hold, into the directory obj_dir of the objects of the build, and
   give them with the objects of the manifest in out. A path of `[c]` starts
   from the working directory, which is the directory of the project: only
   the project that the command runs in has its C code built. Returns false
   after a message. The caller frees out with ccode_free either way. */
bool ccode_build(const struct manifest *m, const char *manifest_path,
                 enum target t, const char *obj_dir,
                 struct ccode_objects *out);

/* Free the paths and the digests of o, and leave o empty. */
void ccode_free(struct ccode_objects *o);

/* Append to out the files that the dep file of the C compiler names, one
   path each: what stands after the colon of each rule. The text is a
   makefile as clang and gcc write it. Returns false when it holds no rule
   or no file. */
bool ccode_dependencies(const char *text, struct files_list *out);

#endif
