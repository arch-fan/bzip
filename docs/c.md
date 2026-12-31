# Use from C

The same code is also a library for C, for Linux on x86-64: `lib/libblood_bzip.a`, `lib/libblood_bzip.so` and
`include/libdeflate.h`. `mise run capi` builds them in `target/capi`, and each
[release](https://github.com/arch-fan/bzip/releases) has them in `libblood_bzip-X.Y.Z-linux-x86_64.tar.gz`. GitHub Actions
builds that one, and signs from which commit:

```sh
gh attestation verify libblood_bzip-X.Y.Z-linux-x86_64.tar.gz --repo arch-fan/bzip
```

The functions are those of [libdeflate](https://github.com/ebiggers/libdeflate) 1.27, with the same names and types, so a program
that uses that one can change to this one without changes in its code, but for what is missing here:

```c
#include <libdeflate.h>
#include <stdlib.h>

void *pack(const void *text, size_t text_size, size_t *size)
{
	struct libdeflate_compressor *c = libdeflate_alloc_compressor(6);
	if (!c) return NULL;
	size_t room = libdeflate_gzip_compress_bound(c, text_size);
	void *out = malloc(room);
	*size = out ? libdeflate_gzip_compress(c, text, text_size, out, room) : 0;
	libdeflate_free_compressor(c);
	return out;
}
```

```sh
cc app.c -Iinclude lib/libblood_bzip.a -lm -lpthread -ldl
cc app.c -Iinclude -Llib -lblood_bzip
```

What is not as in libdeflate:

- There is no `libdeflate_set_memory_allocator`, and the functions that take options return `NULL` if those have functions to get
  memory with. Blood can't use them, and a program that gives them may count on them to free it all.
- The levels have the same numbers, from 0 to 12, but not the same output.
- If two threads use a compressor or a decompressor at once, which libdeflate does not allow either, the second one gets an error.
- The input and the output can't overlap.
- What this library has and libdeflate does not, as streams and several threads, is only for Blood.

It needs a processor with AVX2 (x86-64-v3): `BLOOD_CPU=generic mise run capi` builds it for any. The `.so` needs glibc 2.28 or
later, and exports only those functions. `mise run capi-test` tests both with programs in C, and libdeflate itself with the same
ones. Nobody has tried it on ARM or macOS.
