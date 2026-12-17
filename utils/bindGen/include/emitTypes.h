/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions, located in LICENSE.txt     |
\===================================================================*/

/**
 * @file emitTypes.h
 * @brief Emits C type declarations (structs and optional wrappers) from the binding model
 */

#ifndef EMITTYPES_H_
#define EMITTYPES_H_

#include <stdio.h>
#include "errorHandle.h"
#include "procTypes.h"
#include "bindModel.h"
#include "emitC.h"

/** Emits a C enum (and its optional wrapper, if used) for each named enumeration simpleType */
void emitEnumTypes(Emit* e, const BindModel* model);

/** Emits a struct for every complexType, ordered so a type precedes the types that use it */
errorCode emitComplexTypes(Emit* e, const BindModel* model);

/** Emits the DateTime type when any struct uses xs:dateTime, so it precedes the wrappers and structs */
void emitDateTimeType(Emit* e, const BindModel* model);

/** Emits the Binary type when any struct uses xs:base64Binary, so it precedes the structs */
void emitBinaryType(Emit* e, const BindModel* model);

/** Emits the Optional wrapper typedefs used by any struct, so they precede the structs */
void emitOptionalWrappers(Emit* e, const BindModel* model);

#endif /* EMITTYPES_H_ */
