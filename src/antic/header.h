#ifndef ANTIC_HEADER_H
#define ANTIC_HEADER_H

/* The interface of header.c: the C header of a library for C. */

#include <stdbool.h>
#include <stddef.h>

#include "sema.h"
#include "text.h"

/* The C header of a library for C: the export structs, unions, constants
   and functions of the given interfaces, in C types. name is the library
   name, which names the file name.h and its include guard. */
void header_write(struct text *out, const char *name,
                  const struct interface *const *ifaces, size_t count);

/* Whether name is a keyword of C, up to C23, or of C++, up to C++20. */
bool header_is_keyword(const struct name *name);

/* Whether name is a macro that the header writes itself or takes from
   <stddef.h>, such as ANTI_ALIGNAS. */
bool header_is_macro(const struct name *name);

/* Whether antic or its runtime defines the C name name in a program or in a
   header, so no item that crosses to C has it. */
bool header_is_antic_name(const struct name *name);

/* What writes a name into the file scope of the header. */
enum header_form {
    HEADER_ITEM,        /* an export function, constant or type */
    HEADER_VALUE,       /* a value of an exported enum */
    HEADER_BODY_FN      /* a public function of an exported struct or enum */
};

/* What C takes the name for. The name of a struct or a union is a tag and,
   through its typedef, an ordinary name as well. The name of an enum is a
   tag alone. */
enum header_space {
    HEADER_ORDINARY,
    HEADER_TYPE,
    HEADER_TAG,
    HEADER_MACRO
};

/* One name of the file scope of the header. */
struct header_name {
    struct text c;                  /* as the header writes it */
    enum header_form form;
    enum header_space space;
    const struct symbol *sym;       /* the item, or the type of owner */
    const struct name *owner;       /* the type of a value or a function */
    const struct name *name;        /* the Anti name */
    struct pos pos;                 /* nothing for a library file */
    const struct interface *home;   /* the interface that exports it */
};

struct header_names {
    struct header_name *items;
    size_t count;
    size_t capacity;
    const struct interface *const *ifaces;      /* of header_names_make */
    size_t iface_count;
};

/* Every name that the header of the given interfaces writes in its file
   scope, in their order. The interfaces outlive the names. */
void header_names_make(struct header_names *out,
                       const struct interface *const *ifaces, size_t count);

/* Append what that header calls a parameter or a field named name. */
void header_inner_name(struct text *out, const struct header_names *names,
                       const struct name *name);

/* Release the names that header_names_make gave. */
void header_names_free(struct header_names *names);

#endif
