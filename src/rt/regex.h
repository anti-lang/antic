/* What src/rt/regex.c shares with antic: the compile of a pattern with
   PCRE2, the words of a refusal and the pieces of a template. Then the
   literals, which src/rt/patterns.c defines, and the layouts of the
   records of anti.regex that it reads.

   DESIGN: one definition read from both sides. antic checks every pattern
   literal with it, and the program compiles the same literal with it at
   start. The two read a pattern with the same options and the same
   library. antic compiles src/rt/regex.c into its own program. */

#ifndef ANTI_RT_REGEX_H
#define ANTI_RT_REGEX_H

#include <stddef.h>
#include <stdint.h>

#include "str.h"

/* src/rt/regex.c, which antic compiles into its own program as well. */

/* The compiled form of the pattern of length bytes at bytes, or NULL when
   it does not compile. Then *code holds the error number of PCRE2 and
   *offset the byte of the pattern where PCRE2 stopped, or *code one of the
   two numbers below and *offset the byte of the setting. The caller owns the
   handle and gives it back with anti_rt_regex_free. */
void *anti_rt_regex_compile(const unsigned char *bytes, int64_t length,
                            int32_t *code, int64_t *offset);

/* The form of the pattern of length bytes at bytes, which compiles, that
   searches a text holding bad UTF-8. */
void *anti_rt_regex_compile_lenient(const unsigned char *bytes,
                                    int64_t length);

/* The numbers of a pattern refused for its setting `(*ANY)` or `(*ANYCRLF)`.
   PCRE2 numbers the errors of a compile from 101 on. */
#define ANTI_RT_REGEX_ANY 1
#define ANTI_RT_REGEX_ANYCRLF 2

/* Give back what one of the two made. A NULL does nothing. */
void anti_rt_regex_free(void *compiled);

/* Write the message PCRE2 gives for the error number code into out, a
   buffer of room bytes, ended by a NUL. The message is cut to fit. */
void anti_rt_regex_message_into(int32_t code, unsigned char *out,
                                size_t room);

/* The room one message of PCRE2 takes, its NUL included. */
#define ANTI_RT_REGEX_MESSAGE_ROOM 256

/* Write why a pattern did not compile into out, a buffer of room bytes,
   ended by a NUL and cut to fit: the words of the error number code and
   the byte offset, as `BadPattern` and the refusal of a literal give
   them. An offset below 0 leaves the byte out. Returns the count of bytes
   before the NUL. */
int64_t anti_rt_regex_refusal_into(int32_t code, int64_t offset,
                                   unsigned char *out, int64_t room);

/* The room one refusal takes, its NUL included. */
#define ANTI_RT_REGEX_REFUSAL_ROOM 320

/* The kinds of piece a replacement template is made of. */
enum anti_rt_piece_kind {
    ANTI_RT_PIECE_TEXT,     /* bytes written as they stand */
    ANTI_RT_PIECE_NUMBER,   /* `$1` and `${1}`: a group by its number */
    ANTI_RT_PIECE_NAME      /* `${name}`: a group by its name */
};

/* One piece of a template. start and length give the bytes of a text
   piece and the name of a named group, both in the template. */
struct anti_rt_piece {
    enum anti_rt_piece_kind kind;
    int64_t start;
    int64_t length;
    int64_t number;
};

/* Read the piece of the template of length bytes at bytes that starts at
   *offset into *piece and move *offset past it. Returns 0 at the end of
   the template and 1 otherwise. */
int anti_rt_regex_piece(const unsigned char *bytes, int64_t length,
                        int64_t *offset, struct anti_rt_piece *piece);

/* src/rt/patterns.c, which a program links and antic does not. */

/* The pattern of `compile`, as anti_rt_regex_compile gives it. The caller
   gives it back with anti_rt_regex_delete. */
void *anti_rt_regex_make(const unsigned char *bytes, int64_t length,
                         int32_t *code, int64_t *offset);

/* Give back a pattern with each form that was compiled of it. */
void anti_rt_regex_delete(void *pattern);

/* The pattern literal of length bytes at bytes, compiled before main. A
   literal that does not compile stops the program. */
void *anti_rt_regex_literal(const unsigned char *bytes, int64_t length);

/* Mark the object of a literal as kept until exit. */
void anti_rt_regex_kept(const void *object);

/* The layouts of the records of anti.regex that patterns.c reads. The
   unit test regex_contract compares each with its record. */

/* The layout of anti.regex.Match. pattern, subject, from, options and
   run_end are the search that found the match, which group runs again. */
struct anti_match {
    struct anti_text text;
    int64_t start;
    int64_t end;
    const void *pattern;
    struct anti_text subject;
    int64_t from;
    int64_t options;
    int64_t run_end;
};

/* The layout of anti.regex.Matches: the pattern, the searched text, the
   byte where the next search starts and its options. No bad UTF-8 stands
   from that byte up to run_end. A run_end before it says nothing. */
struct anti_matches {
    const void *pattern;
    struct anti_text subject;
    int64_t at;
    int64_t options;
    int64_t run_end;
};

/* The next match of the walk it into *out. 1 for a match and 0 after the
   last. */
int32_t anti_rt_regex_next(struct anti_matches *it, struct anti_match *out);

#endif
