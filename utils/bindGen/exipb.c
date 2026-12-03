/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions are located in LICENSE.txt  |
|            Copyright (C) 2024 - 2026, ekrich.org                   |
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
#include "memManagement.h"
#include "dynamicArray.h"
#include "stringManipulate.h"
#include "errorHandle.h"

#ifndef EXIPB_DEFAULT_STRING_SIZE
#define EXIPB_DEFAULT_STRING_SIZE 256
#endif

#if DEBUG_BINDING == ON
// Simple tree printer for development (doesn't use DEBUG_MSG)
static void printTreeEntry(TreeTableEntry* entry, int depth, const char* prefix)
{
    if (entry == NULL) return;

    // Print indentation
    for (int i = 0; i < depth; i++) {
        printf("  ");
    }

    // Print prefix and element type
    printf("%s[%s]", prefix, elemStrings[entry->element]);

    // Print all relevant attributes
    if (entry->attributePointers[ATTRIBUTE_NAME].str != NULL) {
        printf(" name=\"");
        printString(&entry->attributePointers[ATTRIBUTE_NAME]);
        printf("\"");
    }
    if (entry->attributePointers[ATTRIBUTE_TYPE].str != NULL) {
        printf(" type=\"");
        printString(&entry->attributePointers[ATTRIBUTE_TYPE]);
        printf("\"");
    }
    if (entry->attributePointers[ATTRIBUTE_REF].str != NULL) {
        printf(" ref=\"");
        printString(&entry->attributePointers[ATTRIBUTE_REF]);
        printf("\"");
    }
    if (entry->attributePointers[ATTRIBUTE_BASE].str != NULL) {
        printf(" base=\"");
        printString(&entry->attributePointers[ATTRIBUTE_BASE]);
        printf("\"");
    }
    if (entry->attributePointers[ATTRIBUTE_MIN_OCCURS].str != NULL) {
        printf(" minOccurs=\"");
        printString(&entry->attributePointers[ATTRIBUTE_MIN_OCCURS]);
        printf("\"");
    }
    if (entry->attributePointers[ATTRIBUTE_MAX_OCCURS].str != NULL) {
        printf(" maxOccurs=\"");
        printString(&entry->attributePointers[ATTRIBUTE_MAX_OCCURS]);
        printf("\"");
    }
    if (entry->attributePointers[ATTRIBUTE_USE].str != NULL) {
        printf(" use=\"");
        printString(&entry->attributePointers[ATTRIBUTE_USE]);
        printf("\"");
    }
    if (entry->attributePointers[ATTRIBUTE_NILLABLE].str != NULL) {
        printf(" nillable=\"");
        printString(&entry->attributePointers[ATTRIBUTE_NILLABLE]);
        printf("\"");
    }
    if (entry->attributePointers[ATTRIBUTE_FORM].str != NULL) {
        printf(" form=\"");
        printString(&entry->attributePointers[ATTRIBUTE_FORM]);
        printf("\"");
    }
    if (entry->attributePointers[ATTRIBUTE_NAMESPACE].str != NULL) {
        printf(" namespace=\"");
        printString(&entry->attributePointers[ATTRIBUTE_NAMESPACE]);
        printf("\"");
    }
    if (entry->attributePointers[ATTRIBUTE_MIXED].str != NULL) {
        printf(" mixed=\"");
        printString(&entry->attributePointers[ATTRIBUTE_MIXED]);
        printf("\"");
    }
    if (entry->attributePointers[ATTRIBUTE_ABSTRACT].str != NULL) {
        printf(" abstract=\"");
        printString(&entry->attributePointers[ATTRIBUTE_ABSTRACT]);
        printf("\"");
    }
    if (entry->attributePointers[ATTRIBUTE_SUBSTITUTION_GROUP].str != NULL) {
        printf(" substitutionGroup=\"");
        printString(&entry->attributePointers[ATTRIBUTE_SUBSTITUTION_GROUP]);
        printf("\"");
    }
    if (entry->attributePointers[ATTRIBUTE_VALUE].str != NULL) {
        printf(" value=\"");
        printString(&entry->attributePointers[ATTRIBUTE_VALUE]);
        printf("\"");
    }
    if (entry->attributePointers[ATTRIBUTE_ITEM_TYPE].str != NULL) {
        printf(" itemType=\"");
        printString(&entry->attributePointers[ATTRIBUTE_ITEM_TYPE]);
        printf("\"");
    }
    if (entry->attributePointers[ATTRIBUTE_MEMBER_TYPES].str != NULL) {
        printf(" memberTypes=\"");
        printString(&entry->attributePointers[ATTRIBUTE_MEMBER_TYPES]);
        printf("\"");
    }
    if (entry->attributePointers[ATTRIBUTE_PROC_CONTENTS].str != NULL) {
        printf(" processContents=\"");
        printString(&entry->attributePointers[ATTRIBUTE_PROC_CONTENTS]);
        printf("\"");
    }
    printf("\n");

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

/** Returns the part of an XSD type name after the namespace prefix, e.g. "xs:int" -> "int" */
static String localName(const String* s)
{
    String r = *s;
    for (Index i = 0; i < s->length; i++) {
        if (s->str[i] == ':') {
            r.str = s->str + i + 1;
            r.length = s->length - i - 1;
            break;
        }
    }
    return r;
}

static int strIs(const String* s, const char* lit)
{
    size_t n = strlen(lit);
    return s->length == n && memcmp(s->str, lit, n) == 0;
}

static void emitName(FILE* out, const String* s)
{
    fprintf(out, "%.*s", (int)s->length, s->str);
}

/** Maps an XSD built-in type to a C declaration prefix/suffix. Returns 0 if unsupported. */
static int emitFieldDecl(FILE* out, const String* xsdType, const String* name)
{
    String t = localName(xsdType);
    const char* ctype = NULL;

    if (strIs(&t, "int"))                 ctype = "int32_t";
    else if (strIs(&t, "long"))           ctype = "int64_t";
    else if (strIs(&t, "short"))          ctype = "int16_t";
    else if (strIs(&t, "byte"))           ctype = "int8_t";
    else if (strIs(&t, "unsignedInt"))    ctype = "uint32_t";
    else if (strIs(&t, "boolean"))        ctype = "bool";
    else if (strIs(&t, "float"))          ctype = "float";
    else if (strIs(&t, "double"))         ctype = "double";

    if (ctype != NULL) {
        fprintf(out, "    %s ", ctype);
        emitName(out, name);
        fprintf(out, ";\n");
        return 1;
    }
    if (strIs(&t, "string")) {
        /* TODO: use maxLength facet; default per vision doc */
        fprintf(out, "    char ");
        emitName(out, name);
        fprintf(out, "[%d];\n", EXIPB_DEFAULT_STRING_SIZE);
        return 1;
    }
    return 0;
}

/** Emits a struct for a global complexType made of a flat sequence of simple elements */
static void emitComplexType(FILE* out, const TreeTableEntry* ct)
{
    const String* name = &ct->attributePointers[ATTRIBUTE_NAME];
    const TreeTableEntry* seq = ct->child.entry;

    if (seq == NULL || seq->element != ELEMENT_SEQUENCE) {
        fprintf(stderr, "WARNING: skipping complexType '%.*s' (only sequences supported)\n",
                (int)name->length, name->str);
        return;
    }

    fprintf(out, "typedef struct {\n");
    for (const TreeTableEntry* e = seq->child.entry; e != NULL; e = e->next) {
        const String* ename = &e->attributePointers[ATTRIBUTE_NAME];
        const String* etype = &e->attributePointers[ATTRIBUTE_TYPE];
        if (e->element != ELEMENT_ELEMENT || ename->str == NULL || etype->str == NULL ||
            !emitFieldDecl(out, etype, ename)) {
            fprintf(stderr, "WARNING: unsupported member in '%.*s'\n", (int)name->length, name->str);
        }
    }
    fprintf(out, "} ");
    emitName(out, name);
    fprintf(out, ";\n\n");
}

static void emitBindings(FILE* out, const TreeTable* tt, unsigned int count)
{
    fprintf(out, "#include <stdint.h>\n#include <stdbool.h>\n\n");
    for (unsigned int i = 0; i < count; i++) {
        for (Index j = 0; j < tt[i].count; j++) {
            const TreeTableEntry* e = &tt[i].tree[j];
            if (e->element == ELEMENT_COMPLEX_TYPE && e->attributePointers[ATTRIBUTE_NAME].str != NULL) {
                emitComplexType(out, e);
            }
        }
    }
}

static void printUsage(FILE* f)
{
    fprintf(f,
        "exipb - EXI Binding Generator\n"
        "\n"
        "Usage: exipb [--help] [schema.xsd.exi]\n"
        "\n"
        "Generates C bindings from an EXI-encoded XSD schema (encoded with\n"
        "preserve prefixes). Generated code is written to stdout; progress,\n"
        "warnings and errors are written to stderr.\n"
        "\n"
        "Options:\n"
        "  -h, --help   Print this help message and exit\n"
        "\n"
        "If no schema is given, examples/simpleDecoding/exipd-test-xsd.exi is used\n"
        "(run from the repository root).\n"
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

    // Hardcoded test with example schema
    const char* schemaFiles[] = {
        (argc > 1) ? argv[1] : "examples/simpleDecoding/exipd-test-xsd.exi"
    };
    const unsigned int fileCount = 1;

    BinaryBuffer buffers[1];
    TreeTable* treeT = NULL;
    unsigned int treeTCount = 0;
    SubstituteTable subsTbl = {0};
    EXIPSchema schema;
    EXIOptions opts;
    errorCode err = EXIP_UNEXPECTED_ERROR;

    // Schema files are encoded with Preserve.prefixes
    makeDefaultOpts(&opts);
    SET_PRESERVED(opts.preserve, PRESERVE_PREFIXES);

    fprintf(stderr, "Loading schema: %s\n", schemaFiles[0]);

    // Load schema files into buffers
    err = loadSchemaFiles(schemaFiles, fileCount, buffers);
    if (err != EXIP_OK) {
        fprintf(stderr, "Error loading schema files: %d\n", err);
        exit(EXIT_FAILURE);
    }

    fprintf(stderr, "Generating optimized TreeTable...\n");

    // Generate optimized TreeTable
    err = generateOptimizedTreeTable(buffers, fileCount, SCHEMA_FORMAT_XSD_EXI, &opts,
                                      &treeT, &treeTCount, &subsTbl, &schema, NULL);

    if (err != EXIP_OK) {
        fprintf(stderr, "Error generating TreeTable: %d\n", err);
        freeBinaryBuffers(buffers, fileCount);
        exit(EXIT_FAILURE);
    }

    fprintf(stderr, "Generated %u TreeTable(s), %zu namespaces\n", treeTCount, (size_t)schema.uriTable.count);

    emitBindings(out, treeT, treeTCount);

#if DEBUG_BINDING == ON
    // Print tree table structure for inspection (debug output only)
    DEBUG_MSG(INFO, DEBUG_BINDING, ("\n=== Tree Table Structure ===\n"));
    for (unsigned int i = 0; i < treeTCount; i++) {
        DEBUG_MSG(INFO, DEBUG_BINDING, ("\n--- TreeTable %u (entries: %zu) ---\n", i, treeT[i].count));
        for (Index j = 0; j < treeT[i].count; j++) {
            DEBUG_MSG(INFO, DEBUG_BINDING, ("\nEntry %zu:\n", j));
            printTreeEntry(&treeT[i].tree[j], 0, "");
        }
    }
    DEBUG_MSG(INFO, DEBUG_BINDING, ("\n=== End Tree Table Structure ===\n\n"));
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

    fprintf(stderr, "Done.\n");

    return EXIT_SUCCESS;
}
