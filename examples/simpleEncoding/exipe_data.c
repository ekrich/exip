/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          Copyright (c) 2026 ekrich.org                             |
|          Licensed under the Apache License, Version 2.0            |
\===================================================================*/

/**
 * @file exipe_data.c
 * @brief Implementation of data structure cleanup
 *
 * @date Jun 3, 2026
 * @author EXIP Contributors
 */

#include "exipe_data.h"
#include "EXISerializer.h"
#include "stringManipulate.h"
#include "bindapi.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* Full parameterized version would be:
 * TypesTest create_types_test(int8_t byteTest, DateTime dateTime,
 *                             uint8_t* binaryData, size_t binaryLen,
 *                             EnumType* greeting)
 */
TypesTest create_types_test(uint8_t* binaryData, size_t binaryLen, EnumType* greeting)
{
    return (TypesTest){
        .byteTest = 11,
        .dateTimeTest = {
            .dateTime = {
                .tm_year = 112,
                .tm_mon = 6,
                .tm_mday = 31,
                .tm_hour = 13,
                .tm_min = 33,
                .tm_sec = 55
            },
            .fSecs = 839,
            .fSecsOffset = 5,        // 839 × 10^-5 = 0.00839 seconds (8.39 milliseconds)
            .TimeZone = 0,
            .presenceMask = FRACT_PRESENCE
        },
        .binaryTest = binaryData,
        .binaryTestLen = (binaryData != NULL) ? binaryLen : 0,
        .enumTest = greeting ? *greeting : 0,
        .hasEnumTest = (greeting != NULL)
    };
}

MultipleXSDsTest create_test_data(TypesTest typesTest)
{
    return (MultipleXSDsTest){
        .encoder = {
            .content = "This is an example of serializing EXI streams using EXIP low level API",
            .version = "0.2",
            .testByte = 55,
            .hasTestByte = true
        },
        .description = "This is a test of processing XML schemes with multiple XSD files",
        .testSetup = {
            .content = "Simple test element with single attribute",
            .goal = "Verify that the implementation works!"
        },
        .typeTest = {
            .choiceType = BASIC_TYPE_BOOL,
            .choice = { .boolValue = true },
            .id = 1001
        },
        .hasExtendedTypeTest = true,
        .extendedTypeTest = typesTest
    };
}

/* The name constants and encode() below come from the original encodeTestEXI.c
 * (BSD 3-Clause License, Rumen Kyusakov, 2010 - 2012). */

#define OUTPUT_BUFFER_SIZE 200

const String NS_STR = {"http://www.ltu.se/EISLAB/schema-test", 36};
const String NS_NESTED_STR = {"http://www.ltu.se/EISLAB/nested-xsd", 35};
const String NS_TYPES_STR = {"http://www.ltu.se/EISLAB/types", 30};
const String NS_EMPTY_STR = {NULL, 0};

const String ELEM_ENCODE_STR = {"EXIPEncoder", 11};
const String ELEM_MULT_TEST_STR = {"MultipleXSDsTest", 16};
const String ELEM_DESCR_STR = {"description", 11};
const String ELEM_TYPE_TEST_STR = {"type-test", 9};
const String ELEM_TEST_SETUP_STR = {"testSetup", 9};
const String ELEM_BOOL_STR = {"bool", 4};
const String ELEM_INT_STR = {"int", 3};
const String ELEM_EXT_TYPES_STR = {"extendedTypeTest", 16};
const String ELEM_BYTE_TYPES_STR = {"byteTest", 8};
const String ELEM_DATE_TYPES_STR = {"dateTimeTest", 12};
const String ELEM_BIN_TYPES_STR = {"binaryTest", 10};
const String ELEM_ENUM_TYPES_STR = {"enumTest", 8};

const String ATTR_BYTE_STR = {"testByte", 8};
const String ATTR_VERSION_STR = {"version", 7};
const String ATTR_GOAL_STR = {"goal", 4};
const String ATTR_ID_STR = {"id", 2};

// Base64 encoding of {0x02, 0x6d, 0x2f, 0xa5, 0x20, 0xf2, 0x61, 0x9c, 0xee, 0x0f}
static String SOME_BINARY_DATA_BASE64 = {"Am0vpSDyYZzuDw==", 16};

#define TRY_CATCH_ENCODE(func) TRY_CATCH(func, serialize.closeEXIStream(&testStrm))

errorCode encode(MultipleXSDsTest* testData, EXIPSchema* schemaPtr, FILE *outfile, size_t (*outputStream)(void* buf, size_t size, void* stream))
{
	errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
	EXIStream testStrm;
	String uri;
	String ln;
	QName qname = {&uri, &ln, NULL};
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

	qname.uri = &NS_STR;
	qname.localName = &ELEM_MULT_TEST_STR;
	TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <MultipleXSDsTest>

	qname.uri = &NS_STR;
	qname.localName = &ELEM_ENCODE_STR;
	TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <EXIPEncoder>

	// NOTE: attributes should come lexicographically sorted during serialization

	qname.uri = &NS_EMPTY_STR;
	qname.localName = &ATTR_BYTE_STR;

	if(schemaPtr != NULL)
	{
		// schema mode
		TRY_CATCH_ENCODE(serialize.attribute(&testStrm, qname, true, &valueType)); // testByte="
		TRY_CATCH_ENCODE(serialize.intData(&testStrm, testData->encoder.testByte));
	}
	else
	{
		// schema-less mode
		TRY_CATCH_ENCODE(serialize.attribute(&testStrm, qname, true, &valueType)); // testByte="
		TRY_CATCH_ENCODE(bindIntToString(&testStrm, testData->encoder.testByte));
	}

	qname.localName = &ATTR_VERSION_STR;
	TRY_CATCH_ENCODE(serialize.attribute(&testStrm, qname, true, &valueType)); // version="

	TRY_CATCH_ENCODE(asciiToString(testData->encoder.version, &chVal, &testStrm.memList, false));
	TRY_CATCH_ENCODE(serialize.stringData(&testStrm, chVal));

	TRY_CATCH_ENCODE(asciiToString(testData->encoder.content, &chVal, &testStrm.memList, false));
	TRY_CATCH_ENCODE(serialize.stringData(&testStrm, chVal));

	TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </EXIPEncoder>

	qname.uri = &NS_STR;
	qname.localName = &ELEM_DESCR_STR;
	TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <description>

	TRY_CATCH_ENCODE(asciiToString(testData->description, &chVal, &testStrm.memList, false));
	TRY_CATCH_ENCODE(serialize.stringData(&testStrm, chVal));

	TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </description>

	qname.uri = &NS_NESTED_STR;
	qname.localName = &ELEM_TEST_SETUP_STR;
	TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <testSetup>

	qname.uri = &NS_EMPTY_STR;
	qname.localName = &ATTR_GOAL_STR;
	TRY_CATCH_ENCODE(serialize.attribute(&testStrm, qname, true, &valueType)); // goal="

	TRY_CATCH_ENCODE(asciiToString(testData->testSetup.goal, &chVal, &testStrm.memList, false));
	TRY_CATCH_ENCODE(serialize.stringData(&testStrm, chVal));

	TRY_CATCH_ENCODE(asciiToString(testData->testSetup.content, &chVal, &testStrm.memList, false));
	TRY_CATCH_ENCODE(serialize.stringData(&testStrm, chVal));

	TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </testSetup>

	qname.uri = &NS_STR;
	qname.localName = &ELEM_TYPE_TEST_STR;
	TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <type-test>

	if(schemaPtr != NULL)
	{
		// schema mode
		qname.uri = &NS_EMPTY_STR;
		qname.localName = &ATTR_ID_STR;
		TRY_CATCH_ENCODE(serialize.attribute(&testStrm, qname, true, &valueType)); // id="
		TRY_CATCH_ENCODE(serialize.intData(&testStrm, testData->typeTest.id));
	}
	else
	{
		// schema-less mode
		qname.uri = &NS_EMPTY_STR;
		qname.localName = &ATTR_ID_STR;
		TRY_CATCH_ENCODE(serialize.attribute(&testStrm, qname, true, &valueType)); // id="
		TRY_CATCH_ENCODE(bindIntToString(&testStrm, testData->typeTest.id));
	}

	qname.uri = &NS_NESTED_STR;
	qname.localName = &ELEM_BOOL_STR;
	TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <bool>

	if(schemaPtr != NULL)
	{
		// schema mode
		TRY_CATCH_ENCODE(serialize.booleanData(&testStrm, testData->typeTest.choice.boolValue));
	}
	else
	{
		// schema-less mode
		TRY_CATCH_ENCODE(bindBoolToString(&testStrm, testData->typeTest.choice.boolValue));
	}

	TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </bool>

	TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </type-test>

	qname.uri = &NS_STR;
	qname.localName = &ELEM_EXT_TYPES_STR;
	TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <extendedTypeTest>

	qname.uri = &NS_EMPTY_STR;
	qname.localName = &ELEM_BYTE_TYPES_STR;
	TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <byteTest>

	if(schemaPtr != NULL)
	{
		// schema mode
		TRY_CATCH_ENCODE(serialize.intData(&testStrm, testData->extendedTypeTest.byteTest));
	}
	else
	{
		// schema-less mode
		TRY_CATCH_ENCODE(bindIntToString(&testStrm, testData->extendedTypeTest.byteTest));
	}

	TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </byteTest>

	qname.uri = &NS_EMPTY_STR;
	qname.localName = &ELEM_DATE_TYPES_STR;
	TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <dateTimeTest>

	if(schemaPtr != NULL)
	{
		// schema mode
		EXIPDateTime dt = {0};

		dt.dateTime = testData->extendedTypeTest.dateTimeTest.dateTime;
		dt.presenceMask = testData->extendedTypeTest.dateTimeTest.presenceMask;
		dt.TimeZone = testData->extendedTypeTest.dateTimeTest.TimeZone;
		dt.fSecs.value = testData->extendedTypeTest.dateTimeTest.fSecs;
		dt.fSecs.offset = testData->extendedTypeTest.dateTimeTest.fSecsOffset;

		TRY_CATCH_ENCODE(serialize.dateTimeData(&testStrm, dt));
	}
	else
	{
		// schema-less mode
		// TODO: Need DateTime-to-ISO8601-string serializer for schemaless mode
		TRY_CATCH_ENCODE(asciiToString("2012-07-31T13:33:55.000839", &chVal, &testStrm.memList, false));
		TRY_CATCH_ENCODE(serialize.stringData(&testStrm, chVal));
	}

	TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </dateTimeTest>

	qname.uri = &NS_EMPTY_STR;
	qname.localName = &ELEM_BIN_TYPES_STR;
	TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <binaryTest>

	if(schemaPtr != NULL)
	{
		// schema mode
		// NOTE: Cast needed - EXIP API uses 'const char*' but binary data should be 'uint8_t*'
		// See UNIMPLEMENTED_FEATURES.md - Binary data API signature
		TRY_CATCH_ENCODE(serialize.binaryData(&testStrm, (const char*)testData->extendedTypeTest.binaryTest, testData->extendedTypeTest.binaryTestLen));
	}
	else
	{
		// schema-less mode
		// TODO: Need binary-to-base64 encoder for schemaless mode
		TRY_CATCH_ENCODE(serialize.stringData(&testStrm, SOME_BINARY_DATA_BASE64));
	}

	TRY_CATCH_ENCODE(serialize.endElement(&testStrm)); // </binaryTest>

	qname.uri = &NS_EMPTY_STR;
	qname.localName = &ELEM_ENUM_TYPES_STR;
	TRY_CATCH_ENCODE(serialize.startElement(&testStrm, qname, &valueType)); // <enumTest>
	String enumStr = {
		.str = (CharType*)enum_type_strings[testData->extendedTypeTest.enumTest].str,
		.length = enum_type_strings[testData->extendedTypeTest.enumTest].len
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
