/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions are located in LICENSE.txt  |
|            Copyright (C) 2024 - 2026, ekrich.org                   |
\===================================================================*/

/**
 * @file emitTypes.h
 * @brief Emits C type declarations (structs and optional wrappers) from the TreeTable
 */

#ifndef EMITTYPES_H_
#define EMITTYPES_H_

#include <stdio.h>
#include "errorHandle.h"
#include "procTypes.h"
#include "treeTableSchema.h"

/** Emits a C enum (and its optional wrapper, if used) for each named enumeration simpleType */
void emitEnumTypes(FILE* out, const TreeTable* tt, unsigned int count);

/** Emits a struct for a global complexType made of a flat sequence plus attributes */
void emitComplexType(FILE* out, const TreeTableEntry* ct);

/** Emits the Optional wrapper typedefs used by any struct, so they precede the structs */
void emitOptionalWrappers(FILE* out, const TreeTable* tt, unsigned int count);

#endif /* EMITTYPES_H_ */
