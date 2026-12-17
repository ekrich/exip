/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions, located in LICENSE.txt     |
\===================================================================*/

/**
 * @file emitNames.h
 * @brief Emits namespace and element/attribute name constants from the TreeTable
 */

#ifndef EMITNAMES_H_
#define EMITNAMES_H_

#include <stdio.h>
#include "errorHandle.h"
#include "treeTableSchema.h"
#include "emitC.h"

/** Emits a String constant for each target namespace (and the empty namespace) */
void emitNamespaceConsts(Emit* e, const TreeTable* tt, unsigned int count);

/** Emits a String constant for each element and attribute name */
errorCode emitNameConsts(Emit* e, const TreeTable* tt, unsigned int count);

#endif /* EMITNAMES_H_ */
