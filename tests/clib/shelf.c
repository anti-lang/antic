/* Deletes one object of the library twice, which the memory checks report. */
#include "../binary_stdio.h"
#include "shelf.h"

int main(void)
{
    delete_twice();
    return 0;
}
