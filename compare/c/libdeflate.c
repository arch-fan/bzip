#include <libdeflate.h>

#include "rival.h"

static struct libdeflate_compressor *c;
static struct libdeflate_decompressor *d;

void start(int level) {
  if (level < 0) d = libdeflate_alloc_decompressor();
  else c = libdeflate_alloc_compressor(level);
  if (!c && !d) exit(2);
}

size_t pack(const uint8_t *in, size_t size, uint8_t *out, size_t room) { return libdeflate_gzip_compress(c, in, size, out, room); }

size_t unpack(const uint8_t *in, size_t size, uint8_t *out, size_t room) {
  size_t n;
  return libdeflate_gzip_decompress(d, in, size, out, room, &n) == LIBDEFLATE_SUCCESS ? n : 0;
}
