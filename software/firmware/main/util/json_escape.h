#pragma once

#include <stddef.h>

/* Appends the JSON-escaped form of src to *out, advancing *out past the
 * written bytes. Escapes quotes, backslashes and control characters
 * (< 0x20 as \uXXXX). Returns 0 on success, -1 when the output would
 * exceed end. Does not write a NUL terminator. */
int json_escape_into(const char *src, char **out, char *end);
