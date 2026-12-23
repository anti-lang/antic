/* The error of the C library that the next SystemError reads, set to a
   code of the test's choice for tests/abi/abi_system_error.anti. */
#include <errno.h>

#include "../binary_stdio.h"

void abi_set_errno(int code);

void abi_set_errno(int code)
{
    errno = code;
}
