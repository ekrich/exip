/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions, located in LICENSE.txt     |
\===================================================================*/

/**
 * @file exipb.c
 * @brief Command-line utility for generating C bindings from EXI schemas
 * @date May 18, 2026
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "grammarGenerator.h"
#include "schemaLoader.h"
#include "treeTableSchema.h"
#include "dynamicArray.h"
#include "errorHandle.h"
#include "emitNames.h"
#include "bindModel.h"
#include "emitTypes.h"
#include "emitC.h"


#if DEBUG_BINDING == ON
// Simple tree printer for development. Writes to stderr so stdout only has generated code.
static void printStringErr(const String* s)
{
    fprintf(stderr, "%.*s", (int)s->length, s->str);
}

static void printTreeEntry(TreeTableEntry* entry, int depth, const char* prefix)
{
    if (entry == NULL) return;

    // Print indentation
    for (int i = 0; i < depth; i++) {
        fprintf(stderr, "  ");
    }

    // Print prefix and element type
    fprintf(stderr, "%s[%s]", prefix, elemStrings[entry->element]);

    // Print all relevant attributes
    if (entry->attributePointers[ATTRIBUTE_NAME].str != NULL) {
        fprintf(stderr, " name=\"");
        printStringErr(&entry->attributePointers[ATTRIBUTE_NAME]);
        fprintf(stderr, "\"");
    }
    if (entry->attributePointers[ATTRIBUTE_TYPE].str != NULL) {
        fprintf(stderr, " type=\"");
        printStringErr(&entry->attributePointers[ATTRIBUTE_TYPE]);
        fprintf(stderr, "\"");
    }
    if (entry->attributePointers[ATTRIBUTE_REF].str != NULL) {
        fprintf(stderr, " ref=\"");
        printStringErr(&entry->attributePointers[ATTRIBUTE_REF]);
        fprintf(stderr, "\"");
    }
    if (entry->attributePointers[ATTRIBUTE_BASE].str != NULL) {
        fprintf(stderr, " base=\"");
        printStringErr(&entry->attributePointers[ATTRIBUTE_BASE]);
        fprintf(stderr, "\"");
    }
    if (entry->attributePointers[ATTRIBUTE_MIN_OCCURS].str != NULL) {
        fprintf(stderr, " minOccurs=\"");
        printStringErr(&entry->attributePointers[ATTRIBUTE_MIN_OCCURS]);
        fprintf(stderr, "\"");
    }
    if (entry->attributePointers[ATTRIBUTE_MAX_OCCURS].str != NULL) {
        fprintf(stderr, " maxOccurs=\"");
        printStringErr(&entry->attributePointers[ATTRIBUTE_MAX_OCCURS]);
        fprintf(stderr, "\"");
    }
    if (entry->attributePointers[ATTRIBUTE_USE].str != NULL) {
        fprintf(stderr, " use=\"");
        printStringErr(&entry->attributePointers[ATTRIBUTE_USE]);
        fprintf(stderr, "\"");
    }
    if (entry->attributePointers[ATTRIBUTE_NILLABLE].str != NULL) {
        fprintf(stderr, " nillable=\"");
        printStringErr(&entry->attributePointers[ATTRIBUTE_NILLABLE]);
        fprintf(stderr, "\"");
    }
    if (entry->attributePointers[ATTRIBUTE_FORM].str != NULL) {
        fprintf(stderr, " form=\"");
        printStringErr(&entry->attributePointers[ATTRIBUTE_FORM]);
        fprintf(stderr, "\"");
    }
    if (entry->attributePointers[ATTRIBUTE_NAMESPACE].str != NULL) {
        fprintf(stderr, " namespace=\"");
        printStringErr(&entry->attributePointers[ATTRIBUTE_NAMESPACE]);
        fprintf(stderr, "\"");
    }
    if (entry->attributePointers[ATTRIBUTE_MIXED].str != NULL) {
        fprintf(stderr, " mixed=\"");
        printStringErr(&entry->attributePointers[ATTRIBUTE_MIXED]);
        fprintf(stderr, "\"");
    }
    if (entry->attributePointers[ATTRIBUTE_ABSTRACT].str != NULL) {
        fprintf(stderr, " abstract=\"");
        printStringErr(&entry->attributePointers[ATTRIBUTE_ABSTRACT]);
        fprintf(stderr, "\"");
    }
    if (entry->attributePointers[ATTRIBUTE_SUBSTITUTION_GROUP].str != NULL) {
        fprintf(stderr, " substitutionGroup=\"");
        printStringErr(&entry->attributePointers[ATTRIBUTE_SUBSTITUTION_GROUP]);
        fprintf(stderr, "\"");
    }
    if (entry->attributePointers[ATTRIBUTE_VALUE].str != NULL) {
        fprintf(stderr, " value=\"");
        printStringErr(&entry->attributePointers[ATTRIBUTE_VALUE]);
        fprintf(stderr, "\"");
    }
    if (entry->attributePointers[ATTRIBUTE_ITEM_TYPE].str != NULL) {
        fprintf(stderr, " itemType=\"");
        printStringErr(&entry->attributePointers[ATTRIBUTE_ITEM_TYPE]);
        fprintf(stderr, "\"");
    }
    if (entry->attributePointers[ATTRIBUTE_MEMBER_TYPES].str != NULL) {
        fprintf(stderr, " memberTypes=\"");
        printStringErr(&entry->attributePointers[ATTRIBUTE_MEMBER_TYPES]);
        fprintf(stderr, "\"");
    }
    if (entry->attributePointers[ATTRIBUTE_PROC_CONTENTS].str != NULL) {
        fprintf(stderr, " processContents=\"");
        printStringErr(&entry->attributePointers[ATTRIBUTE_PROC_CONTENTS]);
        fprintf(stderr, "\"");
    }
    fprintf(stderr, "\n");

    // Print supertype (indented more)
    if (entry->supertype.entry != NULL) {
        printTreeEntry(entry->supertype.entry, depth + 2, "[super] ");
    }

    // Print child (same level as parent)
    if (entry->child.entry != NULL) {
        printTreeEntry(entry->child.entry, depth + 1, "");
    }

    // Print next sibling
    if (entry->next != NULL) {
        printTreeEntry(entry->next, depth, "");
    }
}
#endif

/** The include guard macro name, built from the first schema's file name */
static const char* guardName(Emit* e, const char* path)
{
    const char* base = strrchr(path, '/');
    size_t len;
    String name;

    base = (base != NULL) ? base + 1 : path;
    len = strlen(base);
    if (len > 4 && strcmp(base + len - 4, ".exi") == 0) len -= 4;   /* the .exi of an .xsd.exi file */
    name.str = (CharType*)base;
    name.length = (Index)len;
    return cUpper(e, &name);
}

static errorCode emitBindings(FILE* out, const char* source, const TreeTable* tt, unsigned int count)
{
    errorCode tmp_err_code = EXIP_OK;
    BindModel model;
    Emit e;

    emitInit(&e, out);
    TRY(bindModelBuild(&model, tt, count));
    emitLine(&e, "/* Generated by exipb. Do not edit. */");
    emitLine(&e, "#ifndef EXIPB_%s_H_", guardName(&e, source));
    emitLine(&e, "#define EXIPB_%s_H_", guardName(&e, source));
    emitBlank(&e);
    emitLine(&e, "#include <stddef.h>");
    emitLine(&e, "#include <stdint.h>");
    emitLine(&e, "#include <stdbool.h>");
    emitLine(&e, "#include <time.h>");
    emitBlank(&e);
    emitDateTimeType(&e, &model);
    emitBinaryType(&e, &model);
    emitOptionalWrappers(&e, &model);
    emitEnumTypes(&e, &model);
    TRY(emitComplexTypes(&e, &model));

    /* The name constants use the EXIP String type, so the types above stay free of EXIP */
    emitLine(&e, "#ifdef EXIPB_NAMES   /* define before including to get the EXIP name constants */");
    emitBlank(&e);
    emitLine(&e, "#include \"procTypes.h\"");
    emitBlank(&e);
    emitNamespaceConsts(&e, tt, count);
    TRY(emitNameConsts(&e, tt, count));
    emitLine(&e, "#endif /* EXIPB_NAMES */");
    emitBlank(&e);
    emitLine(&e, "#endif /* EXIPB_%s_H_ */", guardName(&e, source));
    bindModelFree(&model);
    if (e.failed) {
        fprintf(stderr, "ERROR: a name was too long for the output buffer\n");
        return EXIP_UNEXPECTED_ERROR;
    }
    return EXIP_OK;
}

static void printUsage(FILE* f)
{
    fprintf(f,
        "exipb - EXI Binding Generator\n"
        "\n"
        "Usage: exipb [--help] [schema.xsd.exi ...]\n"
        "\n"
        "Generates C bindings from an EXI-encoded XSD schema (encoded with\n"
        "preserve prefixes). Generated code is written to stdout; progress,\n"
        "warnings and errors are written to stderr.\n"
        "\n"
        "Options:\n"
        "  -h, --help   Print this help message and exit\n"
        "\n"
        "Several schema files may be given (e.g. a schema and the files it imports).\n"
        "If none is given, the three examples/simpleEncoding/exipe-test-*xsd.exi\n"
        "schemas are used (run from the repository root).\n"
        "\n"
        "Example:\n"
        "  exipb schema.xsd.exi > schema.h\n");
}

int main(int argc, char *argv[])
{
    if (argc > 1 && (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0)) {
        printUsage(stdout);
        return EXIT_SUCCESS;
    }

    fprintf(stderr, "Starting exipb ...\n");

    FILE* out = stdout;  /* generated code; diagnostics go to stderr */

    // Schema files from the command line, or a default example schema
    static const char* defaultSchemas[] = {
        "examples/simpleEncoding/exipe-test-xsd.exi",
        "examples/simpleEncoding/exipe-test-nested-xsd.exi",
        "examples/simpleEncoding/exipe-test-types-xsd.exi"
    };
    const char** schemaFiles = defaultSchemas;
    unsigned int fileCount = (unsigned int)(sizeof(defaultSchemas) / sizeof(defaultSchemas[0]));
    if (argc > 1) {
        schemaFiles = (const char**)&argv[1];
        fileCount = (unsigned int)(argc - 1);
    }

    BinaryBuffer* buffers = (BinaryBuffer*)malloc(fileCount * sizeof(BinaryBuffer));
    if (buffers == NULL) {
        fprintf(stderr, "Out of memory\n");
        return EXIT_FAILURE;
    }
    TreeTable* treeT = NULL;
    unsigned int treeTCount = 0;
    SubstituteTable subsTbl = {0};
    EXIPSchema schema;
    EXIOptions opts;
    errorCode err = EXIP_UNEXPECTED_ERROR;

    // Schema files are encoded with Preserve.prefixes
    makeDefaultOpts(&opts);
    SET_PRESERVED(opts.preserve, PRESERVE_PREFIXES);

    for (unsigned int i = 0; i < fileCount; i++) {
        fprintf(stderr, "Loading schema: %s\n", schemaFiles[i]);
    }

    // Load schema files into buffers
    err = loadSchemaFiles(schemaFiles, fileCount, buffers);
    if (err != EXIP_OK) {
        fprintf(stderr, "Error loading schema files: %d\n", err);
        free(buffers);
        exit(EXIT_FAILURE);
    }

    fprintf(stderr, "Generating optimized TreeTable...\n");

    // Generate optimized TreeTable
    err = generateOptimizedTreeTable(buffers, fileCount, SCHEMA_FORMAT_XSD_EXI, &opts,
                                      &treeT, &treeTCount, &subsTbl, &schema, NULL);

    if (err != EXIP_OK) {
        fprintf(stderr, "Error generating TreeTable: %d\n", err);
        freeBinaryBuffers(buffers, fileCount);
        free(buffers);
        exit(EXIT_FAILURE);
    }

    fprintf(stderr, "Generated %u TreeTable(s), %zu namespaces\n", treeTCount, (size_t)schema.uriTable.count);

    int status = EXIT_SUCCESS;
    err = emitBindings(out, schemaFiles[0], treeT, treeTCount);
    if (err != EXIP_OK) {
        fprintf(stderr, "Error generating bindings: %d\n", err);
        status = EXIT_FAILURE;
    } else if (fflush(out) != 0 || ferror(out)) {
        fprintf(stderr, "Error writing output\n");
        status = EXIT_FAILURE;
    }

#if DEBUG_BINDING == ON
    // Print tree table structure for inspection (debug output only)
    fprintf(stderr, "\n=== Tree Table Structure ===\n");
    for (unsigned int i = 0; i < treeTCount; i++) {
        fprintf(stderr, "\n--- TreeTable %u (entries: %zu) ---\n", i, treeT[i].count);
        for (Index j = 0; j < treeT[i].count; j++) {
            fprintf(stderr, "\nEntry %zu:\n", j);
            printTreeEntry(&treeT[i].tree[j], 0, "");
        }
    }
    fprintf(stderr, "\n=== End Tree Table Structure ===\n\n");
#endif

    // Cleanup
    for (unsigned int i = 0; i < treeTCount; i++) {
        destroyTreeTable(&treeT[i]);
    }
    EXIP_MFREE(treeT);

    for (unsigned int i = 0; i < subsTbl.count; i++) {
        destroyDynArray(&subsTbl.head[i].dynArray);
    }
    destroyDynArray(&subsTbl.dynArray);

    destroySchema(&schema);
    freeBinaryBuffers(buffers, fileCount);
    free(buffers);

    if (status == EXIT_SUCCESS) {
        fprintf(stderr, "Done.\n");
    }

    return status;
}
