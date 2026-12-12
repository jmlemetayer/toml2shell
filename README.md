# toml2shell

`toml2sh` prints the values of a [TOML](https://toml.io) file as shell
variable assignments, so that shell scripts can read TOML settings files:

```sh
SETTINGS=$(toml2sh /etc/myapp/settings.toml CONF) || exit 1
eval "${SETTINGS}"
echo "${CONF_SERVER_HOST}:${CONF_SERVER_PORT}"
```

It is meant for small systems: a plain C program with no dependency beyond the
C library, a few tens of kilobytes once stripped, whose output any POSIX shell
reads (dash, busybox sh, bash...). This makes it usable from an initramfs.

The output is safe to eval:

- every value is quoted, so that the shell expands nothing in it;
- every name starts with the given prefix;
- every case the shell cannot represent is an error, never a silent or
  partial output.

## Usage

```
toml2sh [OPTION...] FILE PREFIX

  -e, --export   Add 'export ' in front of every line.
      --version  Print version string and exit.
  -h, --help     Print this help message and exit.
```

Every variable name is PREFIX, `_`, then the key path: `CONF` gives
`CONF_SERVER_HOST`, and so does `CONF_`. PREFIX:

- holds letters, digits and `_`;
- does not start with a digit.

The prefix keeps the file from setting the variables the shell and the script
rely on, like `PATH`, `IFS` or `HOME`.

Always check the status of `toml2sh` before the `eval`, as in the first
example. Written as `eval "$(toml2sh FILE PREFIX)"`, a failure goes unnoticed:
`eval` returns the status of the code it runs, not the status of `toml2sh`.

### Variable names

`toml2sh` prints one line per value:

- the variable name is the key path, in upper case, joined with `_`;
- arrays are indexed from 0, with one index per level of nesting;
- each array also gives its number of elements in a `_COUNT` variable;
- arrays of tables work the same way.

```toml
title = "Example"

[server]
host = "example.com"
port = 8080
aliases = ["www", "web"]

[[user]]
name = "alice"
groups = [["admin", "dev"], []]

[[user]]
name = "bob"
```

`toml2sh FILE CONF` gives:

```sh
CONF_TITLE='Example'
CONF_SERVER_HOST='example.com'
CONF_SERVER_PORT='8080'
CONF_SERVER_ALIASES_COUNT='2'
CONF_SERVER_ALIASES_0='www'
CONF_SERVER_ALIASES_1='web'
CONF_USER_COUNT='2'
CONF_USER_0_NAME='alice'
CONF_USER_0_GROUPS_COUNT='2'
CONF_USER_0_GROUPS_0_COUNT='2'
CONF_USER_0_GROUPS_0_0='admin'
CONF_USER_0_GROUPS_0_1='dev'
CONF_USER_0_GROUPS_1_COUNT='0'
CONF_USER_1_NAME='bob'
```

A script walks an array with its count:

```sh
I=0
while [ "${I}" -lt "${CONF_USER_COUNT}" ]; do
	eval "NAME=\${CONF_USER_${I}_NAME}"
	echo "user ${I}: ${NAME}"
	I=$((I + 1))
done
```

Special cases:

- in a key, every character outside A-Z, 0-9 and `_` becomes `_`, after the
  change to upper case: `bare-key` gives `CONF_BARE_KEY`, `"caf\u00e9"` gives
  `CONF_CAF_`;
- a name never holds two `_` in a row: `a--b` gives `CONF_A_B`, and `_x` gives
  `CONF_X`;
- tables with no value, like `[server]` alone, print nothing.

### Values

| TOML                 | Output                                      |
| -------------------- | ------------------------------------------- |
| string               | the string                                  |
| integer              | decimal: `0xff` gives `255`                 |
| float                | shortest TOML form: `3.14`, `72.0`, `1e+20`, `inf`, `nan` |
| boolean              | `true` or `false`                           |
| offset date-time     | RFC 3339, with its offset: `1979-05-27T07:32:00-08:00`, `Z` for UTC |
| local date-time      | `1979-05-27T07:32:00`                       |
| local date           | `1979-05-27`                                |
| local time           | `07:32:00.5`                                |

Values are always in single quotes, so the shell expands nothing in them:

- `$`, backticks and backslashes stay as they are;
- newlines need no escaping;
- a single quote inside a value is written `'"'"'`, as Python `shlex.quote()`
  does;
- an empty value is written `''`.

### Errors

`toml2sh` prints nothing on stdout when it fails. It reports every problem on
stderr, with the file name and the line, and exits with status 1. It fails
when:

- the command line is wrong: the help is then printed on stderr;
- PREFIX is not valid;
- the file cannot be read or parsed;
- a value holds a NUL character (TOML allows `\u0000`, a shell variable cannot
  hold it);
- two keys give the same name, e.g. `a-b` and `a_b` both give `CONF_A_B`, and
  `ports_count` clashes with the count of a `ports` array.

## Build

The project uses autotools. From a git clone:

```sh
autoreconf -fi
./configure
make
make install
```

From a release archive, start at `./configure`. Set `CFLAGS=-Os` and strip the
binary for the smallest size.

The TOML parser is [tomlc17](https://github.com/cktan/tomlc17), by CK Tan, under
the MIT license. Its two files are copied in `third-party/tomlc17`, so the
build needs nothing else.

## Tests

`make check` runs `tests/run.sh`, a POSIX sh test suite. Each test runs
`toml2sh` on a file of `tests/data` and compares its stdout or stderr with the
matching `.out` or `.err` file. The output of every successful test must also
be accepted by `eval` in sh, and the values with quotes, `$`, backticks,
backslashes and newlines are read back through `eval`.

`make distcheck` runs the same tests on a build from the release archive, as
the CI does.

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
tomlc17 is also released under the MIT License, see
[third-party/tomlc17/LICENSE](third-party/tomlc17/LICENSE).
