// PROGRAM LEVEL ROUNDS MILLISECONDS FILE...
//
// Compresses each file as gzip at that level, or decompresses them all if it is -1, one after another, on one thread and from memory to memory.
// It does it again ROUNDS times, and more until so many milliseconds go by. It prints how many bytes come out, how many nanoseconds the
// fastest round takes, and how many KiB of memory it needs more than those of the files. With OUT in the environment, it writes there what
// comes out of the last file.
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "rival.h"

struct file {
  uint8_t *bytes;
  size_t size, room;
};

static void fail(const char *why, const char *what) {
  fprintf(stderr, "%s: %s\n", what, why);
  exit(1);
}

static struct file load(const char *path, int is_packed) {
  FILE *f = fopen(path, "rb");
  if (!f || fseek(f, 0, SEEK_END)) fail("cannot open it", path);
  struct file r = {.size = (size_t)ftell(f)};
  rewind(f);
  r.bytes = malloc(r.size + 1);
  if (fread(r.bytes, 1, r.size, f) != r.size || r.size < 4) fail("cannot read it", path);
  fclose(f);
  // At the end of a gzip file is how much comes out.
  uint32_t size;
  memcpy(&size, r.bytes + r.size - 4, 4);
  r.room = is_packed ? size : r.size + r.size / 8 + 1024;
  return r;
}

static uint64_t now(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (uint64_t)t.tv_sec * 1000000000 + (uint64_t)t.tv_nsec;
}

// A line of /proc/self/status, in KiB.
static long memory(const char *name) {
  char line[256];
  long size = 0;
  FILE *f = fopen("/proc/self/status", "r");
  while (f && fgets(line, sizeof line, f))
    if (!strncmp(line, name, strlen(name))) size = atol(line + strlen(name));
  if (f) fclose(f);
  return size;
}

int main(int argc, char **argv) {
  if (argc < 5) fail("LEVEL ROUNDS MILLISECONDS FILE...", argv[0]);
  int level = atoi(argv[1]), rounds = atoi(argv[2]), count = argc - 4;
  uint64_t enough = (uint64_t)atoll(argv[3]) * 1000000, spent = 0, best = UINT64_MAX;
  struct file *files = malloc(sizeof *files * (size_t)count);
  size_t room = 0, bytes = 0, last = 0;
  for (int i = 0; i < count; i++) {
    files[i] = load(argv[4 + i], level < 0);
    if (files[i].room > room) room = files[i].room;
  }
  uint8_t *out = malloc(room);
  memset(out, 1, room);
  long before = memory("VmRSS:");
  start(level);
  for (int r = 0; r < rounds || spent < enough; r++) {
    bytes = 0;
    uint64_t t = now();
    for (int i = 0; i < count; i++) {
      size_t n = level < 0 ? unpack(files[i].bytes, files[i].size, out, files[i].room) : pack(files[i].bytes, files[i].size, out, files[i].room);
      if (n == 0 || (level < 0 && n != files[i].room)) fail("it fails", argv[4 + i]);
      bytes += n;
      last = n;
    }
    t = now() - t;
    spent += t;
    if (t < best) best = t;
  }
  const char *to = getenv("OUT");
  if (to) {
    FILE *f = fopen(to, "wb");
    if (!f || fwrite(out, 1, last, f) != last || fclose(f)) fail("cannot write it", to);
  }
  printf("%zu %llu %ld\n", bytes, (unsigned long long)best, memory("VmHWM:") - before);
}
