/* The registry of the classes of a program, which the link step writes,
   and the function that reads it. */

#ifndef ANTI_RT_REGISTRY_H
#define ANTI_RT_REGISTRY_H

#include <stdint.h>

#include "object.h"
#include "str.h"

/* The flag of a class that the reader cannot make. An inline class field
   that no default fills is one reason: only a literal that names the
   field makes the object, so a zero table never sits in an inline field.
   A `construct` that takes parameters or may fail is the other, since
   the reader cannot call it. The pass over
   the whole program writes it in src/antic/whole_tables.c. */
#define ANTI_CLASS_REQUIRED 1

/* One class the program may build by name. init sets the tables of an
   object of the class, writes its defaults and runs construct, which
   takes no arguments and cannot fail. The module path names the module that declares the
   class. */
struct anti_class {
    const struct anti_descriptor *descriptor;
    void (*init)(void *object);
    const unsigned char *module;
    int64_t module_length;
    int64_t flags;
};

/* DESIGN: the compiler writes the registry into the program as
   `anti_rt_registry` when the program reaches a function declared here.
   A program that reaches none gets no registry and does not link
   registry.c, so the symbol is never missing. */
struct anti_registry {
    int64_t count;
    const struct anti_class *classes;
};

extern const struct anti_registry anti_rt_registry;

/* A new object from the JSON that the default serialize writes, on the heap
   of the C library with every string and every owned object. NULL when the
   text is not such an object of a class of the program, and nothing it made
   is left. The caller ends the object with `delete`, which frees what it
   owns. The text of a `str` field is the caller's to delete. */
void *anti_lang_Object_deserialize(struct anti_text input);

#endif
