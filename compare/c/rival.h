// What the program of each library does by itself. The rest is in runner.c.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

// Gets ready to compress at that level, or to decompress if it is less than zero.
void start(int level);
// Both return how many bytes they write in `out`, or 0 if they fail. A compressor and a decompressor are used again for each file.
size_t pack(const uint8_t *in, size_t size, uint8_t *out, size_t room);
size_t unpack(const uint8_t *in, size_t size, uint8_t *out, size_t room);
