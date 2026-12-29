/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under BSD 3-Clause License          |
|  The full license terms and conditions, located in LICENSE-bsd.txt |
\===================================================================*/

/**
 * @file exipg.c
 * @brief Command-line utility for generating EXI grammars from XML schema definition
 *
 * @date Nov 5, 2012
 * @author Rumen Kyusakov
 */

#include "createGrammars.h"
#include "grammarGenerator.h"
#include "schemaLoader.h"

#define OUT_EXIP 0
#define OUT_TEXT 1
#define OUT_SRC_DYN 2
#define OUT_SRC_STAT 3

static void printUsage(FILE* f);
static bool validateAndParseUInt(const char* str, char** endPtr, unsigned int* result, char expectedDelim);

int main(int argc, char* argv[])
{
    // options
    const char* opt_help = "-help";
    const char* opt_exip = "-exip";
    const char* opt_text = "-text";
    const char* opt_dynamic = "-dynamic";
    const char* opt_static = "-static";
    const char* opt_pfx = "-pfx";
    const char* opt_ops = "-ops";
    const char* opt_schema = "-schema";

    FILE* outfile = stdout; // Default is the standard output
    EXIPSchema schema = { 0 };
    unsigned char outputFormat = OUT_EXIP;
    int argIndex = 1;
    errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
    char prefix[20] = "prfx_"; // The default prefix
    EXIOptions maskOpt;
    Deviations dvis = { 0 };
    char* schemaFiles = NULL;

    makeDefaultOpts(&maskOpt);

    if (argc == 1) {
        printUsage(stderr);
        return 1;
    }

    if (strcmp(argv[argIndex], opt_help) == 0) {
        printUsage(stdout);
        return 0;
    } else if (strcmp(argv[argIndex], opt_exip) == 0) {
        outputFormat = OUT_EXIP;
        argIndex++;
    } else if (strcmp(argv[argIndex], opt_text) == 0) {
        outputFormat = OUT_TEXT;
        argIndex++;
    } else if (strcmp(argv[argIndex], opt_dynamic) == 0) {
        outputFormat = OUT_SRC_DYN;
        argIndex++;
    } else if (strncmp(argv[argIndex], opt_static, strlen(opt_static)) == 0) {
        outputFormat = OUT_SRC_STAT;

        if (argv[argIndex][strlen(opt_static)] == '=') {
            char* pEnd;
            char* deviations = argv[argIndex] + strlen(opt_static) + 1; // 1 for =

            // ends with null
            if (!validateAndParseUInt(deviations, &pEnd, &dvis.url, ':')
                || !validateAndParseUInt(pEnd + 1, &pEnd, &dvis.ln, ':')
                || !validateAndParseUInt(pEnd + 1, &pEnd, &dvis.pfx, ':')
                || !validateAndParseUInt(pEnd + 1, &pEnd, &dvis.grammar, '\0')) {
                fprintf(stderr, "Invalid deviations format: %s\n", argv[argIndex]);
                fprintf(stderr, "Expected: -static=<url>:<ln>:<pfx>:<grammars>\n");
                exit(1);
            }
        }
        argIndex++;
    }

    if (argc <= argIndex) {
        printUsage(stderr);
        return 1;
    }

    if (strncmp(argv[argIndex], opt_pfx, strlen(opt_pfx)) == 0) {
        char* pfxValue = argv[argIndex] + strlen(opt_pfx);

        if (*pfxValue == '=') {
            pfxValue++; // skip the '='
            strcpy(prefix, pfxValue);
        } else {
            // -pfx without = or -pfxXXX
            fprintf(stderr, "Invalid argument: %s\n", argv[argIndex]);
            fprintf(stderr, "Expected: %s=<prefix>\n", opt_pfx);
            printUsage(stderr);
            exit(1);
        }

        argIndex++;
    }

    if (argc <= argIndex) {
        printUsage(stderr);
        return 1;
    }

    if (strncmp(argv[argIndex], opt_ops, strlen(opt_ops)) == 0) {
        char* opsValue = argv[argIndex] + strlen(opt_ops);

        if (*opsValue == '=') {
            opsValue++; // skip the '='
            if (opsValue[0] == '1')
                SET_STRICT(maskOpt.enumOpt);

            if (opsValue[1] == '1')
                SET_SELF_CONTAINED(maskOpt.enumOpt);

            if (opsValue[2] == '1')
                SET_PRESERVED(maskOpt.preserve, PRESERVE_DTD);

            if (opsValue[3] == '1')
                SET_PRESERVED(maskOpt.preserve, PRESERVE_PREFIXES);

            if (opsValue[4] == '1')
                SET_PRESERVED(maskOpt.preserve, PRESERVE_LEXVALUES);

            if (opsValue[5] == '1')
                SET_PRESERVED(maskOpt.preserve, PRESERVE_COMMENTS);

            if (opsValue[6] == '1')
                SET_PRESERVED(maskOpt.preserve, PRESERVE_PIS);
        } else {
            // -ops without = or -opsXXX
            fprintf(stderr, "Invalid argument: %s\n", argv[argIndex]);
            fprintf(stderr, "Expected: %s=<ops_mask>\n", opt_ops);
            printUsage(stderr);
            exit(1);
        }

        argIndex++;
    }

    if (argc <= argIndex) {
        fprintf(stderr, "Missing required %s=<xsd_in> argument\n", opt_schema);
        printUsage(stderr);
        return 1;
    }

    if (strncmp(argv[argIndex], opt_schema, strlen(opt_schema)) == 0) {
        char* xsdList = argv[argIndex] + strlen(opt_schema);

        if (*xsdList == '=') {
            xsdList++; // skip the '='
            schemaFiles = xsdList;
        } else {
            // -schema without = or -schemaXXX
            fprintf(stderr, "Invalid argument: %s\n", argv[argIndex]);
            fprintf(stderr, "Expected: %s=<xsd_in>\n", opt_schema);
            printUsage(stderr);
            exit(1);
        }

        argIndex += 1;
    }

    if (argc > argIndex) {
        outfile = fopen(argv[argIndex], "wb");
        if (!outfile) {
            fprintf(stderr, "Unable to open file %s", argv[argIndex]);
            return 1;
        }
        argIndex += 1;
    }

    if (schemaFiles == NULL) {
        fprintf(stderr, "Missing required %s=<xsd_in> argument\n", opt_schema);
        printUsage(stderr);
        return 1;
    }

    tmp_err_code = loadSchemaList(schemaFiles, &maskOpt, &schema);
    if (tmp_err_code != EXIP_OK) {
        fprintf(stderr, "Error loading schema files: %d\n", tmp_err_code);
        exit(1);
    }

    switch (outputFormat) {
    case OUT_TEXT:
        tmp_err_code = toText(&schema, outfile);
        break;
    case OUT_EXIP:
        tmp_err_code = toEXIP(&schema, outfile);
        break;
    case OUT_SRC_STAT:
        tmp_err_code = toStaticSrc(&schema, prefix, outfile, dvis);
        break;
    case OUT_SRC_DYN:
        tmp_err_code = toDynSrc(&schema, outfile);
        break;
    default:
        printf("\nUnsupported output format!");
        exit(1);
        break;
    }

    destroySchema(&schema);

    fclose(outfile);

    if (tmp_err_code != EXIP_OK) {
        printf("\nError during grammar output!");
        exit(1);
    }

    return 0;
}

static void printUsage(FILE* f)
{
    fprintf(f, "\n");
    fprintf(f, "  Usage:   exipg [options] -schema=<xsd_in> [grammar_out] \n\n");
    fprintf(f,
        "           Options: [-help | [[-exip | -text | -dynamic | -static[=<deviations>]] [-pfx=<prefix>]"
        " [-ops=<ops_mask>]] ] \n");
    fprintf(f, "           -help        :   Prints this help message\n");
    fprintf(f, "           -exip        :   Format the output schema definitions in EXIP-specific format (Default)\n");
    fprintf(f, "           -text        :   Format the output schema definitions in human readable text format\n");
    fprintf(f,
        "           -dynamic     :   Create C code for the grammars defined. The output is a C function that"
        " dynamically generates the grammars\n");
    fprintf(f,
        "           -static      :   Create C code for the grammars defined. The output is C structures describing the"
        " grammars\n");
    fprintf(f,
        "           deviations   :   When static C code is chosen for the output, this defines a static size of the"
        " possible extensions\n");
    fprintf(f,
        "                            for URI, Local names, prefixes, and build-in grammars. The format is:"
        " <uri>:<ln>:<pfx>:<grammars>\n");
    fprintf(f,
        "                            For example deviations -static=2:5:1:10 will allow for two non-schema namespaces,"
        " 5 new local names\n");
    fprintf(f,
        "                            per each schema namespace, 1 additional prefix per namespace, and 10 new built-in"
        " grammars.\n");
    fprintf(f, "                            The larger deviations the more memory is required.\n");
    fprintf(f,
        "           -pfx         :   When in -dynamic or -static mode, this option allows you to specify a unique"
        " prefix for the\n");
    fprintf(f, "                            generated global types. The default is \"prfx_\"\n");
    fprintf(f,
        "           ops_mask     :   The format is:"
        " <STRICT><SELF_CONTAINED><dtd><prefixes><lexicalValues><comments><pis> :="
        " <0|1><0|1><0|1><0|1><0|1><0|1><0|1>\n");
    fprintf(f,
        "                            Use this argument only for specifying out-of-band options. That is if no options"
        " are specified in the header of the <xsd_in>\n");
    fprintf(f, "                            EXI encoded schema files but some options are used during encoding.\n");
    fprintf(f,
        "                            This argument is useful for generating the \"EXI Options\" grammar where STRICT"
        " is set and the rest are default options. \n");
    fprintf(f,
        "                            In this way the bootstrapping of the code is easier. The mask to use for"
        " EXIOptions.xsd.exi is -ops=0001000 \n");
    fprintf(f,
        "           -schema      :   The source schema definitions - every imported schema file must be included in"
        " <xsd_in>\n");
    fprintf(f,
        "           xsd_in       :   Comma-separated list of schema documents encoded in EXI with Preserve.prefixes."
        " The first schema is the main one and\n");
    fprintf(f,
        "                            the rest are schemas that are referenced from the main one through the"
        " <xs:import> statement.\n");
    fprintf(f,
        "                            Files that the main schema includes with <xs:include> are loaded automatically"
        " (file.xsd -> file.xsd.exi).\n");
    fprintf(f,
        "           grammar_out  :   Destination file for the grammar output (Default is the standard output) \n\n");
    fprintf(f, "  Purpose: Manipulation of EXIP schemas\n");
    fprintf(f, "\n");
}

static bool validateAndParseUInt(const char* str, char** endPtr, unsigned int* result, char expectedDelim)
{
    *result = (unsigned int)strtoul(str, endPtr, 10);
    if (**endPtr != expectedDelim) {
        return false;
    } else {
        return true;
    }
}
