/* The `pthread_create` that miniaudio calls in tests/std/audio_no_device.anti
   and in tests/std/audio_wav_of_24_bits.anti.
   It starts no thread and fails, so no device of miniaudio opens, the null
   device among them. DESIGN: it stands in an object of C, since antic refuses
   an `export fn` with the name of a C function that the runtime uses, T1456 of
   docs/audit/tests-findings.md. The call of the program goes to this function
   and not to the one of the system, since the linker takes a definition of an
   object before one of a shared library. */
#include "../binary_stdio.h"
#include <errno.h>
#include <pthread.h>

int refused_threads(void);

/* The last call that was refused and the number of them. */
static struct {
    pthread_t *thread;
    const pthread_attr_t *attributes;
    void *(*start)(void *);
    void *value;
    int count;
} refused;

int pthread_create(pthread_t *thread, const pthread_attr_t *attributes,
                   void *(*start)(void *), void *value)
{
    refused.thread = thread;
    refused.attributes = attributes;
    refused.start = start;
    refused.value = value;
    refused.count++;
    return EAGAIN;
}

int refused_threads(void)
{
    return refused.count;
}
