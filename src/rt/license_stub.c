/* The empty licence text of a bundled static library. It is the empty
   text that src/rt/license.c gives for a notice without one, never a NULL
   pointer, since a caller prints it with `%.*s`. */

#include "std.h"

/* The licence text in a static library for C. A bundled runtime carries
   this object instead of the one of src/rt/license.c, because an archive has
   no anti_licenses notice to read. The notice of such a library comes
   from its package header, which `anti license --from-archive` reads. */
struct anti_text anti_rt_license_text(void)
{
    struct anti_text text;

    text.ptr = (const unsigned char *)"";
    text.len = 0;
    return text;
}
