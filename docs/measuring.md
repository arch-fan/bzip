# How it is measured

Every comparison is at the same size or less. Each level of another library goes against the fastest level of this one that
leaves no more bytes, and this one wins if it takes less time. When there is no such level, it loses. To decompress, all of
them open the same files, as level 6 of zlib leaves them, which is what `gzip` does by default. Less than 2 % of difference is
a draw: the same program, measured twice, differs by about as much.

The files are of three sets, which [`tools/corpus`](../tools/corpus) downloads:

- **small**: files of web pages, from 1 to 20 KB, of 18 packages of npm. Their SHA-256 says which ones are taken, so nobody
  chooses them.
- **medium**: files of 20 KB to 1 MB of the same packages, and those of over 20 KB of the Canterbury and Calgary corpora.
- **large**: the [Silesia corpus](https://sun.aei.polsl.pl/~sdeor/index.php?page=silesia), 12 files of 5 to 51 MB.

The other libraries are the last versions that there were on 2026-12-31, all of them built for the processor that they run
on and with all their optimizations ([`tools/rivals`](../tools/rivals), [`tools/compare-build`](../tools/compare-build)):
[libdeflate](https://github.com/ebiggers/libdeflate), [ISA-L](https://github.com/intel/isa-l),
[zlib](https://github.com/madler/zlib), [zlib-ng](https://github.com/zlib-ng/zlib-ng),
[zlib-rs](https://github.com/trifectatechfoundation/zlib-rs), [klauspost/compress](https://github.com/klauspost/compress),
Go's `compress/gzip`, [Zopfli](https://github.com/google/zopfli),
[ECT](https://github.com/fhanau/Efficient-Compression-Tool) and Blood's own `std.compress.gzip`.

**With one thread**, each library is in a program that does the same: it reads the files, and then compresses or decompresses
all of them, one after another, from memory to memory. The programs take turns on the same core, which is reserved: nothing
else runs there. The time is the least of five turns of a tenth of a second or more, and what takes over 5 seconds has only
one turn. The memory is what the process needs besides that of the files. A processor with two kinds of core is measured on one
of each, `fast` and `slow`, because who wins is not always the same. ECT writes no gzip checksum, so its time is without that.

Levels 6 to 9 of ECT and both of Zopfli take minutes with the large files, so those rows were measured apart
([`tools/compare-apart`](../tools/compare-apart)): also on reserved cores, but on one of each kind at once and while other programs
ran on the rest of them.

**With several threads**, [pigz](https://github.com/madler/pigz), [pgzip](https://github.com/klauspost/pgzip),
[rapidgzip](https://github.com/mxmlnkn/rapidgzip) and this library are whole programs that read the Silesia corpus from one file and write
to `/dev/null` in pieces, and that is what is compared. To decompress, there are two rows of this library for that, because the others do
not read in the same way, and each one goes against what does the same as it. In pigz and pgzip one thread reads for all, as with
`with_parallel_decoder`. rapidgzip has the whole file from the start, each of its threads reads its own part, and what comes out goes away
in pieces, as with `decompress_parallel_to` and the file mapped to memory. What this library does all at once is measured too, for whoever
has to choose, and nobody is compared with it. The time is that of the clock, from when they start until they end, and no core is reserved.
The memory is the most that the system counts for each program, all of them measured in the same way: for this library, when the file is
mapped, that has what has been read of it too.

Level 0 only stores, so it is in no chart, and its times are in a table apart. That of ISA-L compresses, and goes with the others.

## What is not in the tables

`compare` only writes gzip at once, and only opens what was compressed. The rest was measured apart on 2026-12-31, with the same files and the same
versions of the libraries: one thread, on a reserved core of each kind, in turns, and the least of three rounds. There are level 0 in zlib and in
deflate, to open what is only stored, and level 0 in pieces of 64 KiB, both ways. What this library does not win of all that is in the
[README](../README.md#where-it-does-not-win). It wins the rest, by 1.02× at the least to open what is stored.

## To measure it again

`mise run readme-tables` measures all of it again, in some hours, and writes [benchmarks.md](benchmarks.md), and the charts and the tables of the
[README](../README.md). It needs Linux and root to reserve the cores, so `sudo` asks for the password.
