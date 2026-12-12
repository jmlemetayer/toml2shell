/* SPDX-License-Identifier: MIT */

#ifndef SHVARS_H
#define SHVARS_H

#include <stdbool.h>
#include <stddef.h>

struct shvar {
	char *name;
	char *value;
	size_t value_len;
	int lineno;
};

struct shvars {
	struct shvar *vars;
	size_t count;
	size_t capacity;
};

/* Copy a variable into the list. The value may hold NUL characters. */
int shvars_add(struct shvars *list, const char *name, const char *value,
	       size_t value_len, int lineno);

/* A valid prefix, followed by "_", starts a valid shell name. */
bool shvars_is_valid_prefix(const char *prefix);

/*
 * Check that the shell can represent every variable: a unique name and a
 * value without NUL. Report every problem found on stderr.
 */
int shvars_check(const struct shvars *list, const char *prefix,
		 const char *file);

/* Print every variable as PREFIX_NAME='VALUE'. */
void shvars_print(const struct shvars *list, const char *prefix, bool export);

void shvars_free(struct shvars *list);

#endif /* SHVARS_H */
