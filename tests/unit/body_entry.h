/* A function as an entry of a table that a unit test writes. antic writes
   the tables of a program, so the runtime holds no such conversion. */

#ifndef BODY_ENTRY_H
#define BODY_ENTRY_H

#include "../../src/rt/object.h"

/* The function body as an entry of a table, through a union as
   anti_rt_entry_body of src/rt/object.c reads it back. */
static inline const void *body_entry(anti_rt_body body)
{
    union {
        const void *entry;
        anti_rt_body body;
    } cast;

    cast.body = body;
    return cast.entry;
}

#endif
