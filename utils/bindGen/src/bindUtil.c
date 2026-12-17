/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions, located in LICENSE.txt     |
\===================================================================*/

/**
 * @file bindUtil.c
 * @brief Small helpers shared by the exipb code generators
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dynamicArray.h"
#include "errorHandle.h"
#include "treeTableSchema.h"
#include "bindUtil.h"

/** Returns the part of an XSD type name after the namespace prefix, e.g. "xs:int" -> "int" */
String localName(const String* s)
{
    String r = *s;
    for (Index i = 0; i < s->length; i++) {
        if (s->str[i] == ':') {
            r.str = s->str + i + 1;
            r.length = s->length - i - 1;
            break;
        }
    }
    return r;
}

int strIs(const String* s, const char* lit)
{
    size_t n = strlen(lit);
    return s->length == n && memcmp(s->str, lit, n) == 0;
}

void emitName(FILE* out, const String* s)
{
    fprintf(out, "%.*s", (int)s->length, s->str);
}

/** Writes an upper-case C identifier fragment from a string: non-alphanumerics become '_' */
void emitIdent(FILE* out, const char* str, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)str[i];
        if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 'a' + 'A');
        else if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) c = '_';
        fputc(c, out);
    }
}
