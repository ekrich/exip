/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions, located in LICENSE.txt     |
\===================================================================*/

/**
 * @file emitC.h
 * @brief Output helper for the C code generator: indented lines and C names for schema names
 *
 * A line is written with emitLine(), which indents it to the current depth, formats it like
 * printf and ends it with a newline. emitOpen() and emitClose() write the lines that open and
 * close a block and change the depth, so the code that writes a struct does not track the
 * indentation. A line built in pieces uses emitBegin(), emitPart() and emitEnd().
 *
 * Only the standard printf codes are used (%s, %d, %ld, %zu), so the compiler checks the
 * arguments. A schema name goes through cIdent(), cPart(), cUpper() or cRaw(), which take a
 * const String* and return a const char* for %s.
 *
 * The strings those functions return live in a scratch buffer of the Emit and are valid only
 * until the next emit call finishes. Use them as arguments of that call, and call the function
 * again for the next line instead of keeping the pointer. If a line needs more scratch space
 * than the buffer has, the call returns "?" and sets Emit.failed; the generator checks that at
 * the end.
 *
 * Reuse by another language backend: Emit and the emit*() functions know nothing about C, so
 * a C++ or Rust backend can use them as they are. Its own name rules (identifier cleanup,
 * keywords, naming style) would be functions like cIdent() that write into the same scratch
 * buffer through emitScratch(). Only cIdent(), cPart() and cUpper() are C-specific.
 */

#ifndef EMITC_H_
#define EMITC_H_

#include <stddef.h>
#include <stdio.h>
#include "procTypes.h"

#if defined(__GNUC__) || defined(__clang__)
#define EMIT_PRINTF(fmtIdx, argIdx) __attribute__((format(printf, fmtIdx, argIdx)))
#else
#define EMIT_PRINTF(fmtIdx, argIdx)
#endif

#define EMIT_SCRATCH_SIZE 4096

typedef struct {
    FILE* out;
    int depth;                          /* current indentation level, four spaces each */
    int failed;                         /* set when the scratch buffer was too small */
    size_t used;                        /* scratch bytes handed out since the last emit call */
    char scratch[EMIT_SCRATCH_SIZE];
} Emit;

void emitInit(Emit* e, FILE* out);

/** Writes the indentation of the current depth */
void emitBegin(Emit* e);

/** Writes formatted text with no indentation and no newline */
void emitPart(Emit* e, const char* fmt, ...) EMIT_PRINTF(2, 3);

/** Ends a line */
void emitEnd(Emit* e);

/** Writes one indented, formatted line */
void emitLine(Emit* e, const char* fmt, ...) EMIT_PRINTF(2, 3);

/** Writes an empty line */
void emitBlank(Emit* e);

/** Writes a line that opens a block (such as "typedef struct {") and indents what follows */
void emitOpen(Emit* e, const char* fmt, ...) EMIT_PRINTF(2, 3);

/** Un-indents, then writes the line that closes a block (such as "} Name;") */
void emitClose(Emit* e, const char* fmt, ...) EMIT_PRINTF(2, 3);

/** Returns n writable bytes from the scratch buffer, or NULL (and sets failed) if there are not n */
char* emitScratch(Emit* e, size_t n);

/** A schema name as a whole C identifier: invalid characters become '_', a leading digit gets
 *  a '_' in front, and a C keyword gets a trailing '_' */
const char* cIdent(Emit* e, const String* name);

/** A schema name as a piece of a longer C identifier: like cIdent() without the keyword suffix */
const char* cPart(Emit* e, const String* name);

/** A schema name as an upper-case piece of a constant name: invalid characters become '_' */
const char* cUpper(Emit* e, const String* name);

/** A schema name as it is, for comments and string literals */
const char* cRaw(Emit* e, const String* name);

#endif /* EMITC_H_ */
