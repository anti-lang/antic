#ifndef ANTIC_MODPATH_H
#define ANTIC_MODPATH_H

/* The interface of modpath.c. A module path names a module: lowercase
   identifiers joined by dots, as com.niese.geo, that mirror the
   directories under a search root. */

#include <stdbool.h>
#include <stddef.h>

#include "text.h"

/* The suffix of an Anti source file. It stands here alone, so the driver,
   the module path and every tool that walks a project spell it once. */
#define SOURCE_SUFFIX ".anti"

/* Append the module path of source file source to out. The path is the
   file's path under the first root that holds it, once both are absolute
   and normalised, with dots for slashes and without the suffix. Outside
   every root it is the file name alone.
   Returns false and writes a message to error for a segment that is not a
   lowercase identifier or that is a keyword. */
bool modpath_of_source(const char *source, const char *const *roots,
                           size_t root_count, struct text *out, char *error,
                           size_t error_size);

/* DESIGN: the path of source under the first root that holds it, or its
   file name alone when no root does, appended to out. It is the form a
   failed assertion and a failed dev-mode check name, so a library file
   holds the same bytes whichever checkout compiled it. The module path
   comes from the same text. */
void modpath_file_of_source(const char *source, const char *const *roots,
                            size_t root_count, struct text *out);

/* Whether path starts with the segment anti, which the language's own
   libraries use. */
bool modpath_reserved(const char *path);

/* The first segment of the module path path that is a keyword, with its
   length in *length, or NULL when no segment is one. */
const char *modpath_keyword(const char *path, size_t *length);

/* The number of segments of the module path path, one more than its
   dots. An empty path counts one segment. */
size_t modpath_segments(const char *path);

/* The last segment, the name an import declares. */
const char *modpath_last(const char *path);

#endif
