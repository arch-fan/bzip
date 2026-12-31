// The other libraries, for the suite to call them from Blood: zlib, libdeflate, ISA-L and Zopfli. Each function has a number that says which
// one of them, and with what options.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <igzip_lib.h>
#include <libdeflate.h>
#include <zlib.h>
#include <zopfli.h>

enum { GZIP, ZLIB, DEFLATE };
enum { REFUSED = -1, TOO_LARGE = -2 };

static int window_bits(uint32_t format, int bits) { return format == GZIP ? bits + 16 : format == ZLIB ? bits : -bits; }

// zlib with everything that can be asked of it. The input goes in pieces of `piece` bytes, with a flush after each one.
static int64_t with_zlib(int level, int strategy, int bits, int memory, int flush, size_t piece, uint32_t format, const uint8_t *in, size_t size,
                         uint8_t *out, size_t room) {
  z_stream z = {0};
  if (deflateInit2(&z, level, Z_DEFLATED, window_bits(format, bits), memory, strategy) != Z_OK) return REFUSED;
  gz_header header = {.text = 1, .time = 1234567, .os = 3, .extra = (Bytef *)"BC\2\0ab", .extra_len = 6, .name = (Bytef *)"a name",
                      .comment = (Bytef *)"and a comment", .hcrc = 1};
  if (format == GZIP && memory == 9) deflateSetHeader(&z, &header);
  z.next_out = out;
  z.avail_out = (uInt)room;
  size_t at = 0;
  int status;
  do {
    size_t n = size - at < piece ? size - at : piece;
    z.next_in = (Bytef *)in + at;
    z.avail_in = (uInt)n;
    at += n;
    status = deflate(&z, at == size ? Z_FINISH : flush);
  } while (at < size && status == Z_OK);
  int64_t written = status == Z_STREAM_END ? (int64_t)z.total_out : REFUSED;
  deflateEnd(&z);
  return written;
}

static int64_t with_libdeflate(int level, uint32_t format, const uint8_t *in, size_t size, uint8_t *out, size_t room) {
  struct libdeflate_compressor *c = libdeflate_alloc_compressor(level);
  size_t written = format == GZIP   ? libdeflate_gzip_compress(c, in, size, out, room)
                   : format == ZLIB ? libdeflate_zlib_compress(c, in, size, out, room)
                                    : libdeflate_deflate_compress(c, in, size, out, room);
  libdeflate_free_compressor(c);
  return written ? (int64_t)written : REFUSED;
}

static int64_t with_isal(int level, int flush, size_t piece, uint32_t format, const uint8_t *in, size_t size, uint8_t *out, size_t room) {
  static const uint32_t rooms[] = {ISAL_DEF_LVL0_DEFAULT, ISAL_DEF_LVL1_DEFAULT, ISAL_DEF_LVL2_DEFAULT, ISAL_DEF_LVL3_DEFAULT};
  struct isal_zstream *z = malloc(sizeof *z);
  uint8_t *own = malloc(rooms[level] + 1);
  isal_deflate_init(z);
  z->level = (uint32_t)level;
  z->level_buf = own;
  z->level_buf_size = rooms[level];
  z->gzip_flag = format == GZIP ? IGZIP_GZIP : format == ZLIB ? IGZIP_ZLIB : IGZIP_DEFLATE;
  z->flush = (uint16_t)flush;
  z->next_out = out;
  z->avail_out = (uint32_t)room;
  size_t at = 0;
  int status;
  do {
    size_t n = size - at < piece ? size - at : piece;
    z->next_in = (uint8_t *)in + at;
    z->avail_in = (uint32_t)n;
    at += n;
    z->end_of_stream = at == size;
    status = isal_deflate(z);
  } while (at < size && status == COMP_OK);
  int64_t written = status == COMP_OK && z->internal_state.state == ZSTATE_END ? (int64_t)z->total_out : REFUSED;
  free(own);
  free(z);
  return written;
}

static int64_t with_zopfli(uint32_t format, const uint8_t *in, size_t size, uint8_t *out, size_t room) {
  ZopfliOptions options;
  ZopfliInitOptions(&options);
  options.numiterations = 5;
  unsigned char *made = NULL;
  size_t written = 0;
  ZopfliCompress(&options, format == GZIP ? ZOPFLI_FORMAT_GZIP : format == ZLIB ? ZOPFLI_FORMAT_ZLIB : ZOPFLI_FORMAT_DEFLATE, in, size, &made, &written);
  if (written <= room) memcpy(out, made, written);
  free(made);
  return written <= room ? (int64_t)written : REFUSED;
}

struct way {
  char library;
  int level, strategy, bits, memory, flush;
  size_t piece;
};
#define WHOLE SIZE_MAX
#define L(n) {.library = 'l', .level = n}
#define I(n, how, size) {.library = 'i', .level = n, .flush = how, .piece = size}
static const struct way ways[] = {
    {'z', 0, 0, 15, 8, 0, WHOLE}, {'z', 1, 0, 15, 8, 0, WHOLE}, {'z', 2, 0, 15, 8, 0, WHOLE}, {'z', 3, 0, 15, 8, 0, WHOLE},
    {'z', 4, 0, 15, 8, 0, WHOLE}, {'z', 5, 0, 15, 8, 0, WHOLE}, {'z', 6, 0, 15, 8, 0, WHOLE}, {'z', 7, 0, 15, 8, 0, WHOLE},
    {'z', 8, 0, 15, 8, 0, WHOLE}, {'z', 9, 0, 15, 8, 0, WHOLE},
    // How the copies are chosen, and which codes there are.
    {'z', 6, Z_FILTERED, 15, 8, 0, WHOLE}, {'z', 6, Z_HUFFMAN_ONLY, 15, 8, 0, WHOLE}, {'z', 6, Z_RLE, 15, 8, 0, WHOLE},
    {'z', 6, Z_FIXED, 15, 8, 0, WHOLE}, {'z', 1, Z_FIXED, 15, 9, 0, WHOLE},
    // Smaller windows, and the smallest and the largest blocks.
    {'z', 6, 0, 9, 8, 0, WHOLE}, {'z', 6, 0, 10, 8, 0, WHOLE}, {'z', 6, 0, 12, 8, 0, WHOLE}, {'z', 6, 0, 14, 8, 0, WHOLE},
    {'z', 6, 0, 15, 1, 0, WHOLE}, {'z', 6, 0, 15, 9, 0, WHOLE},
    // With flushes, that leave empty blocks, and blocks that end anywhere.
    {'z', 6, 0, 15, 8, Z_PARTIAL_FLUSH, 1000}, {'z', 6, 0, 15, 8, Z_SYNC_FLUSH, 1000}, {'z', 6, 0, 15, 8, Z_FULL_FLUSH, 3000},
    {'z', 6, 0, 15, 8, Z_BLOCK, 500}, {'z', 0, 0, 15, 8, Z_SYNC_FLUSH, 100},
    L(0), L(1), L(2), L(3), L(4), L(5), L(6), L(7), L(8), L(9), L(10), L(11), L(12),
    I(0, NO_FLUSH, WHOLE), I(1, NO_FLUSH, WHOLE), I(2, NO_FLUSH, WHOLE), I(3, NO_FLUSH, WHOLE), I(1, SYNC_FLUSH, 1000), I(3, FULL_FLUSH, 3000),
    // It takes the longest, so only small ones.
    {.library = 'p', .piece = 20000},
};

uint64_t others_ways(void) { return sizeof ways / sizeof *ways; }

// Compresses in that way. Returns how many bytes that is, or less than zero if it does not do it.
int64_t others_compress(uint64_t which, uint32_t format, const uint8_t *in, size_t size, uint8_t *out, size_t room) {
  const struct way *w = &ways[which];
  switch (w->library) {
    case 'z': return with_zlib(w->level, w->strategy, w->bits, w->memory, w->flush, w->piece, format, in, size, out, room);
    case 'l': return with_libdeflate(w->level, format, in, size, out, room);
    case 'i': return with_isal(w->level, w->flush, w->piece, format, in, size, out, room);
    default: return size > w->piece ? REFUSED : with_zopfli(format, in, size, out, room);
  }
}

static int64_t open_zlib(uint32_t format, const uint8_t *in, size_t size, uint8_t *out, size_t room, size_t *used, int is_part) {
  z_stream z = {.next_in = (Bytef *)in, .avail_in = (uInt)size, .next_out = out, .avail_out = (uInt)room};
  uint8_t more;
  if (inflateInit2(&z, window_bits(format, 15)) != Z_OK) return REFUSED;
  int status = inflate(&z, Z_SYNC_FLUSH);
  int64_t written = (int64_t)z.total_out;
  if (status == Z_OK && z.avail_out == 0) {
    // All the room is taken: is there anything else?
    z.next_out = &more;
    z.avail_out = 1;
    status = inflate(&z, Z_SYNC_FLUSH);
    if (z.avail_out == 0) written = TOO_LARGE;
  }
  *used = z.total_in;
  if (status != Z_STREAM_END && !(is_part && (status == Z_OK || status == Z_BUF_ERROR)) && written != TOO_LARGE) written = REFUSED;
  inflateEnd(&z);
  return written;
}

static int64_t open_libdeflate(uint32_t format, const uint8_t *in, size_t size, uint8_t *out, size_t room, size_t *used) {
  struct libdeflate_decompressor *d = libdeflate_alloc_decompressor();
  size_t written = 0;
  enum libdeflate_result result = format == GZIP   ? libdeflate_gzip_decompress_ex(d, in, size, out, room, used, &written)
                                  : format == ZLIB ? libdeflate_zlib_decompress_ex(d, in, size, out, room, used, &written)
                                                   : libdeflate_deflate_decompress_ex(d, in, size, out, room, used, &written);
  libdeflate_free_decompressor(d);
  return result == LIBDEFLATE_SUCCESS ? (int64_t)written : result == LIBDEFLATE_INSUFFICIENT_SPACE ? TOO_LARGE : REFUSED;
}

static int64_t open_isal(uint32_t format, const uint8_t *in, size_t size, uint8_t *out, size_t room, size_t *used) {
  struct inflate_state *s = malloc(sizeof *s);
  isal_inflate_init(s);
  s->crc_flag = format == GZIP ? ISAL_GZIP : format == ZLIB ? ISAL_ZLIB : ISAL_DEFLATE;
  s->next_in = (uint8_t *)in;
  s->avail_in = (uint32_t)size;
  s->next_out = out;
  s->avail_out = (uint32_t)room;
  int status = isal_inflate(s);
  // It keeps some of what it reads in a number of 64 bits.
  *used = size - s->avail_in - (format == DEFLATE ? (size_t)s->read_in_length / 8 : 0);
  int64_t written = status == ISAL_DECOMP_OK && s->block_state == ISAL_BLOCK_FINISH ? (int64_t)s->total_out : REFUSED;
  free(s);
  return written;
}

// Opens it with zlib (0), libdeflate (1) or ISA-L (2). If it is gzip, all the files that there are one after another, with zeros after the last one.
// Returns how many bytes come out, -1 if it is refused, or -2 if they do not fit.
int64_t others_decompress(uint32_t which, uint32_t format, const uint8_t *in, size_t size, uint8_t *out, size_t room) {
  size_t at = 0, made = 0;
  for (;;) {
    size_t used = 0;
    int64_t n = which == 0   ? open_zlib(format, in + at, size - at, out + made, room - made, &used, 0)
                : which == 1 ? open_libdeflate(format, in + at, size - at, out + made, room - made, &used)
                             : open_isal(format, in + at, size - at, out + made, room - made, &used);
    if (n < 0) return n;
    made += (size_t)n;
    at += used;
    if (format != GZIP) return (int64_t)made;
    while (at < size && in[at] == 0) at++;
    if (at >= size) return (int64_t)made;
  }
}

// What zlib gets from a stream that stops there, maybe before its end.
int64_t others_decompress_part(uint32_t format, const uint8_t *in, size_t size, uint8_t *out, size_t room) {
  size_t used;
  return open_zlib(format, in, size, out, room, &used, 1);
}
