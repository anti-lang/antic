#ifndef ANTIC_PATTERN_H
#define ANTIC_PATTERN_H

/* The interface of pattern.c, the check of a pattern literal with PCRE2. */

#include <stdbool.h>
#include <stddef.h>

/* The room a message of pattern_compiles takes. */
#define ANTI_PATTERN_MESSAGE 320

/* Whether the pattern of length bytes compiles. When it does not, *offset
   is the byte PCRE2 names and message says what is wrong and names that
   byte, ended by a NUL and cut to room bytes. */
bool pattern_compiles(const char *bytes, size_t length, size_t *offset,
                      char *message, size_t room);

/* A verb that PCRE2 may lose: the byte where it stands, its name as
   `(*THEN)`, and what stands beside it, as "the lookaround `(?=`". */
struct pattern_verb {
    size_t offset;
    const char *verb;
    const char *beside;
};

/* Whether the pattern of length bytes, which compiles, holds a verb, as
   `(*ACCEPT)` or `(*PRUNE)`, that PCRE2 may lose to something beside it, with
   the first such verb in *found. */
bool pattern_doubtful_verb(const char *bytes, size_t length,
                           struct pattern_verb *found);

#endif
