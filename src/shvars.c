/* SPDX-License-Identifier: MIT */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "error.h"
#include "shvars.h"

#define INITIAL_CAPACITY 16
#define SEPARATOR	 "_"

static char *copy_bytes(const char *bytes, size_t len)
{
	char *copy = malloc(len + 1);

	if (!copy)
		return NULL;

	memcpy(copy, bytes, len);
	copy[len] = '\0';
	return copy;
}

static int grow(struct shvars *list)
{
	size_t capacity =
	    list->capacity ? list->capacity * 2 : INITIAL_CAPACITY;
	struct shvar *vars = realloc(list->vars, capacity * sizeof(*vars));

	if (!vars)
		return -1;

	list->vars = vars;
	list->capacity = capacity;
	return 0;
}

int shvars_add(struct shvars *list, const char *name, const char *value,
	       size_t value_len, int lineno)
{
	struct shvar *var;

	if (list->count == list->capacity && grow(list) < 0)
		goto out_of_memory;

	var = &list->vars[list->count];
	var->name = copy_bytes(name, strlen(name));
	var->value = copy_bytes(value, value_len);
	var->value_len = value_len;
	var->lineno = lineno;

	if (!var->name || !var->value) {
		free(var->name);
		free(var->value);
		goto out_of_memory;
	}

	list->count++;
	return 0;

out_of_memory:
	error_at(NULL, 0, "out of memory");
	return -1;
}

static bool is_name_start(char c)
{
	return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

static bool is_name_char(char c)
{
	return is_name_start(c) || (c >= '0' && c <= '9');
}

static bool is_name_tail(const char *chars)
{
	for (; *chars; chars++)
		if (!is_name_char(*chars))
			return false;

	return true;
}

bool shvars_is_valid_prefix(const char *prefix)
{
	return (*prefix == '\0' || is_name_start(*prefix)) &&
	       is_name_tail(prefix);
}

/* No "_" after a prefix that already ends with one. */
static const char *separator(const char *prefix)
{
	size_t len = strlen(prefix);

	return len > 0 && prefix[len - 1] == '_' ? "" : SEPARATOR;
}

/* Order by name, then by position in the file, so a clash names the later. */
static int compare_vars(const void *a, const void *b)
{
	const struct shvar *var_a = *(const struct shvar *const *)a;
	const struct shvar *var_b = *(const struct shvar *const *)b;
	int order = strcmp(var_a->name, var_b->name);

	if (order)
		return order;
	if (var_a->lineno != var_b->lineno)
		return var_a->lineno < var_b->lineno ? -1 : 1;
	return var_a < var_b ? -1 : var_a > var_b;
}

static int check_duplicates(const struct shvars *list, const char *prefix,
			    const char *file)
{
	const struct shvar **sorted;
	int status = 0;

	if (list->count < 2)
		return 0;

	sorted = malloc(list->count * sizeof(*sorted));
	if (!sorted) {
		error_at(NULL, 0, "out of memory");
		return -1;
	}

	for (size_t i = 0; i < list->count; i++)
		sorted[i] = &list->vars[i];

	qsort(sorted, list->count, sizeof(*sorted), compare_vars);

	for (size_t i = 1; i < list->count; i++) {
		if (strcmp(sorted[i - 1]->name, sorted[i]->name))
			continue;

		error_at(file, sorted[i]->lineno,
			 "%s%s%s is already set by line %d", prefix,
			 separator(prefix), sorted[i]->name,
			 sorted[i - 1]->lineno);
		status = -1;
	}

	free(sorted);
	return status;
}

int shvars_check(const struct shvars *list, const char *prefix,
		 const char *file)
{
	int status = 0;

	for (size_t i = 0; i < list->count; i++) {
		const struct shvar *var = &list->vars[i];

		if (memchr(var->value, '\0', var->value_len)) {
			error_at(file, var->lineno,
				 "the value of %s%s%s holds a NUL character",
				 prefix, separator(prefix), var->name);
			status = -1;
		}
	}

	if (check_duplicates(list, prefix, file) < 0)
		status = -1;

	return status;
}

static void print_quoted(const char *value)
{
	putchar('\'');

	for (; *value; value++) {
		if (*value == '\'')
			fputs("'\"'\"'", stdout);
		else
			putchar(*value);
	}

	putchar('\'');
}

void shvars_print(const struct shvars *list, const char *prefix, bool export)
{
	for (size_t i = 0; i < list->count; i++) {
		if (export)
			fputs("export ", stdout);

		fputs(prefix, stdout);
		fputs(separator(prefix), stdout);
		fputs(list->vars[i].name, stdout);
		putchar('=');
		print_quoted(list->vars[i].value);
		putchar('\n');
	}
}

void shvars_free(struct shvars *list)
{
	for (size_t i = 0; i < list->count; i++) {
		free(list->vars[i].name);
		free(list->vars[i].value);
	}

	free(list->vars);
	*list = (struct shvars){0};
}
