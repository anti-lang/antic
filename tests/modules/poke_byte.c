/* Copy a library file with one byte replaced and seal the copy again:
   poke_byte <in> <out> <offset> <value>, both numbers in decimal. The
   checksum of the copy is right, so antic reads on to the record that the
   byte damages. */
#include "../../src/antic/alloc.h"
#include "../../src/antic/antl.h"
#include "../../src/antic/platform.h"
#include "../binary_stdio.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    struct text bytes = {0};
    FILE *in;
    FILE *out;
    unsigned long offset;
    int c;
    int status = 0;

    if (argc != 5) {
        fputs("usage: poke_byte <in> <out> <offset> <value>\n", stderr);
        return 2;
    }
    offset = strtoul(argv[3], NULL, 10);
    in = platform_open(argv[1], false);
    if (in == NULL) {
        fprintf(stderr, "poke_byte: cannot read %s\n", argv[1]);
        return 1;
    }
    while ((c = fgetc(in)) != EOF) {
        char byte = (char)c;
        text_append_bytes(&bytes, &byte, 1);
    }
    fclose(in);
    if (offset >= bytes.length || bytes.length < ANTL_PREFIX_SIZE) {
        fprintf(stderr, "poke_byte: %s holds %zu bytes\n", argv[1],
                bytes.length);
        text_free(&bytes);
        return 1;
    }
    bytes.data[offset] = (char)strtoul(argv[4], NULL, 10);
    antl_seal((uint8_t *)bytes.data, bytes.length);
    out = platform_open(argv[2], true);
    if (out == NULL) {
        fprintf(stderr, "poke_byte: cannot write %s\n", argv[2]);
        text_free(&bytes);
        return 1;
    }
    if (fwrite(bytes.data, 1, bytes.length, out) != bytes.length) {
        status = 1;
    }
    if (fclose(out) != 0) {
        status = 1;
    }
    text_free(&bytes);
    return status;
}
