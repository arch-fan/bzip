/*
 * The functions of libdeflate 1.27 (https://github.com/ebiggers/libdeflate), which bzip has too: a program that works with
 * that library works with this one, with its header or with this one.
 *
 * What it does not have: libdeflate_set_memory_allocator(), and options with functions to get memory with. Blood has its own
 * ones. A program that needs them does not link, or gets NULL.
 */
#ifndef LIBDEFLATE_H
#define LIBDEFLATE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LIBDEFLATE_VERSION_MAJOR 1
#define LIBDEFLATE_VERSION_MINOR 27
#define LIBDEFLATE_VERSION_STRING "1.27"

#ifndef LIBDEFLATEAPI
#define LIBDEFLATEAPI
#endif

struct libdeflate_options {
	/* sizeof(struct libdeflate_options). */
	size_t sizeof_options;
	/* These two have to be NULL. */
	void *(*malloc_func)(size_t);
	void (*free_func)(void *);
};

/* ---- To compress ---- */

/* Only one thread at a time can use one of these, and a function that gets one that another thread is using fails. */
struct libdeflate_compressor;

/* From 0, which does not compress, to 12, which is the slowest one and makes the smallest files. -1 is 6. NULL if there is
 * no such level, or no memory. */
LIBDEFLATEAPI struct libdeflate_compressor *libdeflate_alloc_compressor(int compression_level);
LIBDEFLATEAPI struct libdeflate_compressor *libdeflate_alloc_compressor_ex(int compression_level,
									   const struct libdeflate_options *options);

/* It may be NULL. */
LIBDEFLATEAPI void libdeflate_free_compressor(struct libdeflate_compressor *compressor);

/* Compress `in` to `out`, which can't be the same memory, and return how many bytes that takes, or 0 if it does not fit.
 * They write DEFLATE (RFC 1951), zlib (RFC 1950) and gzip (RFC 1952). */
LIBDEFLATEAPI size_t libdeflate_deflate_compress(struct libdeflate_compressor *compressor, const void *in, size_t in_nbytes,
						 void *out, size_t out_nbytes_avail);
LIBDEFLATEAPI size_t libdeflate_zlib_compress(struct libdeflate_compressor *compressor, const void *in, size_t in_nbytes,
					      void *out, size_t out_nbytes_avail);
LIBDEFLATEAPI size_t libdeflate_gzip_compress(struct libdeflate_compressor *compressor, const void *in, size_t in_nbytes,
					      void *out, size_t out_nbytes_avail);

/* The most that `in_nbytes` bytes or fewer can take once compressed. The compressor may be NULL: all have the same. */
LIBDEFLATEAPI size_t libdeflate_deflate_compress_bound(struct libdeflate_compressor *compressor, size_t in_nbytes);
LIBDEFLATEAPI size_t libdeflate_zlib_compress_bound(struct libdeflate_compressor *compressor, size_t in_nbytes);
LIBDEFLATEAPI size_t libdeflate_gzip_compress_bound(struct libdeflate_compressor *compressor, size_t in_nbytes);

/* ---- To decompress ---- */

/* Only one thread at a time, as above. */
struct libdeflate_decompressor;

LIBDEFLATEAPI struct libdeflate_decompressor *libdeflate_alloc_decompressor(void);
LIBDEFLATEAPI struct libdeflate_decompressor *libdeflate_alloc_decompressor_ex(const struct libdeflate_options *options);

/* It may be NULL. */
LIBDEFLATEAPI void libdeflate_free_decompressor(struct libdeflate_decompressor *decompressor);

enum libdeflate_result {
	LIBDEFLATE_SUCCESS = 0,
	/* What there is in `in` is not that format, or is broken, or is cut. */
	LIBDEFLATE_BAD_DATA = 1,
	/* It has fewer than `out_nbytes_avail` bytes, and `actual_out_nbytes_ret` is NULL. */
	LIBDEFLATE_SHORT_OUTPUT = 2,
	/* It has more than `out_nbytes_avail` bytes. */
	LIBDEFLATE_INSUFFICIENT_SPACE = 3,
};

/* Decompress what there is at the start of `in`: of gzip, only the first member. What comes after it is not an error, and
 * those with _ex say where it starts, in `actual_in_nbytes_ret`. Give NULL as `actual_out_nbytes_ret` if `out_nbytes_avail` is
 * exactly what has to come out. If they fail, there can be anything in `out`. */
LIBDEFLATEAPI enum libdeflate_result libdeflate_deflate_decompress(struct libdeflate_decompressor *decompressor, const void *in,
								   size_t in_nbytes, void *out, size_t out_nbytes_avail,
								   size_t *actual_out_nbytes_ret);
LIBDEFLATEAPI enum libdeflate_result libdeflate_deflate_decompress_ex(struct libdeflate_decompressor *decompressor,
								      const void *in, size_t in_nbytes, void *out,
								      size_t out_nbytes_avail, size_t *actual_in_nbytes_ret,
								      size_t *actual_out_nbytes_ret);
LIBDEFLATEAPI enum libdeflate_result libdeflate_zlib_decompress(struct libdeflate_decompressor *decompressor, const void *in,
								size_t in_nbytes, void *out, size_t out_nbytes_avail,
								size_t *actual_out_nbytes_ret);
LIBDEFLATEAPI enum libdeflate_result libdeflate_zlib_decompress_ex(struct libdeflate_decompressor *decompressor, const void *in,
								   size_t in_nbytes, void *out, size_t out_nbytes_avail,
								   size_t *actual_in_nbytes_ret,
								   size_t *actual_out_nbytes_ret);
LIBDEFLATEAPI enum libdeflate_result libdeflate_gzip_decompress(struct libdeflate_decompressor *decompressor, const void *in,
								size_t in_nbytes, void *out, size_t out_nbytes_avail,
								size_t *actual_out_nbytes_ret);
LIBDEFLATEAPI enum libdeflate_result libdeflate_gzip_decompress_ex(struct libdeflate_decompressor *decompressor, const void *in,
								   size_t in_nbytes, void *out, size_t out_nbytes_avail,
								   size_t *actual_in_nbytes_ret,
								   size_t *actual_out_nbytes_ret);

/* ---- Checksums ---- */

/* Go on from the checksum of what came before. It starts at 1, which is what a NULL `buffer` gives. */
LIBDEFLATEAPI uint32_t libdeflate_adler32(uint32_t adler, const void *buffer, size_t len);
/* The same, but it starts at 0. */
LIBDEFLATEAPI uint32_t libdeflate_crc32(uint32_t crc, const void *buffer, size_t len);

#ifdef __cplusplus
}
#endif

#endif
