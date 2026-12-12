/* SPDX-License-Identifier: MIT */

#ifndef ERROR_H
#define ERROR_H

/*
 * Print "toml2sh: FILE:LINE: message" on stderr. FILE is left out when NULL,
 * LINE when 0.
 */
void error_at(const char *file, int lineno, const char *format, ...)
    __attribute__((format(printf, 3, 4)));

#endif /* ERROR_H */
