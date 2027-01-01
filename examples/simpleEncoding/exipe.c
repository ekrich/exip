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

#include <stdio.h>
#include "EXISerializer.h"
#include "exipe_data.h"
#include "grammarGenerator.h"
#include "schemaLoader.h"

#define OUTPUT_BUFFER_SIZE 200

static void printUsage(FILE* f);
size_t writeFileOutputStream(void* buf, size_t readSize, void* stream);

int main(int argc, char* argv[])
{
    errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
    errorCode close_err_code = EXIP_UNEXPECTED_ERROR;
    MultipleXSDsTest testData;
    EXIStream strm;
    char buf[OUTPUT_BUFFER_SIZE];
    BinaryBuffer buffer;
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

    fillTestData(&testData);

    // Header options, if different from the defaults
    serialize.initHeader(&strm);
    strm.header.has_cookie = true;
    strm.header.has_options = true;
    strm.header.opts.valueMaxLength = 300;
    strm.header.opts.valuePartitionCapacity = 50;
    SET_STRICT(strm.header.opts.enumOpt);

    // Output buffer, flushed to outfile by the callback
    initBinaryBuffer(&buffer, buf, OUTPUT_BUFFER_SIZE, 0, writeFileOutputStream, outfile);

    tmp_err_code = serialize.initStream(&strm, buffer, schemaPtr);
    if (tmp_err_code == EXIP_OK)
        tmp_err_code = encode_MultipleXSDsTest(&strm, &testData, schemaPtr);
    // Free the stream's memory, also after an error
    close_err_code = serialize.closeEXIStream(&strm);
    if (tmp_err_code == EXIP_OK)
        tmp_err_code = close_err_code;

    if (schemaPtr != NULL)
        destroySchema(schemaPtr);

    if (tmp_err_code != EXIP_OK)
        printf("\nError (code: %d) during encoding of: %s\n", tmp_err_code, sourceFile);
    else
        printf("\nSuccessful encoding in %s\n", sourceFile);

    fclose(outfile);

    return 0;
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
