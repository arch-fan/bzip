# bzip

**gzip, zlib and deflate in pure [Blood](https://github.com/anomalyco/blood), to compress and to decompress.** It is what HTTP, PNG, Git and `.tar.gz`
files have inside. It is not bzip2: it does not read or write `.bz2` files.

<!-- tools/readme-tables: charts, from here -->

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/compress-dark.svg">
  <img alt="Speed of every library to leave no more of the Silesia corpus than gzip does by default: bzip at level 5, 274 MB/s; Blood's std at level 6, 198 MB/s, 1.39×; libdeflate at level 5, 135 MB/s, 2.02×; zlib-ng at level 8, 37.8 MB/s, 7.26×; zlib-rs at level 9, 37.2 MB/s, 7.38×; zlib at level 6, 34.2 MB/s, 8.02×; klauspost at level 9, 21.7 MB/s, 12.6×; Go at level 9, 19.0 MB/s, 14.4×; ECT at level 2, 8.1 MB/s, 33.7×; Zopfli at level 5, 0.328 MB/s, 836×." src="docs/compress-light.svg">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/decompress-dark.svg">
  <img alt="Speed of every library to decompress the Silesia corpus: bzip, 1646 MB/s; Blood's std, 1616 MB/s, 1.02×; libdeflate, 1169 MB/s, 1.41×; ISA-L, 950 MB/s, 1.73×; zlib-rs, 783 MB/s, 2.10×; zlib-ng, 754 MB/s, 2.18×; klauspost, 615 MB/s, 2.68×; zlib, 426 MB/s, 3.87×; Go, 246 MB/s, 6.69×." src="docs/decompress-light.svg">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/threads-dark.svg">
  <img alt="Speed of the programs that work with all the threads, with the Silesia corpus. To compress: bzip at level 6, 1053 MB/s; pgzip at level 6, 663 MB/s, 1.59×; pigz at level 6, 203 MB/s, 5.19×. To decompress: bzip, file, 3008 MB/s; bzip, stream, 2285 MB/s; rapidgzip, 1880 MB/s, 1.60×; pgzip, 640 MB/s, 3.57×; pigz, 194 MB/s, 11.8×." src="docs/threads-light.svg">
</picture>

**With one thread, it wins 584 of 588 comparisons**, draws 1 and loses 3, to libdeflate and zlib-ng. **With all the threads, it wins all of its 24 comparisons.** [Where it does not win](#where-it-does-not-win) has each one of those.

The charts are of the [Silesia corpus](https://sun.aei.polsl.pl/~sdeor/index.php?page=silesia). Measured on an Intel Core Ultra 5 125U, on 2026-12-31.
[Every figure](docs/benchmarks.md), with other files and on a slow core too, and [how it is measured](docs/measuring.md).

<!-- to here -->

## Install

```sh
blood pkg add github:arch-fan/bzip --branch=main --name=bzip
```

`package.lock` keeps the commit that it finds. Each version is a tag, with its [release](https://github.com/arch-fan/bzip/releases):
`github:arch-fan/bzip@vX.Y.Z` takes that one.

There is no FFI in it, and it needs no capability. To use several threads, add `--caps=Scheduler`. It is also a [library for C](docs/c.md), with the
functions of libdeflate.

`blood check` alone looks at all of the library, and without that capability it refuses what is there for several threads, though a program that
doesn't use it builds and runs. `blood check app`, with the namespace of yours, looks only at what is yours and what it uses.

## Use

```blood
// gzip at level 6. To open it, how many bytes can come out at the most.
let packed = bzip.compress(data)
let same = bzip.decompress(packed, 1 << 30)?

// Another level, from 0 to 12, and another format.
let small = bzip.compress_with_options(data, bzip.EncodeOptions { level: 9, format: .Zlib })
```

**In pieces**, with memory that does not depend on how long the stream is:

```blood
let e = bzip.Encoder.new(bzip.EncodeOptions { level: 4 })
let out: Vec<u8> = []
for chunk in chunks { e.push(chunk, mut out) }
e.finish(mut out)

let d = bzip.Decoder.new(.Gzip, 1 << 30)
let text: Vec<u8> = []
let _ = d.push(out, mut text)?
d.finish()?
```

**With several threads**, both ways, whoever wrote the input:

```blood
// In `main`, which is where the threads are given.
provide { std.tasks.PoolTasks } {
    let packed = bzip.compress_parallel(data, bzip.EncodeOptions { level: 9 })
    let same = bzip.decompress_parallel(packed, .Gzip, 1 << 30)?
}
```

[How to use it](docs/api.md) has the rest: errors, buffers that are used again, `flush`, streams with several threads, and how much memory each way
takes. What it writes is opened by zlib, libdeflate and ISA-L, and it opens what they write, in [thousands of cases](docs/conformance.md).

## Levels

<!-- tools/readme-tables: levels, from here -->

How much of the Silesia corpus is left, and at how many MB/s:

| Level | % left | MB/s | Good for |
| --- | ---: | ---: | --- |
| 0 | 100.0 | 9698 | What is compressed already: it only wraps it |
| `copies: false` | 61.0 | 1052 | Samples of a picture or of a sound |
| 1 | 38.2 | 755 | Data that is made and sent once |
| 4 | 33.6 | 438 | The same, a bit smaller |
| 6 | 31.5 | 226 | The usual: it is the default |
| 9 | 30.9 | 135 | Files that are sent many times |
| 12 | 30.4 | 6.7 | The smallest, whatever it takes |

<!-- to here -->

[How each one works](docs/api.md#levels).

## Where it does not win

<!-- tools/readme-tables: losses, from here -->

| Where | Who is faster | What it would take |
| --- | --- | --- |
| Level 0, small files | libdeflate, 1.38× on a fast core and 1.05× on a slow core | **Blood**: the `crc32` of `std` takes 8 bytes in each cycle. With carry-less products of 256 bits, it would take 16 ([blood#13994](https://github.com/anomalyco/blood/issues/13994)). |
| Level 0, large files | zlib-ng, 1.14× on a slow core | **Here**: most of it is the copy: in vectors it takes 11 % less than `memcpy` on a fast core, but 4 % more on a slow one, and what else there is is not known. About a quarter is the CRC-32, which would go in the same pass with carry-less products of vectors ([blood#3444](https://github.com/anomalyco/blood/issues/3444)). |

What it draws, with less than 2 % of difference, is in [every figure](docs/benchmarks.md#where-it-does-not-win).

<!-- to here -->

The tables only have gzip. These were [measured apart](docs/measuring.md#what-is-not-in-the-tables):

| Where | Who is faster | What it would take |
| --- | --- | --- |
| Level 0 in zlib, small files | libdeflate, 1.27× on a fast core and 1.03× on a slow core | **Blood**: an Adler-32 with `vpdpbusd`, which `u8x32.usdot` does not use on this processor ([blood#3819](https://github.com/anomalyco/blood/issues/3819)). |
| To open small files that are only stored | libdeflate, 1.43× on a fast core and 1.06× on a slow core; ISA-L, 1.19× on a fast core | **Blood**: the same CRC-32, with carry-less products of 256 bits ([blood#13994](https://github.com/anomalyco/blood/issues/13994)). |
| To open small files that are only stored | Blood's std, 1.04× on a fast core and on a slow core | **Here**: the CRC-32 is the same one, so it is something else that each file takes. It has not been measured what. |
| Level 0 in deflate, small files | libdeflate, 1.14× on a fast core and on a slow core | **Here**: calls and checks take some 10 ns for each file, and those of libdeflate about 3.5. |
| Level 0 in deflate, large files | libdeflate, 1.09×, and zlib, zlib-ng and zlib-rs, 1.05×, on a slow core | **Here**: the copy goes in vectors, which take 11 % less than `memcpy` on a fast core and some 4 % more on a slow one. In 24 more turns there, libdeflate was 1.04× faster, and with `memcpy` it was a draw with all of them. |

## What is missing

- It has only been tried on Linux with x86-64. It needs AVX2, or `BLOOD_CPU=generic`, which is slower.
- A large file with nothing but the fixed codes of deflate, which hardly any program writes, is decompressed by one thread.
- From C there are no streams and no threads.

[How to work on it](docs/develop.md) says how to build it, test it and measure it.

## License

[MIT](LICENSE). Some of the code follows that of others, and their notices are here too:

- [LICENSE.libdeflate](LICENSE.libdeflate), of Eric Biggers and Google: how the lengths of the codes are made, how the decoding
  tables are filled, and the binary trees of level 12.
- [LICENSE.rapidgzip](LICENSE.rapidgzip), of Maximilian Knespel: how several threads decompress one input, each one from a block
  that it finds, with marks where it does not know what comes before.
- [LICENSE.std](LICENSE.std), of Blood's standard library: how a token is, how the decoder looks up a whole copy at once, and
  parts of the search of the fast levels.
- [LICENSE.zstd](LICENSE.zstd), of Meta: part of what the search of inputs that repeat themselves takes from Blood's standard
  library comes from Zstandard.

None of them has anything to do with this library, nor answers for it.
