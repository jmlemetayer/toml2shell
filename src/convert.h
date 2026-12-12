/* SPDX-License-Identifier: MIT */

#ifndef CONVERT_H
#define CONVERT_H

#include "shvars.h"
#include "tomlc17.h"

/*
 * Add one variable per value of the TOML table to the list. The name is the
 * key path, in upper case, joined with "_"; array elements add their index
 * to the path. Each array also gives a variable holding its number of
 * elements, with "COUNT" in place of an index.
 */
int convert_table(toml_datum_t table, struct shvars *list);

#endif /* CONVERT_H */
