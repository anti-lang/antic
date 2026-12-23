/* The layouts of Anti's str and []str, as a function of the runtime takes
   and gives them: the bytes or the texts and their count. The NUL after
   the bytes of a str lies outside the count. */

#ifndef ANTI_RT_STR_H
#define ANTI_RT_STR_H

#include <stdint.h>

struct anti_text {
    const unsigned char *ptr;
    int64_t len;
};

struct anti_slice {
    struct anti_text *ptr;
    int64_t len;
};

#endif
