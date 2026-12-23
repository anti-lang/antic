/* A scanner of JSON text, at the level of tokens and positions, which
   src/rt/json.c holds, and the two writers of a JSON string into a text
   builder. The scanner knows no descriptor and builds no tree.
   Object.deserialize reads into objects on top of it. anti bind builds a
   tree of the output of clang with it. */

#ifndef ANTI_RT_JSON_H
#define ANTI_RT_JSON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct anti_builder;

/* The scanner: the next byte to read and the end of the text. Every
   function reads only between at and end, and a function that
   fails leaves at somewhere inside that range. A caller that wants to
   look ahead copies the scanner, which is two pointers. */
struct anti_json {
    const unsigned char *at;
    const unsigned char *end;
};

/* How deep anti_rt_json_skip lets objects and arrays nest. */
#define ANTI_JSON_DEPTH 200

/* Move at past white space. */
void anti_rt_json_space(struct anti_json *s);

/* Skip white space and take c when it comes next. */
bool anti_rt_json_take(struct anti_json *s, unsigned char c);

/* Skip white space and take the bytes of word when they come next. */
bool anti_rt_json_word(struct anti_json *s, const char *word);

/* Skip white space and read a string. The decoded bytes go to out when
   out is not NULL, and length counts them in either case. The read
   refuses a string that needs more than room bytes in out. It refuses an
   unterminated string, a control byte and an unknown escape, and a \u
   escape of a surrogate half. */
bool anti_rt_json_string(struct anti_json *s, unsigned char *out,
                         size_t room, size_t *length);

/* Skip white space and read a string as anti_rt_json_string does, and
   tell whether its decoded bytes are the name_length bytes at name. */
bool anti_rt_json_key(struct anti_json *s, const unsigned char *name,
                      size_t name_length, bool *same);

/* Skip white space and take the bytes that may form a number. They stay
   in the input. The span is not checked against the grammar. */
bool anti_rt_json_number(struct anti_json *s, const unsigned char **start,
                         int64_t *length);

/* Whether the bytes form a JSON number. */
bool anti_rt_json_valid_number(const unsigned char *start, int64_t length);

/* The integer the bytes write, refused unless they are an integer of the
   JSON grammar that an int64_t holds. */
bool anti_rt_json_integer(const unsigned char *start, int64_t length,
                          int64_t *value);

/* The same for an integer from 0 that a uint64_t holds. */
bool anti_rt_json_unsigned(const unsigned char *start, int64_t length,
                           uint64_t *value);

/* Skip one value of any kind, which starts depth levels deep. A value
   that nests deeper than ANTI_JSON_DEPTH is refused, and so is a number
   that anti_rt_json_valid_number refuses. */
bool anti_rt_json_skip(struct anti_json *s, int depth);

/* Whether the text between at and end is one value with nothing but
   white space around it. */
bool anti_rt_json_value(struct anti_json *s);

/* The value of the first member of the JSON object at source whose
   decoded key is the name_length bytes at name, as start and
   value_length into source, without the white space around it. False
   when the text is no single object of the grammar, which a damaged
   member after the one found also makes it, and when no key matches. */
bool anti_rt_json_member(const unsigned char *source, int64_t length,
                         const unsigned char *name, int64_t name_length,
                         int64_t *start, int64_t *value_length);

/* DESIGN: src/rt/object.c defines the two writers beside serialize,
   which writes every string through the first. They append to a text
   builder, and anti links json.c without the builder of the runtime. */

/* Append the len bytes at bytes to b as a JSON string, with the escapes
   that JSON requires. Every other byte goes out as it is, so the text
   keeps the bytes of a str. serialize and json.write_text write every
   string through it. */
void anti_rt_json_write_text(struct anti_builder *b,
                             const unsigned char *bytes, int64_t len);

/* Append to b the bytes of the JSON string that the len bytes at bytes
   hold, with white space allowed around it. The string is read as
   Object.deserialize reads one. Gives 1 when it was read and 0 when the
   text is no JSON string, after the bytes read before the fault. Memory
   that runs out ends the program, as for every append to b. */
int32_t anti_rt_json_unquote(struct anti_builder *b,
                             const unsigned char *bytes, int64_t len);

#endif
