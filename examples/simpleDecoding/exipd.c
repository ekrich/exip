/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under BSD 3-Clause License          |
|  The full license terms and conditions, located in LICENSE-bsd.txt |
\===================================================================*/

/**
 * @file exipd.c
 * @brief Command-line utility
 *
 * @date Nov 5, 2012
 * @author Rumen Kyusakov
 */

#include "decodeTestEXI.h"
#include "grammarGenerator.h"
#include "schemaLoader.h"

static void printUsage(FILE* f);
static void parseOpsMask(char* mask, EXIOptions* ops);

size_t readFileInputStream(void* buf, size_t readSize, void* stream);

int main(int argc, char* argv[])
{
    FILE* infile = stdin;
    char sourceFileName[500];
    EXIPSchema schema;
    EXIPSchema* schemaPtr = NULL;
    EXIOptions ops;
    EXIOptions* opsPtr = NULL;
    bool outOfBandOpts = false;
    unsigned char outFlag = OUT_EXI; // Default output option
    int argIndex = 1;
    errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;

    strcpy(sourceFileName, "stdin");
    makeDefaultOpts(&ops);

    if (argc > 1) {
        if (strcmp(argv[argIndex], "-help") == 0) {
            printUsage(stdout);
            return 0;
        } else if (strcmp(argv[argIndex], "-exi") == 0) {
            outFlag = OUT_EXI;
            if (argc == 2) {
                printUsage(stderr);
                return 1;
            }

            argIndex += 1;
        } else if (strcmp(argv[argIndex], "-xml") == 0) {
            outFlag = OUT_XML;
            if (argc == 2) {
                printUsage(stderr);
                return 1;
            }

            argIndex += 1;
        }

        if (strncmp(argv[argIndex], "-ops", 4) == 0) {
            char* mask = argv[argIndex] + 4;
            outOfBandOpts = true;

            parseOpsMask(mask, &ops);
            opsPtr = &ops;

            argIndex += 1;
        }

        if (strncmp(argv[argIndex], "-schema=", 8) == 0) {
            tmp_err_code = loadSchemaList(argv[argIndex] + 8, NULL, &schema);
            if (tmp_err_code != EXIP_OK) {
                fprintf(stderr, "Error loading schema files: %d\n", tmp_err_code);
                exit(1);
            }
            schemaPtr = &schema;

            argIndex += 1;
        }
    }

    if (argIndex < argc) {
        strcpy(sourceFileName, argv[argIndex]);

        infile = fopen(sourceFileName, "rb");
        if (!infile) {
            fprintf(stderr, "Unable to open file %s\n", sourceFileName);
            exit(1);
        }
    }

    tmp_err_code = decode(schemaPtr, outFlag, infile, outOfBandOpts, opsPtr, readFileInputStream);

    if (schemaPtr != NULL)
        destroySchema(schemaPtr);
    fclose(infile);

    if (tmp_err_code != EXIP_OK) {
        printf("\nError (code: %d) during parsing of the EXI stream: %s\n", tmp_err_code, sourceFileName);
        return 1;
    } else {
        printf("\nSuccessful parsing of the EXI stream: %s\n", sourceFileName);
        return 0;
    }
}

static void printUsage(FILE* f)
{
    fprintf(f, "\n");
    fprintf(f, "  Usage:   exipd [options] [exi_in]\n\n");
    fprintf(f, "           Options: [-help | [ -xml | -exi ] [-ops=<ops_mask>] -schema=<xsd_in>] \n");
    fprintf(f,
        "           -schema :   uses schema defined in <xsd_in> for decoding. Every imported schema file must be"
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
    fprintf(f, "           ops_mask:   Specify out-of-band options used for encoding. Fields are delimited by %%.\n");
    fprintf(f,
        "                       Use this argument only for specifying out-of-band options. That is if no options are"
        " specified in the header of the <exi_in>\n");
    fprintf(f, "                       The format is: <1>%%<2>%%<3>%%<4>%%<5> where:\n");
    fprintf(f,
        "                       <1> - Preservation Options: c - comments, d - dtds, l - lexicalvalues, p - pis, x -"
        " prefixes. If none set then \"-\" \n");
    fprintf(f, "                       <2> - Other options: v - strict interpretation of schema, f - fragments\n");
    fprintf(f,
        "                       r - selfContained, c - compression, p - pre-compression, a - aligned to bytes. If none"
        " set then \"-\"\n");
    fprintf(f, "                       <3> - valuePartitionCapacity. If not set then \"-\"\n");
    fprintf(f, "                       <4> - valueMaxLength. If not set then \"-\"\n");
    fprintf(f, "                       <5> - blockSize. If not set then \"-\"\n");
    fprintf(f,
        "                       For example: cx%%v%%0%%-%%- sets the folowing options: Preservation of comments and"
        " prefixes, strict schema informed\n");
    fprintf(f, "                       and valuePartitionCapacity = 0\n");
    fprintf(f, "           -exi    :   EXI formated output [default]\n");
    fprintf(f, "           -xml    :   XML formated output\n");
    fprintf(f, "           -help   :   Prints this help message\n\n");
    fprintf(f, "           exi_in  :   input file containing the EXI stream (stdin if none specified)\n\n");
    fprintf(f, "  Purpose: This program tests the EXIP decoding functionality. The result is printed on the stdout.\n");
    fprintf(f, "\n");
}

size_t readFileInputStream(void* buf, size_t readSize, void* stream)
{
    FILE* infile = (FILE*)stream;
    return fread(buf, 1, readSize, infile);
}

static void parseOpsMask(char* mask, EXIOptions* ops)
{
    unsigned int i;
    char* token;

    for (token = strtok(mask, "=%"), i = 0; token != NULL; token = strtok(NULL, "=%"), i++) {
        switch (i) {
        case 0:
            if (strcmp(token, "-")) {
                // Preservation Options: c - comments, d - dtds, l - lexicalvalues, p - pis, x- prefixes
                if (strstr(token, "c") != NULL)
                    SET_PRESERVED(ops->preserve, PRESERVE_COMMENTS);
                if (strstr(token, "d") != NULL)
                    SET_PRESERVED(ops->preserve, PRESERVE_DTD);
                if (strstr(token, "l") != NULL)
                    SET_PRESERVED(ops->preserve, PRESERVE_LEXVALUES);
                if (strstr(token, "p") != NULL)
                    SET_PRESERVED(ops->preserve, PRESERVE_PIS);
                if (strstr(token, "x") != NULL)
                    SET_PRESERVED(ops->preserve, PRESERVE_PREFIXES);
            }
            break;
        case 1:
            if (strcmp(token, "-")) {
                // Other options: v - strict interpretation of schema, f - fragments
                // r - selfContained, c - compression, p - pre-compression, a - aligned to bytes\n");
                if (strstr(token, "v") != NULL)
                    SET_STRICT(ops->enumOpt);
                if (strstr(token, "f") != NULL)
                    SET_FRAGMENT(ops->enumOpt);
                if (strstr(token, "r") != NULL)
                    SET_SELF_CONTAINED(ops->enumOpt);
                if (strstr(token, "c") != NULL)
                    SET_COMPRESSION(ops->enumOpt);
                if (strstr(token, "p") != NULL)
                    SET_ALIGNMENT(ops->enumOpt, PRE_COMPRESSION);
                else if (strstr(token, "a") != NULL)
                    SET_ALIGNMENT(ops->enumOpt, BYTE_ALIGNMENT);
            }
            break;
        case 2:
            if (strcmp(token, "-")) {
                // valuePartitionCapacity
                ops->valuePartitionCapacity = (Index)strtol(token, NULL, 10);
            }
            break;
        case 3:
            if (strcmp(token, "-")) {
                // valueMaxLength
                ops->valueMaxLength = (Index)strtol(token, NULL, 10);
            }
            break;
        case 4:
            if (strcmp(token, "-")) {
                // blockSize
                ops->blockSize = (uint32_t)strtol(token, NULL, 10);
            }
            break;
        default: {
            fprintf(stderr, "Wrong options mask: %s", mask);
            exit(1);
        }
        }
    }
}
