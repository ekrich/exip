/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under BSD 3-Clause License          |
|  The full license terms and conditions, located in LICENSE-bsd.txt |
\===================================================================*/

/**
 * @file exipe.c
 * @brief Command-line utility for testing the EXI encoder
 *
 * @date Nov 5, 2012
 * @author Rumen Kyusakov
 */

#include "exipe_data.h"
#include "grammarGenerator.h"
#include "schemaLoader.h"

static void printfHelp();
static errorCode encodeMessage(EXIPSchema* schemaPtr, FILE* outfile);
size_t writeFileOutputStream(void* buf, size_t readSize, void* stream);
static void parseSchema(char* xsdList, EXIPSchema* schema);

int main(int argc, char *argv[])
{
	errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
	FILE *outfile = stdout; // Default is the standard output
	char sourceFile[500];
	EXIPSchema schema;
	EXIPSchema* schemaPtr = NULL;
	int argIndex = 1;

	strcpy(sourceFile, "stdout");

	if(argc >= 2)
	{
		if(strcmp(argv[argIndex], "-help") == 0)
		{
			printfHelp();
			return 0;
		}
		else if(strstr(argv[argIndex], "-schema") != NULL)
		{
			// Schema enabled encoding is requested.
			// All the xsd files should be passed as comma-separated list
			char* xsdList = argv[argIndex] + 7;

			parseSchema(xsdList, &schema);

			schemaPtr = &schema;
			argIndex++;
		}
	}

	if(argIndex < argc)
	{
		strcpy(sourceFile, argv[argIndex]);

		outfile = fopen(sourceFile, "wb" );
		if(!outfile)
		{
			fprintf(stderr, "Unable to open file %s", sourceFile);
			return 1;
		}
	}

	tmp_err_code = encodeMessage(schemaPtr, outfile);

	if(schemaPtr != NULL)
		destroySchema(schemaPtr);

	if(tmp_err_code != EXIP_OK)
		printf("\nError (code: %d) during encoding of: %s\n", tmp_err_code, sourceFile);
	else
		printf("\nSuccessful encoding in %s\n", sourceFile);

	fclose(outfile);

	return 0;
}

/**
 * Fills the test message and encodes it. The data lives on this function's stack and in string
 * literals, and encode() only reads it, so nothing needs to be freed afterwards.
 */
static errorCode encodeMessage(EXIPSchema* schemaPtr, FILE* outfile)
{
	// Fill the test data declaratively: the parts are built separately, then composed
	uint8_t binaryData[] = {0x02, 0x6d, 0x2f, 0xa5, 0x20, 0xf2, 0x61, 0x9c, 0xee, 0x0f};
	enumType greeting = hej;   // kept as a variable so a command line option can choose it later

	typesTest types = {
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
			.fSecsOffset = 5,        // 839 x 10^-5 = 0.00839 seconds (8.39 milliseconds)
			.TimeZone = 0,
			.presenceMask = FRACT_PRESENCE
		},
		.binaryTest = { binaryData, sizeof(binaryData) },
		.enumTest = { .value = greeting, .exists = true }
	};

	MultipleXSDsTest testData = {
		.EXIPEncoder = {
			.value = "This is an example of serializing EXI streams using EXIP low level API",
			.version = "0.2",
			.testByte = { .value = 55, .exists = true }
		},
		.description = "This is a test of processing XML schemes with multiple XSD files",
		.testSetup = {
			.value = "Simple test element with single attribute",
			.goal = "Verify that the implementation works!"
		},
		.type_test = {
			.choiceType = basicType_bool,
			.choice = { .bool_ = true },
			.id = { .value = 1001, .exists = true }
		},
		.extendedTypeTest = { .value = types, .exists = true }
	};

	return encode(&testData, schemaPtr, outfile, writeFileOutputStream);
}

static void printfHelp()
{
    printf("\n" );
    printf("  EXIP     Copyright (c) 2010 - 2012, EISLAB - Luleå University of Technology Version 0.4 \n");
    printf("           Author: Rumen Kyusakov\n");
    printf("  Usage:   exipe [options] [exi_out]\n\n");
    printf("           Options: [-help | -schema=<xsd_in>] \n");
    printf("           -schema :   uses schema defined in <xsd_in> for encoding. Every imported schema file must be included in <xsd_in>\n");
    printf("           <xsd_in>:   Comma-separated list of schema documents encoded in EXI with Preserve.prefixes. The first schema is the\n");
    printf("                       main one and the rest are schemas that are referenced from the main one through the <xs:import> statement.\n");
    printf("                       Files that the main schema includes with <xs:include> are loaded automatically (file.xsd -> file.xsd.exi).\n");
    printf("           -help   :   Prints this help message\n\n");
    printf("           exi_out :   output file for the EXI stream (stdout if none specified)\n\n");
    printf("  Purpose: This program tests the EXIP encoding functionality\n");
    printf("\n" );
}

size_t writeFileOutputStream(void* buf, size_t readSize, void* stream)
{
	FILE *outfile = (FILE*) stream;
	return fwrite(buf, 1, readSize, outfile);
}

static void parseSchema(char* xsdList, EXIPSchema* schema)
{
	errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
	char schemaFileName[500];
	unsigned int count = 0;
	unsigned int i;
	char *token;
	const char* filenames[MAX_XSD_FILES_COUNT];
	TreeTable* treeT = NULL;
	unsigned int treeTCount = 0;
	SubstituteTable subsTbl;

	for (token = strtok(xsdList, "=,"), i = 0; token != NULL; token = strtok(NULL, "=,"), i++)
	{
		count++;
		if(count > MAX_XSD_FILES_COUNT)
		{
			fprintf(stderr, "Too many xsd files given as an input: %d", count);
			exit(1);
		}

		strcpy(schemaFileName, token);
		filenames[i] = token;
	}

	// Load the schema files into linked TreeTables (the options come from each file's EXI header)
	tmp_err_code = loadLinkedTreeTables(filenames, count, NULL, &treeT, &treeTCount, &subsTbl, schema);
	if(tmp_err_code != EXIP_OK)
	{
		fprintf(stderr, "Error loading schema files: %d", tmp_err_code);
		exit(1);
	}

	// Generate the EXI grammars based on the schema information
	tmp_err_code = convertTreeTablesToExipSchema(treeT, treeTCount, schema, &subsTbl);
	destroyLinkedTreeTables(treeT, treeTCount, &subsTbl);

	if(tmp_err_code != EXIP_OK)
	{
		printf("\nGrammar generation error occurred: %d", tmp_err_code);
		exit(1);
	}
}
