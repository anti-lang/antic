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

#endif
