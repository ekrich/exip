/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions, located in LICENSE.txt     |
\===================================================================*/

/**
 * @file exipe_data.h
 * @brief Encoder for the exipe-test schema data types
 *
 * The data types come from exipe_types.h, which exipb generates from exipe-test.xsd,
 * exipe-test-nested.xsd and exipe-test-types.xsd (see utils/bindGen/README.md for how to
 * regenerate it). They are plain C, so a program fills them with designated initializers
 * (see main() in exipe.c) and hands them to encode().
 *
 * @date Jun 3, 2026
 * @author EXIP Contributors
 */

#ifndef EXIPE_DATA_H_
#define EXIPE_DATA_H_

#include <stdio.h>
#include "exipe_types.h"
#include "procTypes.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Encode a MultipleXSDsTest as an EXI stream
 *
 * @param[in] testData Data to encode
 * @param[in] schemaPtr Schema for schema-informed encoding, or NULL for schema-less
 * @param[in] outfile Output stream handed to the outputStream callback
 * @param[in] outputStream Callback that writes the encoded bytes to outfile
 * @return EXIP_OK on success, otherwise an EXIP error code
 */
errorCode encode(MultipleXSDsTest* testData, EXIPSchema* schemaPtr, FILE* outfile,
    size_t (*outputStream)(void* buf, size_t size, void* stream));

#ifdef __cplusplus
}
#endif

#endif /* EXIPE_DATA_H_ */
