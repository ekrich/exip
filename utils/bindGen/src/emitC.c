/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions, located in LICENSE.txt     |
\===================================================================*/

/**
 * @file emitC.c
 * @brief Output helper for the C code generator: indented lines and C names for schema names
 */

#include "emitC.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "bindUtil.h"

static const char* const cKeywords[] = {
    "auto", "break", "case", "char", "const", "continue", "default", "do", "double", "else",
    "enum", "extern", "float", "for", "goto", "if", "inline", "int", "long", "register",
    "restrict", "return", "short", "signed", "sizeof", "static", "struct", "switch", "typedef",
    "union", "unsigned", "void", "volatile", "while", "_Bool", "_Complex", "_Imaginary",
    "bool", "true", "false" /* the stdbool.h macros */
};

void emitInit(Emit* e, FILE* out)
{
    e->out = out;
    e->depth = 0;
    e->failed = 0;
    e->used = 0;
}

char* emitScratch(Emit* e, size_t n)
{
    char* p;

    if (e->used + n > EMIT_SCRATCH_SIZE) {
        e->failed = 1;
        return NULL;
    }
    p = e->scratch + e->used;
    e->used += n;
    return p;
}

void emitBegin(Emit* e)
{
    for (int i = 0; i < e->depth; i++)
        fputs("    ", e->out);
}

void emitPart(Emit* e, const char* fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vfprintf(e->out, fmt, ap);
    va_end(ap);
    e->used = 0;
}

void emitEnd(Emit* e)
{
    fputc('\n', e->out);
}

void emitLine(Emit* e, const char* fmt, ...)
{
    va_list ap;

    emitBegin(e);
    va_start(ap, fmt);
    vfprintf(e->out, fmt, ap);
    va_end(ap);
    emitEnd(e);
    e->used = 0;
}

void emitBlank(Emit* e)
{
    emitEnd(e);
}

void emitOpen(Emit* e, const char* fmt, ...)
{
    va_list ap;

    emitBegin(e);
    va_start(ap, fmt);
    vfprintf(e->out, fmt, ap);
    va_end(ap);
    emitEnd(e);
    e->depth++;
    e->used = 0;
}

void emitClose(Emit* e, const char* fmt, ...)
{
    va_list ap;

    if (e->depth > 0)
        e->depth--;
    emitBegin(e);
    va_start(ap, fmt);
    vfprintf(e->out, fmt, ap);
    va_end(ap);
    emitEnd(e);
    e->used = 0;
}

/** Writes the identifier piece into buf (room for length + 2 bytes) and returns its length */
static size_t writeIdentPart(char* buf, const String* s)
{
    size_t n = 0;

    for (Index i = 0; i < s->length; i++) {
        char c = s->str[i];
        int ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (c >= '0' && c <= '9');
        if (i == 0 && c >= '0' && c <= '9')
            buf[n++] = '_';
        buf[n++] = ok ? c : '_';
    }
    return n;
}

const char* cPart(Emit* e, const String* name)
{
    char* buf = emitScratch(e, (size_t)name->length + 2); /* a leading '_' and the NUL */
    size_t n;

    if (buf == NULL)
        return "?";
    n = writeIdentPart(buf, name);
    buf[n] = '\0';
    return buf;
}

const char* cIdent(Emit* e, const String* name)
{
    char* buf = emitScratch(e, (size_t)name->length + 3); /* a leading '_', a trailing '_' and the NUL */
    size_t n;

    if (buf == NULL)
        return "?";
    n = writeIdentPart(buf, name);
    for (size_t k = 0; k < sizeof(cKeywords) / sizeof(cKeywords[0]); k++) {
        if (strIs(name, cKeywords[k])) {
            buf[n++] = '_';
            break;
        }
    }
    buf[n] = '\0';
    return buf;
}

const char* cUpper(Emit* e, const String* name)
{
    char* buf = emitScratch(e, (size_t)name->length + 1);

    if (buf == NULL)
        return "?";
    for (Index i = 0; i < name->length; i++) {
        unsigned char c = (unsigned char)name->str[i];
        if (c >= 'a' && c <= 'z')
            c = (unsigned char)(c - 'a' + 'A');
        else if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')))
            c = '_';
        buf[i] = (char)c;
    }
    buf[name->length] = '\0';
    return buf;
}

const char* cRaw(Emit* e, const String* name)
{
    char* buf = emitScratch(e, (size_t)name->length + 1);

    if (buf == NULL)
        return "?";
    memcpy(buf, name->str, name->length);
    buf[name->length] = '\0';
    return buf;
}
