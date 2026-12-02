#ifndef ANTIC_COFF_H
#define ANTIC_COFF_H

/* The interface of coff.c: the join of COFF objects into one relocatable
   object. */

#include <stdbool.h>
#include <stddef.h>

#include "text.h"

/* A COFF object to join: the name a message gives it and its bytes. */
struct coff_input {
    const char *name;
    const unsigned char *data;
    size_t size;
};

/* Join the objects into one COFF object in out, as `ld.lld -r` joins them
   on ELF. A reference of one object to a symbol that another defines
   takes that symbol. Returns false and appends the reason to
   error when count is 0 or the joined object would link to another
   program than the objects do. */
bool coff_join(const struct coff_input *inputs, size_t count,
               struct text *out, struct text *error);

#endif
