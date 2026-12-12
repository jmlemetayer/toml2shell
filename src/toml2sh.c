/* SPDX-License-Identifier: MIT */

#include <errno.h>
#include <getopt.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "convert.h"
#include "error.h"
#include "shvars.h"
#include "toml2sh.h"
#include "tomlc17.h"

static void print_help(FILE *stream)
{
	fputs("Print the values of a TOML file as shell variable assignments.\n"
	      "\n"
	      "Usage:\n"
	      "  " PROGRAM_NAME " [OPTION...] FILE PREFIX\n"
	      "\n"
	      "  -e, --export   Add 'export ' in front of every line.\n"
	      "      --version  Print version string and exit.\n"
	      "  -h, --help     Print this help message and exit.\n"
	      "\n"
	      "Variable names are PREFIX, '_', then the key path:\n"
	      "CONF gives CONF_SERVER_HOST.\n"
	      "\n"
	      "A shell script reads FILE with:\n"
	      "  SETTINGS=$(" PROGRAM_NAME " FILE PREFIX) || exit 1\n"
	      "  eval \"${SETTINGS}\"\n",
	      stream);
}

/* tomlc17 reports a parse error as "(line N) message". */
static void print_parse_error(const char *file, char *message)
{
	size_t len = strlen(message);
	int lineno = 0;
	int offset = 0;

	while (len > 0 && message[len - 1] == '\n')
		message[--len] = '\0';

	if (sscanf(message, "(line %d) %n", &lineno, &offset) < 1 || !offset)
		lineno = 0;

	error_at(file, lineno, "%s", message + (lineno ? offset : 0));
}

static int parse_file(const char *file, toml_result_t *result)
{
	toml_option_t option = toml_default_option();
	FILE *stream = fopen(file, "r");

	if (!stream) {
		error_at(file, 0, "%s", strerror(errno));
		return -1;
	}

	option.check_utf8 = true;
	toml_set_option(option);

	*result = toml_parse_file_named(stream, file);
	fclose(stream);

	if (!result->ok) {
		print_parse_error(file, result->errmsg);
		toml_free(*result);
		return -1;
	}

	return 0;
}

int main(int argc, char **argv)
{
	struct shvars list = {0};
	const char *prefix;
	toml_result_t result;
	bool export = false;
	int status = EXIT_FAILURE;
	const char *file;
	int opt, opti;

	const struct option opts[] = {
	    {"export", no_argument, NULL, 'e'},
	    {"version", no_argument, NULL, 0},
	    {"help", no_argument, NULL, 'h'},
	    {NULL, 0, NULL, 0},
	};

	while ((opt = getopt_long(argc, argv, "eh", opts, &opti)) != -1) {
		switch (opt) {
		case 0:
			if (strcmp("version", opts[opti].name) == 0) {
				puts(PROGRAM_NAME " " PACKAGE_VERSION);
				return EXIT_SUCCESS;
			}
			break;

		case 'e':
			export = true;
			break;

		case 'h':
			print_help(stdout);
			return EXIT_SUCCESS;

		default:
			print_help(stderr);
			return EXIT_FAILURE;
		}
	}

	if (argc - optind != 2) {
		print_help(stderr);
		return EXIT_FAILURE;
	}

	file = argv[optind];
	prefix = argv[optind + 1];

	if (!shvars_is_valid_prefix(prefix)) {
		error_at(NULL, 0, "invalid prefix '%s'", prefix);
		return EXIT_FAILURE;
	}

	if (parse_file(file, &result) < 0)
		return EXIT_FAILURE;

	if (convert_table(result.toptab, &list) < 0)
		goto out;

	if (shvars_check(&list, prefix, file) < 0)
		goto out;

	shvars_print(&list, prefix, export);

	if (fflush(stdout) == EOF || ferror(stdout)) {
		error_at(NULL, 0, "write error: %s", strerror(errno));
		goto out;
	}

	status = EXIT_SUCCESS;

out:
	shvars_free(&list);
	toml_free(result);
	return status;
}
