/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions, located in LICENSE.txt     |
\===================================================================*/

/**
 * @file exipe_data.c
 * @brief Encoder for the exipe-test schema data types
 *
 * @date Jun 3, 2026
 * @author EXIP Contributors
 */

/* The name constants (NS_*_STR, ELEM_*_STR, ATTR_*_STR) are a section of the generated header */
#define EXIPB_NAMES
#include "exipe_data.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "EXISerializer.h"
#include "bindapi.h"
#include "stringManipulate.h"

/* encode() below comes from the original encodeTestEXI.c
 * (BSD 3-Clause License, Rumen Kyusakov, 2010 - 2012). */

#define OUTPUT_BUFFER_SIZE 200

/* The text of each enumType value, indexed by the generated enum (a generated encode would
 * produce this) */
static const struct {
    const char* str;
    size_t len;
} enum_type_strings[] = {
    [hello] = { "hello", 5 },
    [hi] = { "hi", 2 },
    [hey] = { "hey", 3 },
    [hej] = { "hej", 3 }
};

// Base64 encoding of {0x02, 0x6d, 0x2f, 0xa5, 0x20, 0xf2, 0x61, 0x9c, 0xee, 0x0f}
static String SOME_BINARY_DATA_BASE64 = { "Am0vpSDyYZzuDw==", 16 };

#define TRY_CATCH_ENCODE(func) TRY_CATCH(func, serialize.closeEXIStream(&testStrm))

errorCode encode(MultipleXSDsTest* testData, EXIPSchema* schemaPtr, FILE* outfile,
    size_t (*outputStream)(void* buf, size_t size, void* stream))
{
    errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
    EXIStream testStrm;
    String uri;
    String ln;
    QName qname = { &uri, &ln, NULL };
    String chVal;
    char buf[OUTPUT_BUFFER_SIZE];
    BinaryBuffer buffer;
    EXITypeClass valueType;

    buffer.buf = buf;
    buffer.bufLen = OUTPUT_BUFFER_SIZE;
    buffer.bufContent = 0;

    // Serialization steps:

    // I: First initialize the header of the stream
    serialize.initHeader(&testStrm);

    // II: Set any options in the header (including schemaID and schemaIDMode), if different from the defaults.
    testStrm.header.has_cookie = true;
    testStrm.header.has_options = true;
    testStrm.header.opts.valueMaxLength = 300;
    testStrm.header.opts.valuePartitionCapacity = 50;
    SET_STRICT(testStrm.header.opts.enumOpt);

    // III: Define an external stream for the output if any, otherwise set to NULL
    buffer.ioStrm.readWriteToStream = outputStream;
    buffer.ioStrm.stream = outfile;

    // IV: Initialize the stream
    TRY_CATCH_ENCODE(serialize.initStream(&testStrm, buffer, schemaPtr));

    // V: Start building the stream step by step: header, document, element etc...
    TRY_CATCH_ENCODE(serialize.exiHeader(&testStrm));

    TRY_CATCH_ENCODE(serialize.startDocument(&testStrm));

    qname.uri = &NS_SCHEMA_TEST_STR;
    qname.localName = &ELEM_MULTIPLEXSDSTEST_STR;
    TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <MultipleXSDsTest>

    qname.uri = &NS_SCHEMA_TEST_STR;
    qname.localName = &ELEM_EXIPENCODER_STR;
    TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <EXIPEncoder>

    // NOTE: attributes should come lexicographically sorted during serialization

    qname.uri = &NS_EMPTY_STR;
    qname.localName = &ATTR_TESTBYTE_STR;

    if (schemaPtr != NULL) {
        // schema mode
        TRY_CATCH_ENCODE(serialize.attribute(&testStrm, qname, true, &valueType)); // testByte="
        TRY_CATCH_ENCODE(serialize.intData(&testStrm, testData->EXIPEncoder.testByte.value));
    } else {
        // schema-less mode
        TRY_CATCH_ENCODE(serialize.attribute(&testStrm, qname, true, &valueType)); // testByte="
        TRY_CATCH_ENCODE(bindIntToString(&testStrm, testData->EXIPEncoder.testByte.value));
    }

    qname.localName = &ATTR_VERSION_STR;
    TRY_CATCH_ENCODE(serialize.attribute(&testStrm, qname, true, &valueType)); // version="

    TRY_CATCH_ENCODE(asciiToString(testData->EXIPEncoder.version, &chVal, &testStrm.memList, false));
    TRY_CATCH_ENCODE(serialize.stringData(&testStrm, chVal));

    TRY_CATCH_ENCODE(asciiToString(testData->EXIPEncoder.value, &chVal, &testStrm.memList, false));
    TRY_CATCH_ENCODE(serialize.stringData(&testStrm, chVal));

    TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </EXIPEncoder>

    qname.uri = &NS_SCHEMA_TEST_STR;
    qname.localName = &ELEM_DESCRIPTION_STR;
    TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <description>

    TRY_CATCH_ENCODE(asciiToString(testData->description, &chVal, &testStrm.memList, false));
    TRY_CATCH_ENCODE(serialize.stringData(&testStrm, chVal));

    TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </description>

    qname.uri = &NS_NESTED_XSD_STR;
    qname.localName = &ELEM_TESTSETUP_STR;
    TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <testSetup>

    qname.uri = &NS_EMPTY_STR;
    qname.localName = &ATTR_GOAL_STR;
    TRY_CATCH_ENCODE(serialize.attribute(&testStrm, qname, true, &valueType)); // goal="

    TRY_CATCH_ENCODE(asciiToString(testData->testSetup.goal, &chVal, &testStrm.memList, false));
    TRY_CATCH_ENCODE(serialize.stringData(&testStrm, chVal));

    TRY_CATCH_ENCODE(asciiToString(testData->testSetup.value, &chVal, &testStrm.memList, false));
    TRY_CATCH_ENCODE(serialize.stringData(&testStrm, chVal));

    TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </testSetup>

    qname.uri = &NS_SCHEMA_TEST_STR;
    qname.localName = &ELEM_TYPE_TEST_STR;
    TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <type-test>

    if (schemaPtr != NULL) {
        // schema mode
        qname.uri = &NS_EMPTY_STR;
        qname.localName = &ATTR_ID_STR;
        TRY_CATCH_ENCODE(serialize.attribute(&testStrm, qname, true, &valueType)); // id="
        TRY_CATCH_ENCODE(serialize.intData(&testStrm, testData->type_test.id.value));
    } else {
        // schema-less mode
        qname.uri = &NS_EMPTY_STR;
        qname.localName = &ATTR_ID_STR;
        TRY_CATCH_ENCODE(serialize.attribute(&testStrm, qname, true, &valueType)); // id="
        TRY_CATCH_ENCODE(bindIntToString(&testStrm, testData->type_test.id.value));
    }

    qname.uri = &NS_NESTED_XSD_STR;
    qname.localName = &ELEM_BOOL_STR;
    TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <bool>

    if (schemaPtr != NULL) {
        // schema mode
        TRY_CATCH_ENCODE(serialize.booleanData(&testStrm, testData->type_test.choice.bool_));
    } else {
        // schema-less mode
        TRY_CATCH_ENCODE(bindBoolToString(&testStrm, testData->type_test.choice.bool_));
    }

    TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </bool>

    TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </type-test>

    qname.uri = &NS_SCHEMA_TEST_STR;
    qname.localName = &ELEM_EXTENDEDTYPETEST_STR;
    TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <extendedTypeTest>

    qname.uri = &NS_EMPTY_STR;
    qname.localName = &ELEM_BYTETEST_STR;
    TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <byteTest>

    if (schemaPtr != NULL) {
        // schema mode
        TRY_CATCH_ENCODE(serialize.intData(&testStrm, testData->extendedTypeTest.value.byteTest));
    } else {
        // schema-less mode
        TRY_CATCH_ENCODE(bindIntToString(&testStrm, testData->extendedTypeTest.value.byteTest));
    }

    TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </byteTest>

    qname.uri = &NS_EMPTY_STR;
    qname.localName = &ELEM_DATETIMETEST_STR;
    TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <dateTimeTest>

    if (schemaPtr != NULL) {
        // schema mode
        EXIPDateTime dt = { 0 };

        dt.dateTime = testData->extendedTypeTest.value.dateTimeTest.dateTime;
        dt.presenceMask = testData->extendedTypeTest.value.dateTimeTest.presenceMask;
        dt.TimeZone = testData->extendedTypeTest.value.dateTimeTest.TimeZone;
        dt.fSecs.value = testData->extendedTypeTest.value.dateTimeTest.fSecs;
        dt.fSecs.offset = testData->extendedTypeTest.value.dateTimeTest.fSecsOffset;

        TRY_CATCH_ENCODE(serialize.dateTimeData(&testStrm, dt));
    } else {
        // schema-less mode
        // TODO: Need DateTime-to-ISO8601-string serializer for schemaless mode
        TRY_CATCH_ENCODE(asciiToString("2012-07-31T13:33:55.000839", &chVal, &testStrm.memList, false));
        TRY_CATCH_ENCODE(serialize.stringData(&testStrm, chVal));
    }

    TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </dateTimeTest>

    qname.uri = &NS_EMPTY_STR;
    qname.localName = &ELEM_BINARYTEST_STR;
    TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <binaryTest>

    if (schemaPtr != NULL) {
        // schema mode
        // NOTE: Cast needed - EXIP API uses 'const char*' but binary data should be 'uint8_t*'
        // See UNIMPLEMENTED_FEATURES.md - Binary data API signature
        TRY_CATCH_ENCODE(serialize.binaryData(&testStrm, (const char*)testData->extendedTypeTest.value.binaryTest.value,
            testData->extendedTypeTest.value.binaryTest.len));
    } else {
        // schema-less mode
        // TODO: Need binary-to-base64 encoder for schemaless mode
        TRY_CATCH_ENCODE(serialize.stringData(&testStrm, SOME_BINARY_DATA_BASE64));
    }

    TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </binaryTest>

    qname.uri = &NS_EMPTY_STR;
    qname.localName = &ELEM_ENUMTEST_STR;
    TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <enumTest>
    String enumStr = {
        .str = (CharType*)enum_type_strings[testData->extendedTypeTest.value.enumTest.value].str,
        .length = enum_type_strings[testData->extendedTypeTest.value.enumTest.value].len
    };
    TRY_CATCH_ENCODE(serialize.stringData(&testStrm, enumStr));
    TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </enumTest>

    TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </extendedTypeTest>

    TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </MultipleXSDsTest>
    TRY_CATCH_ENCODE(serialize.endDocument(&testStrm));

    // VI: Free the memory allocated by the EXI stream object
    TRY_CATCH_ENCODE(serialize.closeEXIStream(&testStrm));

    return tmp_err_code;
}
