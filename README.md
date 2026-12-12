# toml2shell

`toml2sh` prints the values of a TOML file as shell variable assignments, so
that shell scripts can read TOML settings files.

## Build

The project uses autotools:

```sh
autoreconf -fi
./configure
make
make install
```

## Development

Formatting and static analysis run through [prek](https://github.com/j178/prek)
or [pre-commit](https://pre-commit.com): clang-format for C, shfmt and
shellcheck for shell. [pre-commit.ci](https://pre-commit.ci) runs the same
hooks on every pull request.

```sh
prek install
prek run --all-files
```

## License

toml2shell is released under the MIT License, see [LICENSE.md](LICENSE.md).
