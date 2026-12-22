/* The writes, the reads and the exit of anti.io through the C streams. */

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include "grow.h"
#include "std.h"

/* DESIGN: anti.io writes through the C streams, so its output and the
   output of printf in one program keep their order. src/rt/start.c puts both
   streams into binary mode on Windows, so no byte is translated. */
void anti_rt_write(int32_t stream, const unsigned char *bytes, size_t count)
{
    fwrite(bytes, 1, count, stream == 1 ? stdout : stderr);
}

/* The bytes of a read that grows, with room for a NUL after them. */
struct input {
    unsigned char *bytes;
    int64_t used;
    int64_t size;
};

/* Make room for more bytes and a NUL, or end the program. */
static void reserve(struct input *in, int64_t more)
{
    unsigned char *grown =
        anti_rt_reserve(in->bytes, &in->size, in->used, more + 1, 128);

    if (grown == NULL) {
        anti_rt_out_of_memory(in->used + more);
    }
    in->bytes = grown;
}

/* DESIGN: a line is read through the C stream a byte at a time, as `getc`
   gives it, since `fgets` hides a NUL among the bytes and the count of a
   short line. The bytes that follow stay in the stream for the next read,
   that of the C code of the program included. */
unsigned char *anti_rt_read_line(int64_t *length)
{
    struct input in = {NULL, 0, 0};
    int c;

    while ((c = ANTI_FAULT(READ, EOF, getc(stdin))) != EOF && c != '\n') {
        reserve(&in, 1);
        in.bytes[in.used++] = (unsigned char)c;
    }
    if (c == EOF && (in.used == 0 || !feof(stdin))) {
        free(in.bytes);
        *length = feof(stdin) ? 0 : -1;
        return NULL;
    }
    /* A line that `\r\n` ends loses both. */
    if (c == '\n' && in.used > 0 && in.bytes[in.used - 1] == '\r') {
        in.used--;
    }
    reserve(&in, 0);
    in.bytes[in.used] = 0;
    *length = in.used;
    return in.bytes;
}

unsigned char *anti_rt_read_all(int64_t *length)
{
    struct input in = {NULL, 0, 0};
    size_t got;

    do {
        reserve(&in, 4096);
        got = ANTI_FAULT(READ, 0, fread(in.bytes + in.used, 1, 4096, stdin));
        in.used += (int64_t)got;
    } while (got == 4096);
    if (!feof(stdin)) {
        free(in.bytes);
        *length = -1;
        return NULL;
    }
    in.bytes[in.used] = 0;
    *length = in.used;
    return in.bytes;
}

void *anti_rt_kept(_Atomic(void *) *slot)
{
    return atomic_load_explicit(slot, memory_order_acquire);
}

void *anti_rt_keep_first(_Atomic(void *) *slot, void *made)
{
    void *kept = NULL;

    return atomic_compare_exchange_strong(slot, &kept, made) ? made : kept;
}

_Noreturn void anti_rt_exit(int32_t status)
{
    fflush(stdout);
    fflush(stderr);
    exit(status);
}
