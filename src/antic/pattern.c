/* Checks a pattern literal. It compiles the pattern through the PCRE2
   wrapper of the runtime, so the checker reaches the runtime through this
   file alone. */

#include "pattern.h"

#include <stdint.h>

#include "../rt/regex.h"

_Static_assert(ANTI_PATTERN_MESSAGE == ANTI_RT_REGEX_REFUSAL_ROOM,
               "a refusal of the runtime fits the message of the checker");

bool pattern_compiles(const char *bytes, size_t length, size_t *offset,
                      char *message, size_t room)
{
    int32_t code = 0;
    int64_t at = 0;
    void *compiled = anti_rt_regex_compile((const unsigned char *)bytes,
                                           (int64_t)length, &code, &at);

    if (compiled != NULL) {
        anti_rt_regex_free(compiled);
        return true;
    }
    *offset = (size_t)at;
    (void)anti_rt_regex_refusal_into(code, -1, (unsigned char *)message,
                                     (int64_t)room);
    return false;
}
