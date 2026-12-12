/* SPDX-License-Identifier: MIT */

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "convert.h"
#include "error.h"

#define NAME_SIZE	     64
#define VALUE_SIZE	     64
#define INDEX_SIZE	     16
#define MAX_DOUBLE_PRECISION 17
#define MINUTES_PER_HOUR     60
#define COUNT_COMPONENT	     "COUNT"

struct converter {
	char *name;
	size_t len;
	size_t capacity;
	struct shvars *list;
};

static int convert_datum(struct converter *conv, toml_datum_t datum);

static int reserve(struct converter *conv, size_t extra)
{
	size_t needed = conv->len + extra + 1;
	size_t capacity = conv->capacity ? conv->capacity : NAME_SIZE;
	char *name;

	if (needed <= conv->capacity)
		return 0;

	while (capacity < needed)
		capacity *= 2;

	name = realloc(conv->name, capacity);
	if (!name) {
		error_at(NULL, 0, "out of memory");
		return -1;
	}

	conv->name = name;
	conv->capacity = capacity;
	return 0;
}

static char to_name_char(unsigned char c)
{
	if (c >= 'a' && c <= 'z')
		return c - 'a' + 'A';
	if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')
		return c;
	return '_';
}

static bool is_utf8_continuation(unsigned char c)
{
	return (c & 0xc0) == 0x80;
}

/* Never start the name with "_" nor put two in a row. */
static void append_char(struct converter *conv, char c)
{
	if (c == '_' && (conv->len == 0 || conv->name[conv->len - 1] == '_'))
		return;

	conv->name[conv->len++] = c;
}

/* Each character of the key, multibyte ones included, gives one name char. */
static int append_component(struct converter *conv, const char *key, size_t len)
{
	if (reserve(conv, len + 1) < 0)
		return -1;

	append_char(conv, '_');

	for (size_t i = 0; i < len; i++) {
		unsigned char c = key[i];

		if (!is_utf8_continuation(c))
			append_char(conv, to_name_char(c));
	}

	conv->name[conv->len] = '\0';
	return 0;
}

static void truncate_name(struct converter *conv, size_t len)
{
	conv->len = len;
	conv->name[len] = '\0';
}

static int convert_child(struct converter *conv, const char *key, size_t len,
			 toml_datum_t child)
{
	size_t saved_len = conv->len;
	int status;

	if (append_component(conv, key, len) < 0)
		return -1;

	status = convert_datum(conv, child);

	truncate_name(conv, saved_len);
	return status;
}

static int convert_table_entries(struct converter *conv, toml_datum_t table)
{
	for (int i = 0; i < table.u.tab.size; i++) {
		if (convert_child(conv, table.u.tab.key[i], table.u.tab.len[i],
				  table.u.tab.value[i]) < 0)
			return -1;
	}

	return 0;
}

static int add_array_count(struct converter *conv, toml_datum_t array)
{
	size_t saved_len = conv->len;
	char count[INDEX_SIZE];
	int len = snprintf(count, sizeof(count), "%d", array.u.arr.size);
	int status;

	if (append_component(conv, COUNT_COMPONENT, strlen(COUNT_COMPONENT)) <
	    0)
		return -1;

	status = shvars_add(conv->list, conv->name, count, len, array.lineno);

	truncate_name(conv, saved_len);
	return status;
}

static int convert_array_entries(struct converter *conv, toml_datum_t array)
{
	char index[INDEX_SIZE];

	if (add_array_count(conv, array) < 0)
		return -1;

	for (int i = 0; i < array.u.arr.size; i++) {
		int len = snprintf(index, sizeof(index), "%d", i);

		if (convert_child(conv, index, len, array.u.arr.elem[i]) < 0)
			return -1;
	}

	return 0;
}

/*
 * The shortest form that reads back as the same value, always with a dot or
 * an exponent so that it stays a TOML float.
 */
static void format_double(char *buf, size_t size, double value)
{
	if (isnan(value)) {
		snprintf(buf, size, "nan");
		return;
	}

	if (isinf(value)) {
		snprintf(buf, size, "%sinf", value < 0 ? "-" : "");
		return;
	}

	for (int precision = 1; precision <= MAX_DOUBLE_PRECISION;
	     precision++) {
		snprintf(buf, size, "%.*g", precision, value);
		if (strtod(buf, NULL) == value)
			break;
	}

	if (!strpbrk(buf, ".e"))
		strncat(buf, ".0", size - strlen(buf) - 1);
}

static size_t format_date(char *buf, size_t size, const toml_datum_t *datum)
{
	return snprintf(buf, size, "%04d-%02d-%02d", datum->u.ts.year,
			datum->u.ts.month, datum->u.ts.day);
}

static size_t format_time(char *buf, size_t size, const toml_datum_t *datum)
{
	size_t len = snprintf(buf, size, "%02d:%02d:%02d", datum->u.ts.hour,
			      datum->u.ts.minute, datum->u.ts.second);

	if (datum->u.ts.usec > 0) {
		len += snprintf(buf + len, size - len, ".%06d",
				(int)datum->u.ts.usec);
		while (buf[len - 1] == '0')
			buf[--len] = '\0';
	}

	return len;
}

static size_t format_datetime(char *buf, size_t size, const toml_datum_t *datum)
{
	size_t len = format_date(buf, size, datum);

	len += snprintf(buf + len, size - len, "T");
	return len + format_time(buf + len, size - len, datum);
}

static void format_timezone(char *buf, size_t size, int tz)
{
	int minutes = abs(tz);

	if (tz == 0)
		snprintf(buf, size, "Z");
	else
		snprintf(buf, size, "%c%02d:%02d", tz < 0 ? '-' : '+',
			 minutes / MINUTES_PER_HOUR,
			 minutes % MINUTES_PER_HOUR);
}

static int format_scalar(char *buf, size_t size, const toml_datum_t *datum)
{
	size_t len;

	switch (datum->type) {
	case TOML_INT64:
		snprintf(buf, size, "%" PRId64, datum->u.int64);
		return 0;
	case TOML_FP64:
		format_double(buf, size, datum->u.fp64);
		return 0;
	case TOML_BOOLEAN:
		snprintf(buf, size, "%s", datum->u.boolean ? "true" : "false");
		return 0;
	case TOML_DATE:
		format_date(buf, size, datum);
		return 0;
	case TOML_TIME:
		format_time(buf, size, datum);
		return 0;
	case TOML_DATETIME:
		format_datetime(buf, size, datum);
		return 0;
	case TOML_DATETIMETZ:
		len = format_datetime(buf, size, datum);
		format_timezone(buf + len, size - len, datum->u.ts.tz);
		return 0;
	default:
		return -1;
	}
}

static int convert_datum(struct converter *conv, toml_datum_t datum)
{
	char value[VALUE_SIZE];

	switch (datum.type) {
	case TOML_TABLE:
		return convert_table_entries(conv, datum);
	case TOML_ARRAY:
		return convert_array_entries(conv, datum);
	case TOML_STRING:
		return shvars_add(conv->list, conv->name, datum.u.str.ptr,
				  datum.u.str.len, datum.lineno);
	default:
		break;
	}

	if (format_scalar(value, sizeof(value), &datum) < 0) {
		error_at(datum.source, datum.lineno,
			 "unexpected type %d for %s", datum.type, conv->name);
		return -1;
	}

	return shvars_add(conv->list, conv->name, value, strlen(value),
			  datum.lineno);
}

int convert_table(toml_datum_t table, struct shvars *list)
{
	struct converter conv = {.list = list};
	int status = -1;

	if (table.type != TOML_TABLE) {
		error_at(table.source, table.lineno,
			 "the document root is not a table");
		return -1;
	}

	if (reserve(&conv, 0) < 0)
		goto out;

	conv.name[0] = '\0';

	status = convert_datum(&conv, table);

out:
	free(conv.name);
	return status;
}
