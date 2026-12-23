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

/* Whether name is a keyword of C11 or of C++17. */
bool header_is_keyword(const struct name *name);

/* Whether name is a macro that the header writes itself or takes from
   <stddef.h>, such as ANTI_ALIGNAS. */
bool header_is_macro(const struct name *name);

/* Append the C name of an exported type or constant: the name, and a
   trailing _ where C or C++ reserves it. */
void header_item_name(struct text *out, const struct name *name);

/* Append the C name of the value of an exported enum named type. */
void header_value_name(struct text *out, const struct name *type,
                       const struct name *value);

#endif
