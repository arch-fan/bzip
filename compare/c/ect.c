// The deflate of ECT, that its program uses for gzip. It does not have the 18 bytes that go around it, nor their checksum, so its time
// is without that. It does not decompress.
#include <string.h>

#include <deflate.h>
#include <zopfli.h>

#include "rival.h"

static ZopfliOptions options;

void start(int level) {
  if (level < 0) exit(2);
  ZopfliInitOptions(&options, (unsigned)level, 0, 0);
}

size_t pack(const uint8_t *in, size_t size, uint8_t *out, size_t room) {
  unsigned char *made = NULL, bit = 0;
  size_t n = 0;
  ZopfliDeflate(&options, 1, in, size, &bit, &made, &n);
  if (n <= room) memcpy(out, made, n);
  free(made);
  return n <= room ? n + 18 : 0;
}

size_t unpack(const uint8_t *in, size_t size, uint8_t *out, size_t room) {
  (void)in, (void)size, (void)out, (void)room;
  return 0;
}
