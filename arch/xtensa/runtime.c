#include <stddef.h>

/* Call0 firmware does not link the windowed newlib runtime. */
void *memset(void *destination, int value, size_t length)
{
    unsigned char *bytes = destination;
    for (size_t i = 0; i < length; ++i) {
        bytes[i] = (unsigned char)value;
    }
    return destination;
}

void *memcpy(void *destination, const void *source, size_t length)
{
    unsigned char *output = destination;
    const unsigned char *input = source;
    for (size_t i = 0; i < length; ++i) {
        output[i] = input[i];
    }
    return destination;
}
