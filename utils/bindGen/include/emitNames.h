/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions are located in LICENSE.txt  |
|            Copyright (C) 2024 - 2026, ekrich.org                   |
\===================================================================*/

/**
 * @file emitNames.h
 * @brief Emits namespace and element/attribute name constants from the TreeTable
 */

#ifndef EMITNAMES_H_
#define EMITNAMES_H_

#include <stdio.h>
#include "errorHandle.h"
#include "procTypes.h"
#include "treeTableSchema.h"

/** Emits a String constant for each target namespace (and the empty namespace) */
void emitNamespaceConsts(FILE* out, const TreeTable* tt, unsigned int count);

/** Emits a String constant for each element and attribute name */
errorCode emitNameConsts(FILE* out, const TreeTable* tt, unsigned int count);

#endif /* EMITNAMES_H_ */
