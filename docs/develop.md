# Develop

You need [mise](https://mise.jdx.dev) and git. mise installs everything else, at the versions in `mise.toml`: Blood, Zig (whose
`zig cc` is the C compiler that Blood needs) and the rest.

```sh
mise trust && mise install
mise run check         # types, lints and tests
mise run test          # only the tests
mise run lint          # only the lints
mise run conformance   # this library against those of others: docs/conformance.md
mise run compare       # size, time and memory against other libraries
mise run readme-tables # the same for the tables and the charts of the README: it takes hours
mise run capi          # the library for C, in target/capi
mise run capi-test     # its tests, with programs in C
mise run install-check # installs the last commit in an empty project
mise run agents        # the Blood skill, for coding agents
```

Run Blood through `tools/blood`, not `blood`: it sets Zig as the C compiler. Blood keeps its cache in `~/.cache/blood`, and
everything else goes in `target/`.

Commits follow [Conventional Commits](https://www.conventionalcommits.org), and the next version comes from them.
`gh workflow run release.yml` releases it on GitHub Actions, which runs the tests, builds the library for C and, if all of that
passes, writes the version in `package.blood`, tags it and makes the release. Blood needs no more than the tag to install it. The
tests also run there on each pull request and on `main`.
