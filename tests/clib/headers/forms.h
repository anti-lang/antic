/* forms.h, the C interface of com.example.forms, written by antic.
   Do not edit. A failure that Anti cannot report calls abort(). */
#ifndef FORMS_H
#define FORMS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define ANTI_ALIGNAS(n) alignas(n)
extern "C" {
#else
#define ANTI_ALIGNAS(n) _Alignas(n)
#endif

/** A struct that is a union. */
typedef union Word {
    uint32_t whole;
    float real;
} Word;

/* The tuple (*int, ?*int, [2]int). */
struct anti_tuple_ptr_int_optr_int_a2_int {
    int64_t * /* non-null */ _0;
    int64_t *_1;
    int64_t _2[2];
};

/** A flag that is set. */
#define ENABLED true
/** A flag that is clear. */
#define DISABLED false
/** A text with a bell and a tab in it. */
static const char BELL[] = "ring\007tab\011here";
/** A text with a quote, a backslash and a letter outside ASCII in it. */
static const char QUOTED[] = "say \"caf\303\251\" at C:\\";

/** A pointer, a pointer that may be none and an array in one tuple. */
struct anti_tuple_ptr_int_optr_int_a2_int parts(int64_t * /* non-null */ p, int64_t *q);
/** A function that takes a function and calls it. */
int64_t apply(int64_t (*f)(int64_t, void *), void *f_context, int64_t x);
/** A function that takes a function of no parameter. */
void run(void (*f)(void *), void *f_context);
/** The whole of a word. */
uint32_t whole(Word w);

#ifdef __cplusplus
}
#endif

#endif
