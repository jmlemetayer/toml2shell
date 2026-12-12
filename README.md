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

## License

toml2shell is released under the MIT License, see [LICENSE.md](LICENSE.md).
