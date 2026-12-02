/* A shared library that rt_platform_tests loads, with one symbol. */

#include "../binary_stdio.h"

#if defined(_WIN32)
#define EXPORTED __declspec(dllexport)
#else
#define EXPORTED
#endif

extern EXPORTED const int shared_library_value;

const int shared_library_value = 1;
