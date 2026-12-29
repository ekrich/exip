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

static void printUsage(FILE* f);
static errorCode encodeMessage(EXIPSchema* schemaPtr, FILE* outfile);
size_t writeFileOutputStream(void* buf, size_t readSize, void* stream);

int main(int argc, char* argv[])
{
    errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
    FILE* outfile = stdout; // Default is the standard output
    char sourceFile[500];
    EXIPSchema schema;
    EXIPSchema* schemaPtr = NULL;
    int argIndex = 1;

    strcpy(sourceFile, "stdout");

    if (argc >= 2) {
        if (strcmp(argv[argIndex], "-help") == 0) {
            printUsage(stdout);
            return 0;
        } else if (strncmp(argv[argIndex], "-schema=", 8) == 0) {
            tmp_err_code = loadSchemaList(argv[argIndex] + 8, NULL, &schema);
            if (tmp_err_code != EXIP_OK) {
                fprintf(stderr, "Error loading schema files: %d\n", tmp_err_code);
                exit(1);
            }
            schemaPtr = &schema;
            argIndex++;
        }
    }

    if (argIndex < argc) {
        strcpy(sourceFile, argv[argIndex]);

        outfile = fopen(sourceFile, "wb");
        if (!outfile) {
            fprintf(stderr, "Unable to open file %s", sourceFile);
            return 1;
        }
    }

    tmp_err_code = encodeMessage(schemaPtr, outfile);

    if (schemaPtr != NULL)
        destroySchema(schemaPtr);

    if (tmp_err_code != EXIP_OK)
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
    uint8_t binaryData[] = { 0x02, 0x6d, 0x2f, 0xa5, 0x20, 0xf2, 0x61, 0x9c, 0xee, 0x0f };
    enumType greeting = hej; // kept as a variable so a command line option can choose it later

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
        .enumTest = { .value = greeting, .exists = true },
    };

    MultipleXSDsTest testData = {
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

    return encode(&testData, schemaPtr, outfile, writeFileOutputStream);
}

static void printUsage(FILE* f)
{
    fprintf(f, "\n");
    fprintf(f, "  Usage:   exipe [options] [exi_out]\n\n");
    fprintf(f, "           Options: [-help | -schema=<xsd_in>] \n");
    fprintf(f,
        "           -schema :   uses schema defined in <xsd_in> for encoding. Every imported schema file must be"
        " included in <xsd_in>\n");
    fprintf(f,
        "           <xsd_in>:   Comma-separated list of schema documents encoded in EXI with Preserve.prefixes. The"
        " first schema is the\n");
    fprintf(f,
        "                       main one and the rest are schemas that are referenced from the main one through the"
        " <xs:import> statement.\n");
    fprintf(f,
        "                       Files that the main schema includes with <xs:include> are loaded automatically"
        " (file.xsd -> file.xsd.exi).\n");
    fprintf(f, "           -help   :   Prints this help message\n\n");
    fprintf(f, "           exi_out :   output file for the EXI stream (stdout if none specified)\n\n");
    fprintf(f, "  Purpose: This program tests the EXIP encoding functionality\n");
    fprintf(f, "\n");
}

size_t writeFileOutputStream(void* buf, size_t readSize, void* stream)
{
    FILE* outfile = (FILE*)stream;
    return fwrite(buf, 1, readSize, outfile);
}
