/* The licence text, read from the notice that antic links into the
   program. */

#include <string.h>
#include "license.h"
#include "std.h"

/* The notice that antic links into every executable and shared library. */
extern const char anti_licenses[];

static const char begin[] = ANTI_NOTICE_BEGIN;
static const char end[] = ANTI_NOTICE_END;
static const char build[] = ANTI_NOTICE_BUILD;

/* DESIGN: the licence text is the notice between the markers without the
   build id, which is a fact of the binary and no licence. */
struct anti_text anti_rt_license_text(void)
{
    struct anti_text text;
    const char *from = anti_licenses;
    const char *to;

    if (strncmp(from, begin, sizeof begin - 1) == 0) {
        from += sizeof begin - 1;
    }
    if (strncmp(from, build, sizeof build - 1) == 0 &&
        strchr(from, '\n') != NULL) {
        from = strchr(from, '\n') + 1;
    }
    to = strstr(from, end);
    text.ptr = (const unsigned char *)from;
    text.len = to != NULL ? (int64_t)(to - from) : (int64_t)strlen(from);
    return text;
}
