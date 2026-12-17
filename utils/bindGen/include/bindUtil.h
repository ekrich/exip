/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions, located in LICENSE.txt     |
\===================================================================*/

/**
 * @file bindUtil.h
 * @brief Small helpers shared by the exipb code generators
 */

#ifndef BINDUTIL_H_
#define BINDUTIL_H_

#include <stdio.h>
#include "errorHandle.h"
#include "procTypes.h"
#include "treeTableSchema.h"

/** Returns the part of an XSD type name after the namespace prefix, e.g. "xs:int" -> "int" */
String localName(const String* s);

/** Returns non-zero if the string equals the C string literal */
int strIs(const String* s, const char* lit);

/** Writes the string to out */
void emitName(FILE* out, const String* s);

/** Writes an upper-case C identifier fragment from a string: non-alphanumerics become '_' */
void emitIdent(FILE* out, const char* str, size_t len);

#endif /* BINDUTIL_H_ */
