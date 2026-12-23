#ifndef ANTI_DOC_H
#define ANTI_DOC_H

/* The interface of doc.c: `anti doc`. */

#include <stdbool.h>
#include <stddef.h>

#include "deps.h"

/* What a run writes. HTML is the form of the reference on anti-lang.com
   and Markdown the form a Hugo site mounts. */
enum doc_form { DOC_HTML, DOC_MARKDOWN };

/* One run of `anti doc`. Each source is a `.anti` file or a `.antl`
   file. roots are the search roots of the module paths, out takes the
   pages, work takes the library file of every source, package is the
   package name of the manifest or NULL outside a project, and runtime
   holds the library files of the runtime archive. graph holds the
   dependencies of the project, which every compile takes. */
struct doc_request {
    const char *const *sources;
    size_t source_count;
    const char *const *roots;
    size_t root_count;
    const char *out;
    const char *work;
    const char *package;
    const char *runtime;
    const struct dep_graph *graph;
    enum doc_form form;
};

/* `anti doc`: one page per module of r and an index of them, into its
   out. r holds at least one source: the command refuses a project
   without one through project_sources. Returns the exit status of the
   command. */
int doc_run(const struct doc_request *r);

#endif
