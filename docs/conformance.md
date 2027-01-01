# Conformance

`mise run conformance` checks this library against those of others, in both directions, with
real files, with thousands of made-up inputs and with thousands of broken ones.

```sh
mise run conformance                # everything
mise run conformance random broken  # the cases whose group or name has one of these texts
mise run conformance -j 2 -x files  # two processes, and stop after the first failures
```

It prints how many cases pass in each group and exits with 1 if any fails. It downloads the
files (`tools/corpus`) and the libraries (`tools/rivals`) the first time, each one with its
checksum or its commit. None of them is in this repository.

`mise run check` does not run it. That one stays fast and needs no download: it has the tests of
the library, which only use Blood's own `std.compress` to compare.

## How it works

The suite is a package apart, in `conformance/`, because it reads files, starts processes and
calls C. The library keeps `caps: []`. A project that installs it downloads these files with the
rest of the repository, but does not compile them.

It is a program and not `test` blocks, to run in parallel and with a release build. It starts
itself again to run the cases in other processes, six at most. If a case traps, does not end or
needs more than 4 GiB of memory, only that case fails.

### The other libraries

zlib 1.4, libdeflate 1.27, ISA-L 2.32.1 and zopfli 1.0.3, called from `conformance/others.c`.

- **What this library writes** goes through the decoders of zlib, libdeflate and ISA-L, and the
  output must be the input.
- **What they write** goes through this one: each level and strategy of zlib, with several windows
  and with flushes of every kind, each level of libdeflate and of ISA-L, and zopfli.
- **What is broken** must be opened or refused as zlib does. If both open it, with the same output.

For each stream that this library opens there are more checks:

- At once, by several threads, in pieces, in pieces by several threads, with only the output in pieces, and into memory that was there before,
  with the same result.
- With a limit of exactly the size of the output it opens, and with one byte less it says that it
  is too large.

And for each one that it writes:

- It is never over `compress_bound`.
- Into memory that is just enough it writes the same bytes, and with one byte less it says that
  they do not fit.
- After each `flush`, zlib gets all of the input so far.

### The cases

| Group | What it has |
| --- | --- |
| `files` | 181 public files, at every level, without copies and with little memory: those of web pages in packages of npm, and the Canterbury and Calgary corpora. |
| `others` | The same files, compressed in every way of the other libraries. |
| `random` | Random data, levels, formats, with copies or without, with little memory or not, size hints, `push` sizes and flushes from fixed seeds. The data is a mix of words, noise, runs, tables, and copies from around the edge of the window. |
| `broken` | 2,000 streams of every library, each one damaged in 25 ways: bits changed, bytes taken out, added or repeated, an end that is missing, two files that are joined. And 200 of over 2 MB, damaged in 15 ways each, that several threads have to open or refuse as one does: in pieces of any size, after the same bytes. |
| `vectors` | Streams made by hand, at the edge of what is allowed or just over it. Those of zlib's `infcover.c` and others like them. |
| `long-streams` | At every level and without copies: streams much longer than the window, in pieces and by several threads, that must take about the same as at once. Several threads have to write the same in pieces as at once. And one of more than 4 GiB, whose size does not fit in the 32 bits that gzip has for it, with one thread and with several. |
| `memory` | At every level and without copies: the memory of an encoder and of its decoder does not grow with the input, and at some levels, that of those of several threads. Nor does that of several threads that open more than 4 GiB of what is all there. glibc is told to return what is freed to the system, because otherwise it keeps some. |
