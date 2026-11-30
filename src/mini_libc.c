#include <stddef.h>

void *memset(void *destination, int value, size_t length)
{
    unsigned char *cursor = (unsigned char *)destination;

    while (length > 0u) {
        *cursor++ = (unsigned char)value;
        --length;
    }
    return destination;
}
