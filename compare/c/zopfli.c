// The level is how many times it tries. It does not decompress.
#include <string.h>

#include <gzip_container.h>

#include "rival.h"

static ZopfliOptions options;

void start(int level) {
  if (level < 0) exit(2);
  ZopfliInitOptions(&options);
  options.numiterations = level;
}

size_t pack(const uint8_t *in, size_t size, uint8_t *out, size_t room) {
  unsigned char *made = NULL;
  size_t n = 0;
  ZopfliGzipCompress(&options, in, size, &made, &n);
  if (n <= room) memcpy(out, made, n);
  free(made);
  return n <= room ? n : 0;
}

size_t unpack(const uint8_t *in, size_t size, uint8_t *out, size_t room) {
  (void)in, (void)size, (void)out, (void)room;
  return 0;
}
