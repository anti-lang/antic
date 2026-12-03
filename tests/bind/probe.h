/* What the ABI probes of tests/bind print in C. The probe of a binding
   prints for every struct and union its size, its alignment and the bytes
   of an object cleared and given one field. probe_<name>.anti prints the
   same from the binding, and tests/runners/run_anti_bind.cmake compares the
   two outputs byte for byte. */

#ifndef TESTS_BIND_PROBE_H
#define TESTS_BIND_PROBE_H

#include <stdio.h>
#include <string.h>

static void dump(const char *name, const void *value, size_t size)
{
    const unsigned char *p = value;
    size_t i;

    printf("%s", name);
    for (i = 0; i < size; i++) {
        printf(" %02x", p[i]);
    }
    printf("\n");
}

/* The size and the alignment of the type T, which the binding names
   name. */
#define RECORD(name, T)                                                       \
    printf(name " size %d align %d\n", (int)sizeof(T), (int)_Alignof(T))

/* The bytes of a cleared T whose field at path holds value. A bitfield has
   no offsetof, so the probe writes the field and reads the bytes, by T316
   of docs/audit/tests-findings.md. The object has none of the qualifiers of
   T, so a field of a const type is written as well. */
#define FIELD(name, T, path, value)                                           \
    do {                                                                      \
        __typeof_unqual__(T) v;                                               \
        memset(&v, 0, sizeof v);                                              \
        v path = value;                                                       \
        dump(name, &v, sizeof v);                                             \
    } while (0)

#endif
