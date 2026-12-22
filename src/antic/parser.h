#ifndef ANTIC_PARSER_H
#define ANTIC_PARSER_H

/* The entry point of the parser, which builds the syntax tree of a
   module from its tokens. */

#include <stdbool.h>

#include "arena.h"
#include "ast.h"
#include "diagnostic.h"
#include "lexer.h"

/* Build the syntax tree of one module from its tokens. Nodes go into the
   memory pool. Every syntax error goes to diags, one per mistake, and
   parsing continues after it. Returns true when no error occurred. The
   module is stored in *out in either case. */
bool parser_parse(const char *source, const struct token_list *tokens,
                  struct arena *arena, struct diagnostics *diags,
                  struct module **out);

/* Whether kind is `=` or one of the compound assignments. */
bool parser_is_assign_op(enum token_kind kind);

#endif
