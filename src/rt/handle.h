/* The table of handles, src/rt/handle.c, behind `Handle` and `HandleKind`
   of anti.lang, by the rules LIB-2 and LIB-3 of docs/v2-spec.md. */

#ifndef ANTI_RT_HANDLE_H
#define ANTI_RT_HANDLE_H

#include <stdint.h>

/* The layout of anti.lang.Handle: the index of an entry and the
   generation the entry had when it opened. The empty handle holds two
   zeros, and no entry has the generation 0. */
struct anti_handle {
    int64_t index;
    int64_t generation;
};

/* What ends the value of an entry that is still open at exit. */
typedef void anti_rt_handle_close(void *value);

/* Open an entry that holds value, and give its handle. kind is an address
   that tells the entries of one library type from those of every other,
   and nothing reads what stands there. At exit the runtime calls close on
   the value of an entry that is still open. close waits for no other
   thread, which may wait for the exit itself. report is the line that a dev
   build then writes, whose bytes stay as they are until the program ends. A
   length of 0 writes none. Memory that runs out for the table ends the
   program. */
struct anti_handle anti_rt_handle_open(const void *kind, void *value,
                                       anti_rt_handle_close *close,
                                       const unsigned char *report,
                                       int64_t report_length);

/* The value of the entry that index and generation name. It ends the
   program with "stale handle in `<operation>`" when no open entry of kind
   has them. Once the exit closes the handles, such a call on any other
   thread waits for the process to end instead. */
void *anti_rt_handle_get(const void *kind, int64_t index,
                         int64_t generation, const unsigned char *operation,
                         int64_t operation_length);

/* The value of the entry, as anti_rt_handle_get gives it, and the end of
   the entry. Every handle that names the entry is stale from then on. The
   caller ends the value, and close is not called for it. */
void *anti_rt_handle_take(const void *kind, int64_t index,
                          int64_t generation, const unsigned char *operation,
                          int64_t operation_length);

#endif
