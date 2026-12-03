#ifndef ANTI_BIND_H
#define ANTI_BIND_H

/* The interface of bind.c: `anti bind`. */

#include <stdbool.h>
#include <stddef.h>

/* `anti bind <api.json>` and `anti bind --clang <header>...`. */
struct bind_request {
    const char *input;          /* the API description or the first header */
    bool clang;                 /* input is a header */
    /* With clang, the headers after the first, which clang reads after
       it in one translation unit into the one module. */
    const char *const *more_headers;
    size_t more_header_count;
    const char *module;         /* NULL: anti.<name of the input> */
    const char *out_dir;
    const char *runtime;
    const char *target;         /* NULL: the host */
    const char *const *includes;
    size_t include_count;
    const char *const *defines;
    size_t define_count;
};

/* Write <library>.anti into out_dir, with shim_<library>.c when a
   function of a header is inline. Returns the exit status of the
   command. */
int bind_run(const struct bind_request *request);

#endif
