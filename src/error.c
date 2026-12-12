/* SPDX-License-Identifier: MIT */

#include <stdarg.h>
#include <stdio.h>

#include "error.h"
#include "toml2sh.h"

void error_at(const char *file, int lineno, const char *format, ...)
{
	va_list args;

	fputs(PROGRAM_NAME ": ", stderr);

	if (file && lineno > 0)
		fprintf(stderr, "%s:%d: ", file, lineno);
	else if (file)
		fprintf(stderr, "%s: ", file);

	va_start(args, format);
	vfprintf(stderr, format, args);
	va_end(args);

	fputc('\n', stderr);
}
