bin_PROGRAMS = toml2sh

toml2sh_SOURCES = \
	src/convert.c \
	src/convert.h \
	src/error.c \
	src/error.h \
	src/shvars.c \
	src/shvars.h \
	src/toml2sh.c \
	src/toml2sh.h \
	third-party/tomlc17/tomlc17.c \
	third-party/tomlc17/tomlc17.h

toml2sh_CPPFLAGS = -I${srcdir}/third-party/tomlc17
toml2sh_CFLAGS = -Wall -Wextra -ffunction-sections -fdata-sections
toml2sh_LDFLAGS = -Wl,--gc-sections

EXTRA_DIST = \
	LICENSE.md \
	README.md \
	third-party/tomlc17/LICENSE \
	third-party/tomlc17/README.md
