#### Library for C
`libblood_bzip-*-linux-x86_64.tar.gz` has the `.a`, the `.so` and `libdeflate.h`, with the functions of libdeflate 1.27. It
needs a processor with AVX2 and, for the `.so`, glibc 2.28 or later. How to use it, and what is not as in libdeflate:
[Use from C](https://github.com/arch-fan/bzip/blob/main/docs/c.md). GitHub Actions built it, and
`gh attestation verify libblood_bzip-*-linux-x86_64.tar.gz --repo arch-fan/bzip` checks it.
