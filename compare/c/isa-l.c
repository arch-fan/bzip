#include <igzip_lib.h>

#include "rival.h"

static struct isal_zstream z;
static struct inflate_state s;

void start(int level) {
  static const uint32_t rooms[] = {ISAL_DEF_LVL0_DEFAULT, ISAL_DEF_LVL1_DEFAULT, ISAL_DEF_LVL2_DEFAULT, ISAL_DEF_LVL3_DEFAULT};
  if (level < 0) return;
  if (level > 3) exit(2);
  z.level = (uint32_t)level;
  z.level_buf_size = rooms[level];
  z.level_buf = malloc(rooms[level] + 1);
}

size_t pack(const uint8_t *in, size_t size, uint8_t *out, size_t room) {
  uint32_t level = z.level, own = z.level_buf_size;
  uint8_t *memory = z.level_buf;
  isal_deflate_stateless_init(&z);
  z.level = level;
  z.level_buf = memory;
  z.level_buf_size = own;
  z.gzip_flag = IGZIP_GZIP;
  z.flush = NO_FLUSH;
  z.end_of_stream = 1;
  z.next_in = (uint8_t *)in;
  z.avail_in = (uint32_t)size;
  z.next_out = out;
  z.avail_out = (uint32_t)room;
  return isal_deflate_stateless(&z) == COMP_OK && z.avail_in == 0 ? z.total_out : 0;
}

size_t unpack(const uint8_t *in, size_t size, uint8_t *out, size_t room) {
  isal_inflate_init(&s);
  s.crc_flag = ISAL_GZIP;
  s.next_in = (uint8_t *)in;
  s.avail_in = (uint32_t)size;
  s.next_out = out;
  s.avail_out = (uint32_t)room;
  return isal_inflate_stateless(&s) == ISAL_DECOMP_OK ? s.total_out : 0;
}
