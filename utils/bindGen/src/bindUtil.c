/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions are located in LICENSE.txt  |
|            Copyright (C) 2024 - 2026, ekrich.org                   |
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
