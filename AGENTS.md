# Working on bzip

`bzip` is gzip, zlib and deflate in pure Blood, to compress and to decompress. It is not the format of bzip2. The package is the
root of this repository.

## Commands

- `mise run check`: types, lints and tests. Run it before every commit.
- `mise run test`: only the tests. `mise run lint`: only the lints.
- `mise run conformance`: this library against zlib, libdeflate, ISA-L and Zopfli, with real files, made-up ones and broken ones
  (`docs/conformance.md`). Run it after any change to `deflate/`, `inflate/`, `frame/`, `parallel/` or `pieces/`.
- `mise run compare`: size, time and memory against other libraries, all of them built here (`tools/compare-build`).
  `mise run compare fast small` tries only one kind of core (`fast`, `slow`, or `threads` for all of them at once) and one set of
  files. What it finds goes in `target/compare`, in place of what was there with that name.
- `mise run readme-tables`: measures all of it, in some hours, and writes the tables of the README, `docs/benchmarks.md` and the
  charts of `docs/`. Run it only when you are asked. With `--kept` it writes them again with what `target/compare` has.
- `tools/compare-apart`: measures what takes the longest, which is Zopfli and ECT 6 to 9 with the large files, in about an hour. `compare` takes
  those rows from it while neither those programs nor those files change. Run it only if they do.
- All of them reserve a core while they measure (`tools/reserve-core`), and `sudo` asks for the password: without it, `compare` goes on and
  says so, and `readme-tables` writes nothing. Do not run anything else meanwhile: the heat slows down all the cores.
- `mise run capi`: the library for C, in `target/capi`. `mise run capi-test` builds it and tests it with programs in C. Run it
  after any change to `capi/`, to the library or to `tools/blood-cc`.
- `mise run agents`: installs the official Blood skill in `.claude/skills/blood`. Read it before you touch a `.blood` file.
- `mise run install-check`: installs the last commit from Git in an empty project, and compresses with it.
- `gh workflow run release.yml`: releases the next version of `main`, all of it on GitHub Actions: the tests, the library for C
  (`tools/capi-package`), the tag and the release. `-f bump=patch` makes a version that the commits don't ask for. The tag publishes
  it, and Blood's lock files keep it for good, so run it only when you are asked for a release, and never push a tag by hand. Actions
  also runs the tests, the conformance suite included, on each pull request and on `main`.

## Where things are

- `lib.blood`: all the API. `deflate/` compresses, `inflate/` decompresses, `frame/` writes what goes around, `parallel/` shares an
  input out among threads, to compress and to decompress, and `pieces/` does it while the input comes.
- `capi/`, `conformance/` and `compare/` are packages apart, because they need capabilities or FFI.
- `README.md` is short, for whoever sees this for the first time. The rest is in `docs/`: `api.md`, `c.md`, `develop.md`, `measuring.md`,
  `conformance.md`, and `benchmarks.md`, which `readme-tables` writes.

## Rules

- Use `tools/blood` instead of `blood`, always. It sets Zig as the C compiler. Blood's cache goes in `~/.cache/blood`, because Blood
  refuses one inside a checkout, and the rest in `target/`. Never run two builds of the same checkout at once.
- The library is pure Blood: no FFI, no C and no capabilities, but for the threads that `compress_parallel`,
  `decompress_parallel` and the two `with_parallel_*` are given. `package.blood` can't say so with `caps`, and tells why:
  `mise run install-check` looks that whoever installs it has to give nothing.
- `pub` is only for `lib.blood`. In the other folders, what only one file uses is `priv`, and the rest goes without a mark.
- FFI is only for `capi/`, which turns pointers and sizes into calls to `lib.blood`. Its functions do what those of `libdeflate.h`
  do: `capi/test.c` has to pass with libdeflate too.
- The other libraries are for tests and measures only. `tools/rivals` downloads them, each one at a commit: do not copy their files here.
  What follows the way of one of them says so where it is, and its notice is in `LICENSE.*`.
- What the README says of who is faster comes from the measures (`compare/verdict.blood`), the text of the images included. Do not write
  it by hand, do not edit what is between the marks, and do not leave out where this library loses.
  Under the marks of "Where it does not win" goes, by hand, what `compare` does not measure and was measured in another way.
- Blood reads every folder here except those that start with a dot, `target/` included, and refuses symbolic links. If a tool downloads
  `.blood` files, exclude their folder from the batches in `package.blood`.
- The lints always end without a finding: no errors, no warnings and no advice, whoever left them there. `tools/lint` fails with any.
  Fix the code: do not turn a rule off, or leave a file out, unless you are told to.
- No dead code either, nor what only the tests use. `tools/lint` looks for it everywhere but in `capi/` and `lib.blood`: what uses them is
  not here.
- Names follow the Blood Lexicon (`tools/blood guide naming`): `options`, not `opts`. `blood-lint.json` makes the lints check it.
- Conventional commits, which Actions checks. `feat` makes a minor version, and `fix` and `perf` a patch (`cog.toml`).
