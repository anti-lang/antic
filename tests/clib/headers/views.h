/* views.h, the C interface of com.example.views, written by antic.
   Do not edit. A failure that Anti cannot report calls abort(). */
#ifndef VIEWS_H
#define VIEWS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define ANTI_ALIGNAS(n) alignas(n)
extern "C" {
#else
#define ANTI_ALIGNAS(n) _Alignas(n)
#endif

/* An Anti error. A function that may fail returns a pointer to one,
   or NULL on success. C passes it on and never reads its layout. */
struct anti_Error;

/**
 * The levels of a log.
 *
 * The second paragraph follows an empty line.
 */
enum Level {
    Level_Quiet = 0,
    Level_Loud = 1
};

/** A struct whose fields have the names of macros of `<stdint.h>`. */
typedef struct Limits {
    int32_t SIZE_MAX_;
    uint8_t UINT8_MAX_;
} Limits;

/** A link of a chain, which names its own type. */
typedef struct Link {
    int32_t value;
    struct Link *next;
    void (*call)(void);
} Link;

/** A union that names its own type. */
typedef union Either {
    uint64_t whole;
    union Either *other;
} Either;

/** The packed header of a box. */
#pragma pack(push, 1)
typedef struct Header {
    uint8_t tag;
    uint32_t size;
} Header;
#pragma pack(pop)

/** A struct with a packed field. */
typedef struct Box {
    Header head;
    int32_t depth;
} Box;

/* The optional value ?i32. */
struct anti_opt_i32 {
    int32_t value;
    bool has;
};

/** The level after a level. */
uint8_t louder(uint8_t l);
/** A value that may be none. */
struct anti_opt_i32 half(int32_t n);
/** The value of a link that the caller keeps. */
int32_t value_of(Link * /* non-null */ l);
/** The larger of the two limits. */
int32_t limit_of(Limits l);
/** The result of a function that may fail, or zero. */
int32_t attempt(struct anti_Error *(*f)(int32_t, int32_t * /* non-null */, void *), void *f_context, int32_t n);
/** The whole of a union. */
uint64_t whole_of(Either e);

/** The size the header names. */
uint32_t Box_size(Box * /* non-null */ self);

#ifdef __cplusplus
}
#endif

#endif
