#include "json_escape.h"

#include <stdio.h>
#include <string.h>

int json_escape_into(const char *src, char **out, char *end) {
    if (src == NULL || out == NULL || end == NULL || *out == NULL) {
        return -1;
    }
    for (const char *p = src; *p != '\0'; ++p) {
        const char *esc;
        char hex[8];
        switch ((unsigned char)*p) {
        case '"':
            esc = "\\\"";
            break;
        case '\\':
            esc = "\\\\";
            break;
        case '\b':
            esc = "\\b";
            break;
        case '\f':
            esc = "\\f";
            break;
        case '\n':
            esc = "\\n";
            break;
        case '\r':
            esc = "\\r";
            break;
        case '\t':
            esc = "\\t";
            break;
        default:
            if ((unsigned char)*p < 0x20) {
                snprintf(hex, sizeof hex, "\\u%04x", (unsigned char)*p);
                esc = hex;
            } else {
                esc = NULL;
            }
            break;
        }
        if (esc != NULL) {
            size_t n = strlen(esc);
            if (*out + n >= end) {
                return -1;
            }
            memcpy(*out, esc, n);
            *out += n;
        } else {
            if (*out + 1 >= end) {
                return -1;
            }
            **out = *p;
            ++*out;
        }
    }
    return 0;
}
