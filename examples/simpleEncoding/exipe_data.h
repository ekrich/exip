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
 * (see fillTestData()) and hands them to encode_MultipleXSDsTest().
 *
 * @date Jun 3, 2026
 * @author EXIP Contributors
 */

#ifndef EXIPE_DATA_H_
#define EXIPE_DATA_H_

#include "exipe_types.h"
#include "procTypes.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Fill testData with the exipe test message
 *
 * The strings are literals and the binary data is static, so testData owns nothing and needs no
 * cleanup. The caller declares testData.
 */
void fillTestData(MultipleXSDsTest* testData);

/**
 * @brief Encode a MultipleXSDsTest into an EXI stream: the header, the document and its elements
 *
 * The caller owns the stream: it sets the header options, calls initStream() before and
 * closeEXIStream() after, also when this function fails.
 *
 * @param[in, out] strm Stream set up by initStream()
 * @param[in] testData Data to encode
 * @param[in] schemaPtr The schema passed to initStream(), or NULL for schema-less
 * @return EXIP_OK on success, otherwise an EXIP error code
 */
errorCode encode_MultipleXSDsTest(EXIStream* strm, const MultipleXSDsTest* testData, EXIPSchema* schemaPtr);

#ifdef __cplusplus
}
#endif

#endif /* EXIPE_DATA_H_ */
