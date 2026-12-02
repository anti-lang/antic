#ifndef ANTIC_LOWER_H
#define ANTIC_LOWER_H

/* The entry of lowering, a checked module into a module of the IR, and its
   options. */

#include <stdbool.h>
#include <stddef.h>

#include "ast.h"
#include "ir.h"

enum lower_option {
    LOWER_NO_REFLECT = 1u << 0,     /* --no-reflect: no field list */
    LOWER_DEV = 1u << 1             /* --dev: every dispatch checks its table */
};

/* Translate a module that passed semantic analysis into IR. The ir field
   of a local or parameter symbol names the temporary of its value, or of
   its slot address when the address is taken. For a function it holds the
   IR function index. Semantic analysis rejects every module that lowering
   cannot translate, so lowering reports nothing. */
void lower_module(struct module *module, const char *module_name,
                  struct ir_module *out, unsigned options);

#endif
