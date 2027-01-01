# How to use it

It compresses and decompresses gzip ([RFC 1952](https://www.rfc-editor.org/rfc/rfc1952)), zlib
([RFC 1950](https://www.rfc-editor.org/rfc/rfc1950)) and deflate ([RFC 1951](https://www.rfc-editor.org/rfc/rfc1951)), at 12 levels, all at once
or in pieces, with one thread or with several, and it can write to memory that is there already.

All the API is in [`lib.blood`](../lib.blood). The other folders are not part of it, and may change in any version.

## Install

Each version is a tag of this repository, and its [release](https://github.com/arch-fan/bzip/releases) says what is new in it:

```sh
blood pkg add github:arch-fan/bzip@vX.Y.Z --name=bzip
```

Before the first one, or to have what comes after the last one, take the branch `main`, with `--branch=main`, or name a commit:

```sh
blood pkg add github:arch-fan/bzip --rev=COMMIT --name=bzip
```

## All at once

```blood
// gzip at level 6, the default. To open it, how many bytes can come out at the most.
let packed = bzip.compress(data)
let same = bzip.decompress(packed, 1 << 30)?

// Another level and another format, to a new vector or at the end of one.
let options = bzip.EncodeOptions { level: 9, format: .Zlib }
let small = bzip.compress_with_options(data, options)
let size = bzip.compress_into(data, mut out, options)
```

Compressing cannot fail. A level over 12 does not compile, and a number that is only known when the program runs has to be
checked first:

```blood
let .Some(level) = bzip.Level.check(config.level) else { fail BadConfig { why: "levels go from 0 to 12" } }
let page = bzip.compress_with_options(data, bzip.EncodeOptions { level })
```

Decompressing fails with a `bzip.Error`: `BadHeader`, `Corrupt`, `Truncated`, `ChecksumMismatch` or `OutputTooLarge`. A few
bytes can become a thousand times as many, so give a stranger's file the least room that makes sense. If there are several
gzip files one after another, `decompress` opens all of them.

With many inputs, above all if they are small, keep a `Compressor` and a `Decompressor`: they use their memory again.

```blood
let packer = bzip.Compressor.new()
let opener = bzip.Decompressor.new()
for page in pages {
    let packed: Vec<u8> = []
    let _ = packer.compress_into(page, mut packed, bzip.EncodeOptions { level: 4 })
    let back: Vec<u8> = []
    let _ = opener.decompress_into(packed, .Gzip, page.len(), mut back)?
}
```

The other way round, a program that compresses one small input and ends spends most of the time waiting for the system to give it memory. With
`saves_memory`, an input of up to 40 KB at levels 2 to 4 needs half of it. At level 4 most of them come out within 1 % of the same size, and a
few up to 8 % larger. At levels 2 and 3 they are smaller as a rule:

```blood
let size = bzip.compress_into(page, mut out, bzip.EncodeOptions { level: 4, saves_memory: true })
```

In a program that goes on it is also faster for what is compressed only now and then, up to some 12 KB. With a `Compressor` that is kept it is
slower. In an `Encoder`, and with several threads, it changes nothing.

`compress_to_slice` and `decompress_to_slice` write to memory that is there already. In as many bytes as `compress_bound`
says, everything fits; with fewer, it returns `None` if it doesn't.

```blood
let room: Vec<u8> = Vec.filled(bzip.compress_bound(data.len(), .Gzip), 0)
let packer = bzip.Compressor.new()
let .Some(size) = packer.compress_to_slice(data, bzip.EncodeOptions.standard(), mut room) else { return }
let opener = bzip.Decompressor.new()
let (written, taken) = opener.decompress_to_slice(room[..size], .Gzip, mut out)?
```

## In pieces

`Encoder` and `Decoder` take the data in pieces and append what is ready to `out`, which can be emptied between calls. The
memory that they need does not depend on how long the stream is. After a `flush`, all the data so far can be decompressed.
`finish` ends the stream and takes the encoder with it, so nothing can come after the end.
`restart` ends it too, and starts another one with the same memory: with many small streams, that takes much less than a new encoder for each one.
A decoder has it as well.

```blood
let e = bzip.Encoder.new(bzip.EncodeOptions { level: 4 })
let out: Vec<u8> = []
e.push("hello, ", mut out)
e.flush(mut out)
e.push("world", mut out)
e.finish(mut out)

let d = bzip.Decoder.new(.Gzip, 1 << 30)
let text: Vec<u8> = []
for chunk in chunks { let _ = d.push(chunk, mut text)? }
d.finish()?
```

If you know about how long the stream will be, say so in `size_hint`: short ones need less memory then.

## With several threads

There are two ways, and one more to decompress, and what comes out is the same with all of them. They share out the input among the threads
that `main` provides, in pieces of a megabyte to compress: the output is up to 1 % larger than with one thread, and any program opens it. To
decompress, it does not matter who wrote the input, or whether it is in one piece or in many: each thread looks for a place in the middle of
it where a block starts, and goes on from there. Only blocks with the fixed codes of deflate can't be found: where there are no others, which
hardly any program writes in a large file, one thread decompresses it all, and more of them save little.

**All at once**, `compress_parallel` and `decompress_parallel` take the whole input and return the whole output. They are for what is in memory
already, or has to be there whole.

```blood
pub fn main() -> u8 {
    provide { std.tasks.PoolTasks } {
        let packed = bzip.compress_parallel(std.bytes.of_str("a large input"), bzip.EncodeOptions { level: 9 })
        let same = bzip.decompress_parallel(packed, .Gzip, 1 << 30) catch { _ => return 1 }
        if same.is_empty() { 1 } else { 0 }
    }
}
```

**In pieces**, `with_parallel_encoder` and `with_parallel_decoder` lend an encoder and a decoder of several threads, which work while
the program reads and writes. They are for files and connections: the first bytes come out before the last ones are read, and the memory does
not depend on how long the stream is. At level 0, the encoder does it all in the thread that calls it: to share it out takes longer.

```blood
bzip.with_parallel_encoder(bzip.EncodeOptions { level: 9 }) { mut e =>
    let out: Vec<u8> = []
    while read_more(source, mut chunk)? {
        e.push(chunk, mut out)
        write_all(target, mut out)? // It leaves nothing in `out`.
    }
    e.finish(mut out)
    write_all(target, mut out)?
}

bzip.with_parallel_decoder(.Gzip, 1 << 40) { mut d =>
    let out: Vec<u8> = []
    while read_more(source, mut chunk)? {
        let at: u64 = 0
        while at < chunk.len() {
            at += d.push(chunk[at..], mut out)?
            write_all(target, mut out)?
        }
    }
    loop {
        let has_more = d.finish(mut out)?
        write_all(target, mut out)?
        if !has_more { break }
    }
}
```

**Only the output in pieces**, `decompress_parallel_to` takes the whole input, and gives what comes out of it as it comes. It is for a file on
disk: mapped to memory, each thread reads what it decompresses, and nobody waits for one that reads for all.

```blood
let file = std.sys.Fs.mmap_ro_os(std.path.OsPath.from_str("large.gz"))?
bzip.decompress_parallel_to(file.view_of(), .Gzip, 1 << 40) { bytes => write(target, bytes)? }?
file.close()?
```

The decoder does not take all of a chunk if there is no room for what comes out of it: `push` returns how many bytes it has taken, and the
rest is given again. So a few bytes that become a thousand times as many do not fill the memory, and 5 MB at most come out of each call.
`decompress_parallel_to` gives no more than that at a time either.

| | All at once | In pieces, or only the output |
| --- | --- | --- |
| Memory to compress | The input and the output, and what each thread takes | From 3 to 10 MB for each thread up to level 10, and up to 25 at levels 11 and 12 |
| Memory to decompress | The input and the output, and from 10 to 25 MB for each thread. The output twice, if it is over 16 times the input and the input does not say so | From 10 to 30 MB for each thread, and 5 MB while there is only one. The input besides, where it is all there |
| If the input is wrong | It fails, after up to twice the time | What comes before that is out already, as with `Decoder`: the same bytes and the same error |
| With small inputs | One thread does it all, if the input has less than 2 MB and the output less than 32 | One thread does it all until there are 2 MB to decompress, or 4 if the threads are fewer than four, or a megabyte to compress. A stream that could not be compressed is all for one where it comes in pieces: it takes less than sharing it out |

In pieces, one thread reads for all the others, and with many of them that is what limits: with an input that takes almost as much as what
comes out of it, a file that is mapped to memory takes less with `decompress_parallel_to`, and to compress at the fastest levels, all at once.

All of them take the capability `.Scheduler`: the program has it in its `caps`, and gives it to the library with `--caps=Scheduler` in
`blood pkg add`.

## Levels

| Level | How it works | Good for |
| --- | --- | --- |
| 0 | Doesn't compress. | What is compressed already |
| `copies: false` | At any level but 0, looks for nothing that comes up again, and only gives fewer bits to the bytes that come up more. | Samples of a picture or of a sound, and when nothing else is fast enough |
| 1–4 | Take the last place with the same bytes. From 3 on, they choose among the copies of some places in a row. | Data that is made and sent once |
| 5–10 | Plan the cheapest way through the input, with more and more copies to choose from. | The usual: 6 is the default |
| 11–12 | Look for the cheapest way again and again, each time with what the last one says that things take. | Files that are compressed once and sent many times |

How much each one leaves, how fast and with how much memory is in [benchmarks.md](benchmarks.md#its-levels).
