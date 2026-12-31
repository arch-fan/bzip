/* Tests of the library for C, in groups:
 *   test whole FILE...    every level and format, there and back, with zlib as the other side
 *   test limits           rooms that are too small, options, NULL, and what is said of each error
 *   test broken FILE      files with something wrong, at the edge of memory that can't be touched
 *   test threads FILE     compressors that threads share and don't share
 *   test leaks FILE       the memory does not grow
 *   test library LIB      what the shared library exports
 * They pass with libdeflate too, built with -DOTHER, but for what this library does not have. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <libdeflate.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <unistd.h>
#include <zlib.h>

#define CHECK(x)                                                                                                       \
	do {                                                                                                           \
		if (!(x)) {                                                                                            \
			fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);                                        \
			exit(1);                                                                                       \
		}                                                                                                      \
	} while (0)

typedef struct {
	unsigned char *at;
	size_t size;
} Bytes;

typedef size_t (*Compress)(struct libdeflate_compressor *, const void *, size_t, void *, size_t);
typedef size_t (*Bound)(struct libdeflate_compressor *, size_t);
typedef enum libdeflate_result (*Decompress)(struct libdeflate_decompressor *, const void *, size_t, void *, size_t, size_t *);
typedef enum libdeflate_result (*DecompressEx)(struct libdeflate_decompressor *, const void *, size_t, void *, size_t, size_t *,
					       size_t *);

/* Each format, and the windowBits that zlib has for it. */
static const struct {
	Compress compress;
	Bound bound;
	Decompress decompress;
	DecompressEx decompress_ex;
	int bits;
} FORMATS[] = {
	{ libdeflate_deflate_compress, libdeflate_deflate_compress_bound, libdeflate_deflate_decompress,
	  libdeflate_deflate_decompress_ex, -15 },
	{ libdeflate_zlib_compress, libdeflate_zlib_compress_bound, libdeflate_zlib_decompress, libdeflate_zlib_decompress_ex, 15 },
	{ libdeflate_gzip_compress, libdeflate_gzip_compress_bound, libdeflate_gzip_decompress, libdeflate_gzip_decompress_ex, 31 },
};
enum { GZIP = 2, FORMAT_COUNT = 3 };

static void *memory(size_t size)
{
	void *at = malloc(size ? size : 1);
	CHECK(at);
	return at;
}

static Bytes read_file(const char *path)
{
	FILE *f = fopen(path, "rb");
	CHECK(f && fseek(f, 0, SEEK_END) == 0);
	Bytes b = { NULL, ftell(f) };
	b.at = memory(b.size);
	rewind(f);
	CHECK(fread(b.at, 1, b.size, f) == b.size);
	fclose(f);
	return b;
}

/* Memory that ends where a page that can't be touched starts. */
static Bytes at_the_edge(size_t size)
{
	size_t page = sysconf(_SC_PAGESIZE), whole = (size + page - 1) / page * page;
	unsigned char *at = mmap(NULL, whole + page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(at != MAP_FAILED && mprotect(at + whole, page, PROT_NONE) == 0);
	return (Bytes){ at + whole - size, size };
}

static Bytes by_zlib(Bytes raw, int bits)
{
	z_stream z = { 0 };
	CHECK(deflateInit2(&z, 6, Z_DEFLATED, bits, 8, Z_DEFAULT_STRATEGY) == Z_OK);
	Bytes out = { NULL, deflateBound(&z, raw.size) };
	out.at = memory(out.size);
	z.next_in = raw.at, z.avail_in = raw.size, z.next_out = out.at, z.avail_out = out.size;
	CHECK(deflate(&z, Z_FINISH) == Z_STREAM_END);
	out.size = z.total_out;
	deflateEnd(&z);
	return out;
}

static void check_by_zlib(const unsigned char *in, size_t size, int bits, Bytes want)
{
	unsigned char *out = memory(want.size);
	z_stream z = { 0 };
	CHECK(inflateInit2(&z, bits) == Z_OK);
	z.next_in = (unsigned char *)in, z.avail_in = size, z.next_out = out, z.avail_out = want.size;
	CHECK(inflate(&z, Z_FINISH) == Z_STREAM_END);
	CHECK(z.avail_in == 0 && z.total_out == want.size && memcmp(out, want.at, want.size) == 0);
	inflateEnd(&z);
	free(out);
}

static void whole(Bytes raw)
{
	struct libdeflate_decompressor *d = libdeflate_alloc_decompressor();
	unsigned char *back = memory(raw.size);
	CHECK(d);
	for (int level = -1; level <= 12; level++) {
		struct libdeflate_compressor *c = libdeflate_alloc_compressor(level);
		CHECK(c);
		for (int k = 0; k < FORMAT_COUNT; k++) {
			size_t bound = FORMATS[k].bound(c, raw.size);
			CHECK(bound >= raw.size && FORMATS[k].bound(NULL, raw.size) >= bound);
			unsigned char *out = memory(bound + 1);
			out[bound] = 77;
			size_t size = FORMATS[k].compress(c, raw.at, raw.size, out, bound);
			CHECK(size > 0 && size <= bound && out[bound] == 77);
			check_by_zlib(out, size, FORMATS[k].bits, raw);

			size_t taken = 0, written = 0;
			CHECK(FORMATS[k].decompress(d, out, size, back, raw.size, NULL) == LIBDEFLATE_SUCCESS);
			CHECK(memcmp(back, raw.at, raw.size) == 0);
			CHECK(FORMATS[k].decompress_ex(d, out, bound + 1, back, raw.size, &taken, &written) == LIBDEFLATE_SUCCESS);
			CHECK(taken == size && written == raw.size);

			/* It fits in exactly what it takes, and nothing is written after that. */
			out[size] = 78;
			CHECK(FORMATS[k].compress(c, raw.at, raw.size, out, size) == size && out[size] == 78);
			out[size - 1] = 79;
			CHECK(FORMATS[k].compress(c, raw.at, raw.size, out, size - 1) == 0 && out[size - 1] == 79);
			free(out);
		}
		libdeflate_free_compressor(c);
	}
	for (int k = 0; k < FORMAT_COUNT; k++) {
		Bytes theirs = by_zlib(raw, FORMATS[k].bits);
		CHECK(FORMATS[k].decompress(d, theirs.at, theirs.size, back, raw.size, NULL) == LIBDEFLATE_SUCCESS);
		CHECK(memcmp(back, raw.at, raw.size) == 0);
		free(theirs.at);
	}
	CHECK(libdeflate_crc32(0, raw.at, raw.size) == crc32(0, raw.at, raw.size));
	CHECK(libdeflate_adler32(1, raw.at, raw.size) == adler32(1, raw.at, raw.size));
	size_t half = raw.size / 2;
	CHECK(libdeflate_crc32(libdeflate_crc32(0, raw.at, half), raw.at + half, raw.size - half) == crc32(0, raw.at, raw.size));
	CHECK(libdeflate_adler32(libdeflate_adler32(1, raw.at, half), raw.at + half, raw.size - half) == adler32(1, raw.at, raw.size));
	free(back);
	libdeflate_free_decompressor(d);
}

static void *no_malloc(size_t size) { return malloc(size); }

static void limits(void)
{
	CHECK(!libdeflate_alloc_compressor(-2) && !libdeflate_alloc_compressor(13));
	CHECK(!libdeflate_alloc_compressor(1 << 30) && !libdeflate_alloc_compressor(-(1 << 30)));
	struct libdeflate_options options = { .sizeof_options = sizeof(options) };
	struct libdeflate_compressor *c = libdeflate_alloc_compressor_ex(6, &options);
	struct libdeflate_decompressor *d = libdeflate_alloc_decompressor_ex(&options);
	CHECK(c && d);
	options.sizeof_options--;
	CHECK(!libdeflate_alloc_compressor_ex(6, &options) && !libdeflate_alloc_decompressor_ex(&options));
#ifndef OTHER
	options = (struct libdeflate_options){ sizeof(options), no_malloc, NULL };
	CHECK(!libdeflate_alloc_compressor_ex(6, &options) && !libdeflate_alloc_decompressor_ex(&options));
	options = (struct libdeflate_options){ sizeof(options), NULL, free };
	CHECK(!libdeflate_alloc_compressor_ex(6, &options) && !libdeflate_alloc_decompressor_ex(&options));
#else
	(void)no_malloc;
#endif
	libdeflate_free_compressor(NULL);
	libdeflate_free_decompressor(NULL);

	CHECK(libdeflate_crc32(5, NULL, 0) == 0 && libdeflate_adler32(5, NULL, 0) == 1);
	CHECK(libdeflate_crc32(5, "", 0) == 5 && libdeflate_adler32(5, "", 0) == 5);

	const char text[] = "twice, or not twice, or twice, or not twice";
	for (int k = 0; k < FORMAT_COUNT; k++) {
		CHECK(FORMATS[k].bound(NULL, SIZE_MAX) == SIZE_MAX);
		unsigned char out[200], back[200];
		size_t written = 99, taken = 99;
		/* Nothing is an input like any other one. */
		size_t size = FORMATS[k].compress(c, NULL, 0, out, sizeof(out));
		CHECK(size > 0 && FORMATS[k].decompress_ex(d, out, size, NULL, 0, &taken, &written) == LIBDEFLATE_SUCCESS);
		CHECK(written == 0 && taken == size);
		CHECK(FORMATS[k].decompress(d, out, size, NULL, 0, NULL) == LIBDEFLATE_SUCCESS);
		CHECK(FORMATS[k].compress(c, text, sizeof(text), out, 0) == 0);
		CHECK(FORMATS[k].compress(c, text, sizeof(text), NULL, 0) == 0);

		size = FORMATS[k].compress(c, text, sizeof(text), out, sizeof(out));
		CHECK(size > 0 && size < sizeof(text));
		CHECK(FORMATS[k].decompress(d, out, size, back, sizeof(text) + 1, NULL) == LIBDEFLATE_SHORT_OUTPUT);
		CHECK(FORMATS[k].decompress(d, out, size, back, sizeof(text) + 1, &written) == LIBDEFLATE_SUCCESS);
		CHECK(written == sizeof(text));
		CHECK(FORMATS[k].decompress(d, out, size, back, sizeof(text) - 1, &written) == LIBDEFLATE_INSUFFICIENT_SPACE);
		CHECK(FORMATS[k].decompress(d, out, size, NULL, 0, &written) == LIBDEFLATE_INSUFFICIENT_SPACE);
		for (size_t cut = 0; cut < size; cut++)
			CHECK(FORMATS[k].decompress(d, out, cut, back, sizeof(back), &written) == LIBDEFLATE_BAD_DATA);
		CHECK(FORMATS[k].decompress(d, NULL, 0, back, sizeof(back), &written) == LIBDEFLATE_BAD_DATA);
		/* Gzip has one member, and another one that is for the next call. */
		if (k == GZIP) {
			memcpy(out + size, out, size);
			CHECK(FORMATS[k].decompress_ex(d, out, 2 * size, back, sizeof(back), &taken, &written) == LIBDEFLATE_SUCCESS);
			CHECK(taken == size && written == sizeof(text));
		}
	}
	libdeflate_free_compressor(c);
	libdeflate_free_decompressor(d);
}

static unsigned long long state = 88172645463325252ull;
static unsigned long long any(void)
{
	state ^= state << 13, state ^= state >> 7, state ^= state << 17;
	return state;
}

/* Neither what comes in nor what goes out may be touched out of its place. */
static void broken(Bytes raw)
{
	struct libdeflate_decompressor *d = libdeflate_alloc_decompressor();
	CHECK(d);
	if (raw.size > 20000) raw.size = 20000;
	Bytes out = at_the_edge(raw.size + 100);
	for (int level = 0; level <= 12; level += 3) {
		struct libdeflate_compressor *c = libdeflate_alloc_compressor(level);
		CHECK(c);
		for (int k = 0; k < FORMAT_COUNT; k++) {
			Bytes in = at_the_edge(FORMATS[k].bound(c, raw.size));
			size_t size = FORMATS[k].compress(c, raw.at, raw.size, in.at, in.size);
			CHECK(size > 0);
			unsigned char *from = in.at + in.size - size, *good = memory(size);
			memmove(from, in.at, size);
			memcpy(good, from, size);
			for (int i = 0; i < 1500; i++) {
				memcpy(from, good, size);
				for (int n = any() % 4; n >= 0; n--) from[any() % (any() % 2 ? size : size < 80 ? size : 80)] = any();
				size_t room = any() % (raw.size + 100), start = any() % 8 ? 0 : any() % size, written = 0;
				enum libdeflate_result r = FORMATS[k].decompress(d, from + start, size - start, out.at + out.size - room, room, &written);
				CHECK(r <= LIBDEFLATE_INSUFFICIENT_SPACE && (r || written <= room));
				/* With a checksum, only a change that is not one, or in what the header has of more, can go well. */
				if (r == LIBDEFLATE_SUCCESS && k > 0 && start == 0) CHECK(written == raw.size);
			}
			free(good);
		}
		libdeflate_free_compressor(c);
	}
	libdeflate_free_decompressor(d);
}

static Bytes shared_raw;
static struct libdeflate_compressor *shared;

static void *one_thread(void *arg)
{
	(void)arg;
	Bytes raw = shared_raw;
	struct libdeflate_compressor *c = libdeflate_alloc_compressor(4);
	struct libdeflate_decompressor *d = libdeflate_alloc_decompressor();
	CHECK(c && d);
	size_t bound = libdeflate_gzip_compress_bound(c, raw.size);
	unsigned char *out = memory(bound), *back = memory(raw.size);
	for (int i = 0; i < 20; i++) {
		size_t size = libdeflate_gzip_compress(c, raw.at, raw.size, out, bound);
		CHECK(size > 0 && libdeflate_gzip_decompress(d, out, size, back, raw.size, NULL) == LIBDEFLATE_SUCCESS);
		CHECK(memcmp(back, raw.at, raw.size) == 0);
#ifndef OTHER
		/* Libdeflate does not let threads share one. Here, whoever comes second gets nothing. */
		size = libdeflate_gzip_compress(shared, raw.at, raw.size, out, bound);
		if (size > 0) CHECK(libdeflate_gzip_decompress(d, out, size, back, raw.size, NULL) == LIBDEFLATE_SUCCESS);
#endif
	}
	free(out), free(back);
	libdeflate_free_compressor(c);
	libdeflate_free_decompressor(d);
	return NULL;
}

static void threads(Bytes raw)
{
	pthread_t t[6];
	shared_raw = raw;
	CHECK((shared = libdeflate_alloc_compressor(6)));
	for (int i = 0; i < 6; i++) CHECK(pthread_create(&t[i], NULL, one_thread, NULL) == 0);
	for (int i = 0; i < 6; i++) CHECK(pthread_join(t[i], NULL) == 0);
	/* It is as good as new after all that. */
	size_t bound = libdeflate_gzip_compress_bound(shared, raw.size);
	unsigned char *out = memory(bound);
	size_t size = libdeflate_gzip_compress(shared, raw.at, raw.size, out, bound);
	CHECK(size > 0);
	check_by_zlib(out, size, 31, raw);
	free(out);
	libdeflate_free_compressor(shared);
}

static long peak(void)
{
	struct rusage u;
	getrusage(RUSAGE_SELF, &u);
	return u.ru_maxrss;
}

static void leaks(Bytes raw)
{
	if (raw.size > 50000) raw.size = 50000;
	size_t bound = libdeflate_gzip_compress_bound(NULL, raw.size);
	unsigned char *out = memory(bound), *back = memory(raw.size);
	long before = 0;
	for (int i = 0; i < 3000; i++) {
		if (i == 300) before = peak();
		struct libdeflate_compressor *c = libdeflate_alloc_compressor(i % 100 ? i % 11 : 12);
		struct libdeflate_decompressor *d = libdeflate_alloc_decompressor();
		CHECK(c && d);
		size_t size = libdeflate_gzip_compress(c, raw.at, raw.size, out, bound);
		CHECK(size > 0 && libdeflate_gzip_compress(c, raw.at, raw.size, out, size / 2) == 0);
		size = libdeflate_gzip_compress(c, raw.at, raw.size, out, bound);
		CHECK(libdeflate_gzip_decompress(d, out, size, back, raw.size, NULL) == LIBDEFLATE_SUCCESS);
		out[size / 2] ^= 255;
		CHECK(libdeflate_gzip_decompress(d, out, size, back, raw.size, NULL) != LIBDEFLATE_SUCCESS);
		libdeflate_free_compressor(c);
		libdeflate_free_decompressor(d);
	}
	CHECK(peak() < before + 4096);
	free(out), free(back);
}

static void library(const char *path)
{
	static const char *const NAMES[] = {
		"alloc_compressor", "alloc_compressor_ex", "free_compressor", "alloc_decompressor", "alloc_decompressor_ex",
		"free_decompressor", "deflate_compress", "zlib_compress", "gzip_compress", "deflate_compress_bound",
		"zlib_compress_bound", "gzip_compress_bound", "deflate_decompress", "deflate_decompress_ex", "zlib_decompress",
		"zlib_decompress_ex", "gzip_decompress", "gzip_decompress_ex", "crc32", "adler32",
	};
	void *lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	CHECK(lib);
	for (size_t i = 0; i < sizeof(NAMES) / sizeof(*NAMES); i++) {
		char name[64];
		snprintf(name, sizeof(name), "libdeflate_%s", NAMES[i]);
		CHECK(dlsym(lib, name));
	}
	CHECK(!dlsym(lib, "blood_bzip_decompress") && !dlsym(lib, "blood_last_trap_code"));
	/* The threads that used it end after it is closed. */
	CHECK(dlclose(lib) == 0);
}

int main(int argc, char **argv)
{
	const char *group = argc > 1 ? argv[1] : "";
	if (!strcmp(group, "limits")) return limits(), 0;
	CHECK(argc > 2);
	if (!strcmp(group, "library")) return library(argv[2]), 0;
	Bytes raw = read_file(argv[2]);
	if (!strcmp(group, "whole")) whole(raw);
	else if (!strcmp(group, "broken")) broken(raw);
	else if (!strcmp(group, "threads")) threads(raw);
	else if (!strcmp(group, "leaks")) leaks(raw);
	else CHECK(!"a group that there is");
	return 0;
}
