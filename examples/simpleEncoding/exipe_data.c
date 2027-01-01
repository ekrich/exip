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

void fillTestData(MultipleXSDsTest* testData)
{
    // Static, because testData points at it after this function returns
    static uint8_t binaryData[] = { 0x02, 0x6d, 0x2f, 0xa5, 0x20, 0xf2, 0x61, 0x9c, 0xee, 0x0f };

    // Fill the test data declaratively: the parts are built separately, then composed
    typesTest types = {
        .byteTest = 11,
        .dateTimeTest = {
            .dateTime = {
                .tm_year = 112,
                .tm_mon = 6,
                .tm_mday = 31,
                .tm_hour = 13,
                .tm_min = 33,
                .tm_sec = 55,
            },
            .fSecs = 839,
            .fSecsOffset = 5, // 839 x 10^-5 = 0.00839 seconds (8.39 milliseconds)
            .TimeZone = 0,
            .presenceMask = FRACT_PRESENCE,
        },
        .binaryTest = { binaryData, sizeof(binaryData) },
        .enumTest = { .value = hej, .exists = true },
    };

    *testData = (MultipleXSDsTest) {
        .EXIPEncoder = {
            .value = "This is an example of serializing EXI streams using EXIP low level API",
            .version = "0.2",
            .testByte = { .value = 55, .exists = true },
        },
        .description = "This is a test of processing XML schemes with multiple XSD files",
        .testSetup = {
            .value = "Simple test element with single attribute",
            .goal = "Verify that the implementation works!",
        },
        .type_test = {
            .choiceType = basicType_bool,
            .choice = { .bool_ = true },
            .id = { .value = 1001, .exists = true },
        },
        .extendedTypeTest = { .value = types, .exists = true },
    };
}

errorCode encode_MultipleXSDsTest(EXIStream* strm, const MultipleXSDsTest* testData, EXIPSchema* schemaPtr)
{
    errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
    String uri;
    String ln;
    QName qname = { &uri, &ln, NULL };
    String chVal;
    EXITypeClass valueType;

    // Build the stream step by step: header, document, element etc...
    TRY(serialize.exiHeader(strm));

    TRY(serialize.startDocument(strm));

    qname.uri = &NS_SCHEMA_TEST_STR;
    qname.localName = &ELEM_MULTIPLEXSDSTEST_STR;
    TRY(serialize.startElement(strm, qname, &valueType)); // <MultipleXSDsTest>

    qname.uri = &NS_SCHEMA_TEST_STR;
    qname.localName = &ELEM_EXIPENCODER_STR;
    TRY(serialize.startElement(strm, qname, &valueType)); // <EXIPEncoder>

    // NOTE: attributes should come lexicographically sorted during serialization

    qname.uri = &NS_EMPTY_STR;
    qname.localName = &ATTR_TESTBYTE_STR;

    if (schemaPtr != NULL) {
        // schema mode
        TRY(serialize.attribute(strm, qname, true, &valueType)); // testByte="
        TRY(serialize.intData(strm, testData->EXIPEncoder.testByte.value));
    } else {
        // schema-less mode
        TRY(serialize.attribute(strm, qname, true, &valueType)); // testByte="
        TRY(bindIntToString(strm, testData->EXIPEncoder.testByte.value));
    }

    qname.localName = &ATTR_VERSION_STR;
    TRY(serialize.attribute(strm, qname, true, &valueType)); // version="

    TRY(asciiToString(testData->EXIPEncoder.version, &chVal, &strm->memList, false));
    TRY(serialize.stringData(strm, chVal));

    TRY(asciiToString(testData->EXIPEncoder.value, &chVal, &strm->memList, false));
    TRY(serialize.stringData(strm, chVal));

    TRY(serialize.endElement(strm)); // </EXIPEncoder>

    qname.uri = &NS_SCHEMA_TEST_STR;
    qname.localName = &ELEM_DESCRIPTION_STR;
    TRY(serialize.startElement(strm, qname, &valueType)); // <description>

    TRY(asciiToString(testData->description, &chVal, &strm->memList, false));
    TRY(serialize.stringData(strm, chVal));

    TRY(serialize.endElement(strm)); // </description>

    qname.uri = &NS_NESTED_XSD_STR;
    qname.localName = &ELEM_TESTSETUP_STR;
    TRY(serialize.startElement(strm, qname, &valueType)); // <testSetup>

    qname.uri = &NS_EMPTY_STR;
    qname.localName = &ATTR_GOAL_STR;
    TRY(serialize.attribute(strm, qname, true, &valueType)); // goal="

    TRY(asciiToString(testData->testSetup.goal, &chVal, &strm->memList, false));
    TRY(serialize.stringData(strm, chVal));

    TRY(asciiToString(testData->testSetup.value, &chVal, &strm->memList, false));
    TRY(serialize.stringData(strm, chVal));

    TRY(serialize.endElement(strm)); // </testSetup>

    qname.uri = &NS_SCHEMA_TEST_STR;
    qname.localName = &ELEM_TYPE_TEST_STR;
    TRY(serialize.startElement(strm, qname, &valueType)); // <type-test>

    if (schemaPtr != NULL) {
        // schema mode
        qname.uri = &NS_EMPTY_STR;
        qname.localName = &ATTR_ID_STR;
        TRY(serialize.attribute(strm, qname, true, &valueType)); // id="
        TRY(serialize.intData(strm, testData->type_test.id.value));
    } else {
        // schema-less mode
        qname.uri = &NS_EMPTY_STR;
        qname.localName = &ATTR_ID_STR;
        TRY(serialize.attribute(strm, qname, true, &valueType)); // id="
        TRY(bindIntToString(strm, testData->type_test.id.value));
    }

    qname.uri = &NS_NESTED_XSD_STR;
    qname.localName = &ELEM_BOOL_STR;
    TRY(serialize.startElement(strm, qname, &valueType)); // <bool>

    if (schemaPtr != NULL) {
        // schema mode
        TRY(serialize.booleanData(strm, testData->type_test.choice.bool_));
    } else {
        // schema-less mode
        TRY(bindBoolToString(strm, testData->type_test.choice.bool_));
    }

    TRY(serialize.endElement(strm)); // </bool>

    TRY(serialize.endElement(strm)); // </type-test>

    qname.uri = &NS_SCHEMA_TEST_STR;
    qname.localName = &ELEM_EXTENDEDTYPETEST_STR;
    TRY(serialize.startElement(strm, qname, &valueType)); // <extendedTypeTest>

    qname.uri = &NS_EMPTY_STR;
    qname.localName = &ELEM_BYTETEST_STR;
    TRY(serialize.startElement(strm, qname, &valueType)); // <byteTest>

    if (schemaPtr != NULL) {
        // schema mode
        TRY(serialize.intData(strm, testData->extendedTypeTest.value.byteTest));
    } else {
        // schema-less mode
        TRY(bindIntToString(strm, testData->extendedTypeTest.value.byteTest));
    }

    TRY(serialize.endElement(strm)); // </byteTest>

    qname.uri = &NS_EMPTY_STR;
    qname.localName = &ELEM_DATETIMETEST_STR;
    TRY(serialize.startElement(strm, qname, &valueType)); // <dateTimeTest>

    if (schemaPtr != NULL) {
        // schema mode
        EXIPDateTime dt = { 0 };

        dt.dateTime = testData->extendedTypeTest.value.dateTimeTest.dateTime;
        dt.presenceMask = testData->extendedTypeTest.value.dateTimeTest.presenceMask;
        dt.TimeZone = testData->extendedTypeTest.value.dateTimeTest.TimeZone;
        dt.fSecs.value = testData->extendedTypeTest.value.dateTimeTest.fSecs;
        dt.fSecs.offset = testData->extendedTypeTest.value.dateTimeTest.fSecsOffset;

        TRY(serialize.dateTimeData(strm, dt));
    } else {
        // schema-less mode
        // TODO: Need DateTime-to-ISO8601-string serializer for schemaless mode
        TRY(asciiToString("2012-07-31T13:33:55.000839", &chVal, &strm->memList, false));
        TRY(serialize.stringData(strm, chVal));
    }

    TRY(serialize.endElement(strm)); // </dateTimeTest>

    qname.uri = &NS_EMPTY_STR;
    qname.localName = &ELEM_BINARYTEST_STR;
    TRY(serialize.startElement(strm, qname, &valueType)); // <binaryTest>

    if (schemaPtr != NULL) {
        // schema mode
        // NOTE: Cast needed - EXIP API uses 'const char*' but binary data should be 'uint8_t*'
        // See UNIMPLEMENTED_FEATURES.md - Binary data API signature
        TRY(serialize.binaryData(strm, (const char*)testData->extendedTypeTest.value.binaryTest.value,
            testData->extendedTypeTest.value.binaryTest.len));
    } else {
        // schema-less mode
        // TODO: Need binary-to-base64 encoder for schemaless mode
        TRY(serialize.stringData(strm, SOME_BINARY_DATA_BASE64));
    }

    TRY(serialize.endElement(strm)); // </binaryTest>

    qname.uri = &NS_EMPTY_STR;
    qname.localName = &ELEM_ENUMTEST_STR;
    TRY(serialize.startElement(strm, qname, &valueType)); // <enumTest>
    String enumStr = {
        .str = (CharType*)enum_type_strings[testData->extendedTypeTest.value.enumTest.value].str,
        .length = enum_type_strings[testData->extendedTypeTest.value.enumTest.value].len
    };
    TRY(serialize.stringData(strm, enumStr));
    TRY(serialize.endElement(strm)); // </enumTest>

    TRY(serialize.endElement(strm)); // </extendedTypeTest>

    TRY(serialize.endElement(strm)); // </MultipleXSDsTest>
    TRY(serialize.endDocument(strm));

    return tmp_err_code;
}
