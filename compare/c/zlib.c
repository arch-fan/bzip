// zlib, zlib-rs, which has its functions, and zlib-ng, which has them with other names.
#ifdef NG
#include <zlib-ng.h>
#define F(name) zng_##name
typedef zng_stream stream;
#else
#include <zlib.h>
#define F(name) name
typedef z_stream stream;
#endif

#include "rival.h"

static stream s;

// gzip, with a window of 32 KiB and the most memory that it can have.
void start(int level) {
  int status = level < 0 ? F(inflateInit2)(&s, 31) : F(deflateInit2)(&s, level, Z_DEFLATED, 31, 9, Z_DEFAULT_STRATEGY);
  if (status != Z_OK) exit(2);
}

static void point(const uint8_t *in, size_t size, uint8_t *out, size_t room) {
  s.next_in = (void *)in;
  s.avail_in = (unsigned)size;
  s.next_out = out;
  s.avail_out = (unsigned)room;
}

size_t pack(const uint8_t *in, size_t size, uint8_t *out, size_t room) {
  F(deflateReset)(&s);
  point(in, size, out, room);
  return F(deflate)(&s, Z_FINISH) == Z_STREAM_END ? s.total_out : 0;
}

size_t unpack(const uint8_t *in, size_t size, uint8_t *out, size_t room) {
  F(inflateReset)(&s);
  point(in, size, out, room);
  return F(inflate)(&s, Z_FINISH) == Z_STREAM_END ? s.total_out : 0;
}
