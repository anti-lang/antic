#ifndef ANTIC_LOWER_H
#define ANTIC_LOWER_H

/* The entry of lowering, a checked module into a module of the IR, and the
   shape a type lowers to. */

#include <stdbool.h>
#include <stddef.h>

#include "ast.h"
#include "ir.h"

/* Translate a module that passed semantic analysis into IR. The ir field
   of a local or parameter symbol names the temporary of its value, or of
   its slot address when the address is taken. For a function it holds the
   IR function index. Semantic analysis rejects every module that lowering
   cannot translate, so lowering reports nothing. dev is set for --dev,
   where every dispatch checks its table. */
void lower_module(struct module *module, const char *module_name,
                  struct ir_module *out, bool dev);

/* The scalar type of a value of t. The verifier of library files compares
   types by it and by the next one. */
enum ir_type lower_ir_type_of(const struct type *t);
/* Whether a value of t is an aggregate, which its address stands for. */
bool lower_is_aggregate(const struct type *t);

#endif
