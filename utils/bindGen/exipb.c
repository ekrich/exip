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

/* ---- Field classification ------------------------------------------ */

/** C kinds supported for simple (leaf) values */
typedef enum {
    CK_NONE = -1,
    CK_INT32, CK_INT64, CK_INT16, CK_INT8, CK_UINT32,
    CK_BOOL, CK_FLOAT, CK_DOUBLE, CK_STRING,
    CK_COUNT
} CKind;

static const struct {
    const char* xsd;       /* XSD local type name */
    const char* ctype;     /* C type */
    const char* optName;   /* wrapper typedef name (not used for strings) */
} kindTable[CK_COUNT] = {
    [CK_INT32]  = {"int",          "int32_t",  "OptionalInt32"},
    [CK_INT64]  = {"long",         "int64_t",  "OptionalInt64"},
    [CK_INT16]  = {"short",        "int16_t",  "OptionalInt16"},
    [CK_INT8]   = {"byte",         "int8_t",   "OptionalInt8"},
    [CK_UINT32] = {"unsignedInt",  "uint32_t", "OptionalUint32"},
    [CK_BOOL]   = {"boolean",      "bool",     "OptionalBool"},
    [CK_FLOAT]  = {"float",        "float",    "OptionalFloat"},
    [CK_DOUBLE] = {"double",       "double",   "OptionalDouble"},
    [CK_STRING] = {"string",       "char",     NULL}
};

typedef struct {
    CKind kind;
    long maxLen;     /* string length facet, -1 if none */
    long minOcc;
    long maxOcc;     /* -1 means unbounded */
} FieldInfo;

static CKind kindFromXsd(const String* xsdType)
{
    if (xsdType->str == NULL) return CK_NONE;
    String t = localName(xsdType);
    for (int k = 0; k < CK_COUNT; k++) {
        if (strIs(&t, kindTable[k].xsd)) return (CKind)k;
    }
    return CK_NONE;
}

/** Parses an unsigned decimal; returns -1 if absent or not a number */
static long parseCount(const String* s)
{
    long v = 0;
    if (s->str == NULL || s->length == 0) return -1;
    for (Index i = 0; i < s->length; i++) {
        if (s->str[i] < '0' || s->str[i] > '9') return -1;
        v = v * 10 + (s->str[i] - '0');
    }
    return v;
}

/** Reads minOccurs/maxOccurs; absent means 1, "unbounded" means -1 */
static long occurs(const String* s)
{
    if (s->str == NULL) return 1;
    if (strIs(s, "unbounded")) return -1;
    long v = parseCount(s);
    return (v < 0) ? 1 : v;
}

/** Resolves a simpleType entry to a C kind and string length facet */
static void resolveSimpleType(const TreeTableEntry* st, FieldInfo* fi, int depth)
{
    const TreeTableEntry* r = st->child.entry;

    if (r == NULL || r->element != ELEMENT_RESTRICTION || depth > 8) return;

    for (const TreeTableEntry* f = r->child.entry; f != NULL; f = f->next) {
        if (f->element == ELEMENT_ENUMERATION) {  /* enums are not supported yet */
            fi->kind = CK_NONE;
            return;
        }
        if (f->element == ELEMENT_MAX_LENGTH || f->element == ELEMENT_LENGTH) {
            long v = parseCount(&f->attributePointers[ATTRIBUTE_VALUE]);
            if (v >= 0 && fi->maxLen < 0) fi->maxLen = v;
        }
    }
    fi->kind = kindFromXsd(&r->attributePointers[ATTRIBUTE_BASE]);
    if (fi->kind == CK_NONE && r->supertype.entry != NULL &&
        r->supertype.entry->element == ELEMENT_SIMPLE_TYPE) {
        resolveSimpleType(r->supertype.entry, fi, depth + 1);
    }
}

/** Classifies an element or attribute member. Returns 0 if not (yet) supported. */
static int classifyField(const TreeTableEntry* e, FieldInfo* fi)
{
    const TreeTableEntry* link = e->child.entry;

    fi->kind = CK_NONE;
    fi->maxLen = -1;
    if ((e->element != ELEMENT_ELEMENT && e->element != ELEMENT_ATTRIBUTE) ||
        e->attributePointers[ATTRIBUTE_NAME].str == NULL) {
        return 0;
    }
    if (e->element == ELEMENT_ATTRIBUTE) {
        fi->minOcc = strIs(&e->attributePointers[ATTRIBUTE_USE], "required") ? 1 : 0;
        fi->maxOcc = 1;
    } else {
        fi->minOcc = occurs(&e->attributePointers[ATTRIBUTE_MIN_OCCURS]);
        fi->maxOcc = occurs(&e->attributePointers[ATTRIBUTE_MAX_OCCURS]);
    }

    if (link != NULL && link->element == ELEMENT_SIMPLE_TYPE) {
        resolveSimpleType(link, fi, 0);
    } else if (link == NULL || link->element != ELEMENT_COMPLEX_TYPE) {
        fi->kind = kindFromXsd(&e->attributePointers[ATTRIBUTE_TYPE]);
    }
    return fi->kind != CK_NONE;
}

static int isOptionalScalar(const FieldInfo* fi)
{
    return fi->minOcc == 0 && fi->maxOcc == 1 && fi->kind != CK_STRING;
}

static void emitIndent(FILE* out) { fprintf(out, "    "); }

/** Emits one struct member. Returns 0 if the member is not supported yet. */
static int emitMember(FILE* out, const String* typeName, const TreeTableEntry* e)
{
    FieldInfo fi;
    const String* name = &e->attributePointers[ATTRIBUTE_NAME];
    int unbounded, array, optionalString;
    long size;

    if (!classifyField(e, &fi)) return 0;

    unbounded = (fi.maxOcc < 0);
    array = (fi.maxOcc != 1);
    optionalString = (fi.kind == CK_STRING && fi.minOcc == 0 && !array);
    size = (fi.maxLen >= 0) ? fi.maxLen + 1 : EXIPB_DEFAULT_STRING_SIZE;

    if (fi.kind == CK_STRING && fi.maxLen < 0) {
        fprintf(stderr, "WARNING: %.*s.%.*s: no maxLength, defaulting to %d\n",
                (int)typeName->length, typeName->str, (int)name->length, name->str,
                EXIPB_DEFAULT_STRING_SIZE - 1);
    }

    emitIndent(out);
    if (array && unbounded) {
        if (fi.kind == CK_STRING) fprintf(out, "char** ");
        else fprintf(out, "%s* ", kindTable[fi.kind].ctype);
        emitName(out, name);
        fprintf(out, ";\n");
        emitIndent(out);
        fprintf(out, "size_t ");
        emitName(out, name);
        fprintf(out, "Count;\n");
    } else if (array) {
        fprintf(out, "%s ", kindTable[fi.kind].ctype);
        emitName(out, name);
        fprintf(out, "[%ld]", fi.maxOcc);
        if (fi.kind == CK_STRING) fprintf(out, "[%ld]", size);
        fprintf(out, ";\n");
        emitIndent(out);
        fprintf(out, "size_t ");
        emitName(out, name);
        fprintf(out, "Count;\n");
    } else if (isOptionalScalar(&fi)) {
        fprintf(out, "%s ", kindTable[fi.kind].optName);
        emitName(out, name);
        fprintf(out, ";\n");
    } else if (fi.kind == CK_STRING) {
        fprintf(out, "char ");
        emitName(out, name);
        fprintf(out, "[%ld];%s\n", size, optionalString ? "  /* empty = not present */" : "");
    } else {
        fprintf(out, "%s ", kindTable[fi.kind].ctype);
        emitName(out, name);
        fprintf(out, ";\n");
    }
    return 1;
}

/** A complexType is supported if it is made only of a sequence and attributes */
static int isFlatComplexType(const TreeTableEntry* ct)
{
    for (const TreeTableEntry* c = ct->child.entry; c != NULL; c = c->next) {
        if (c->element != ELEMENT_SEQUENCE && c->element != ELEMENT_ATTRIBUTE) return 0;
    }
    return 1;
}

/** Calls fn on each member (sequence elements, then attributes) of a flat complexType */
static void forEachMember(const TreeTableEntry* ct,
                          void (*fn)(const TreeTableEntry* member, void* ctx), void* ctx)
{
    for (const TreeTableEntry* c = ct->child.entry; c != NULL; c = c->next) {
        if (c->element == ELEMENT_SEQUENCE) {
            for (const TreeTableEntry* e = c->child.entry; e != NULL; e = e->next) fn(e, ctx);
        } else if (c->element == ELEMENT_ATTRIBUTE) {
            fn(c, ctx);
        }
    }
}

typedef struct {
    FILE* out;
    const String* typeName;
    unsigned int optMask;    /* optional wrappers used (collect mode) */
} MemberCtx;

static void memberEmitFn(const TreeTableEntry* member, void* vctx)
{
    MemberCtx* ctx = (MemberCtx*)vctx;
    if (!emitMember(ctx->out, ctx->typeName, member)) {
        const String* mn = &member->attributePointers[ATTRIBUTE_NAME];
        const String* mt = &member->attributePointers[ATTRIBUTE_TYPE];
        const char* what = (member->element == ELEMENT_ATTRIBUTE) ? "attribute" : "element";
        int nl = (mn->str != NULL) ? (int)mn->length : 1;
        const char* ns = (mn->str != NULL) ? mn->str : "?";
        int tl = (mt->str != NULL) ? (int)mt->length : 1;
        const char* ts = (mt->str != NULL) ? mt->str : "?";
        fprintf(stderr, "WARNING: %.*s: unsupported %s '%.*s' (type '%.*s')\n",
                (int)ctx->typeName->length, ctx->typeName->str, what, nl, ns, tl, ts);
        fprintf(ctx->out, "    /* TODO unsupported %s '%.*s' (type '%.*s') */\n", what, nl, ns, tl, ts);
    }
}

static void memberCollectFn(const TreeTableEntry* member, void* vctx)
{
    MemberCtx* ctx = (MemberCtx*)vctx;
    FieldInfo fi;
    if (classifyField(member, &fi) && isOptionalScalar(&fi)) {
        ctx->optMask |= 1u << fi.kind;
    }
}

/** Emits a struct for a global complexType made of a flat sequence plus attributes */
static void emitComplexType(FILE* out, const TreeTableEntry* ct)
{
    const String* name = &ct->attributePointers[ATTRIBUTE_NAME];
    MemberCtx ctx = {out, name, 0};

    if (!isFlatComplexType(ct)) {
        fprintf(stderr, "WARNING: %.*s: skipping complexType (only sequences and attributes supported)\n",
                (int)name->length, name->str);
        fprintf(out, "/* TODO unsupported complexType '%.*s' */\n\n", (int)name->length, name->str);
        return;
    }

    fprintf(out, "typedef struct {\n");
    forEachMember(ct, memberEmitFn, &ctx);
    fprintf(out, "} ");
    emitName(out, name);
    fprintf(out, ";\n\n");
}

/** Emits the Optional wrapper typedefs used by any struct, so they precede the structs */
static void emitOptionalWrappers(FILE* out, const TreeTable* tt, unsigned int count)
{
    MemberCtx ctx = {out, NULL, 0};

    for (unsigned int i = 0; i < count; i++) {
        for (Index j = 0; j < tt[i].count; j++) {
            const TreeTableEntry* e = &tt[i].tree[j];
            if (e->element == ELEMENT_COMPLEX_TYPE && e->attributePointers[ATTRIBUTE_NAME].str != NULL &&
                isFlatComplexType(e)) {
                forEachMember(e, memberCollectFn, &ctx);
            }
        }
    }
    if (ctx.optMask == 0) return;

    fprintf(out, "/* Wrappers for optional values (strings use an empty string instead) */\n");
    for (int k = 0; k < CK_COUNT; k++) {
        if (ctx.optMask & (1u << k)) {
            fprintf(out, "typedef struct {\n    %s value;\n    bool exists;\n} %s;\n\n",
                    kindTable[k].ctype, kindTable[k].optName);
        }
    }
}

/* ---- Namespace and name constants ---------------------------------- */

/** Writes an upper-case C identifier fragment from a string: non-alphanumerics become '_' */
static void emitIdent(FILE* out, const char* str, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)str[i];
        if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 'a' + 'A');
        else if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) c = '_';
        fputc(c, out);
    }
}

/** Set of unique names, backed by EXIP's DynArray (layout per DynArray convention) */
typedef struct {
    DynArray dynArray;
    const String** names;
    Index count;
} NameSet;

static errorCode nameSetInit(NameSet* set)
{
    return createDynArray(&set->dynArray, sizeof(const String*), 32);
}

static void nameSetDestroy(NameSet* set)
{
    destroyDynArray(&set->dynArray);
}

/** Adds name to the set unless an equal one is already there (which is not an error) */
static errorCode nameSetAdd(NameSet* set, const String* name)
{
    Index id;
    for (Index i = 0; i < set->count; i++) {
        if (set->names[i]->length == name->length &&
            memcmp(set->names[i]->str, name->str, name->length) == 0) {
            return EXIP_OK;
        }
    }
    return addDynEntry(&set->dynArray, (void*)&name, &id);
}

/** Collects names of elements and attributes declared in this subtree.
 *  Entries with type= or ref= link to global definitions, which are visited
 *  from the top level, so their children are not followed here. */
static errorCode collectNames(const TreeTableEntry* e, NameSet* elems, NameSet* attrs)
{
    errorCode tmp_err_code = EXIP_OK;

    for (; e != NULL; e = e->next) {
        const String* name = &e->attributePointers[ATTRIBUTE_NAME];
        if (name->str != NULL) {
            if (e->element == ELEMENT_ELEMENT) TRY(nameSetAdd(elems, name));
            else if (e->element == ELEMENT_ATTRIBUTE) TRY(nameSetAdd(attrs, name));
        }
        if (e->attributePointers[ATTRIBUTE_TYPE].str == NULL &&
            e->attributePointers[ATTRIBUTE_REF].str == NULL) {
            TRY(collectNames(e->child.entry, elems, attrs));
        }
    }
    return EXIP_OK;
}

/** Collects the element and attribute names of all top-level entries and their subtrees */
static errorCode collectAllNames(const TreeTable* tt, unsigned int count, NameSet* elems, NameSet* attrs)
{
    errorCode tmp_err_code = EXIP_OK;

    for (unsigned int i = 0; i < count; i++) {
        for (Index j = 0; j < tt[i].count; j++) {
            const TreeTableEntry* e = &tt[i].tree[j];
            const String* name = &e->attributePointers[ATTRIBUTE_NAME];
            if (name->str != NULL) {
                if (e->element == ELEMENT_ELEMENT) TRY(nameSetAdd(elems, name));
                else if (e->element == ELEMENT_ATTRIBUTE) TRY(nameSetAdd(attrs, name));
            }
            if (e->attributePointers[ATTRIBUTE_TYPE].str == NULL &&
                e->attributePointers[ATTRIBUTE_REF].str == NULL) {
                TRY(collectNames(e->child.entry, elems, attrs));
            }
        }
    }
    return EXIP_OK;
}

static void emitStringConst(FILE* out, const char* prefix, const String* name)
{
    fprintf(out, "const String %s_", prefix);
    emitIdent(out, name->str, name->length);
    fprintf(out, "_STR = {\"%.*s\", %zu};\n", (int)name->length, name->str, (size_t)name->length);
}

/** Last path segment of a namespace URI, used to build the constant name */
static String nsSegment(const String* ns)
{
    String r = *ns;
    Index end = ns->length;
    while (end > 0 && ns->str[end - 1] == '/') end--;
    Index start = end;
    while (start > 0 && ns->str[start - 1] != '/' && ns->str[start - 1] != ':') start--;
    r.str = ns->str + start;
    r.length = end - start;
    return r;
}

static void emitNamespaceConsts(FILE* out, const TreeTable* tt, unsigned int count)
{
    fprintf(out, "/* Namespaces */\n");
    fprintf(out, "const String NS_EMPTY_STR = {NULL, 0};\n");
    for (unsigned int i = 0; i < count; i++) {
        const String* ns = &tt[i].globalDefs.targetNs;
        if (ns->str == NULL || ns->length == 0) continue;
        String seg = nsSegment(ns);
        fprintf(out, "const String NS_");
        if (seg.length > 0) {
            emitIdent(out, seg.str, seg.length);
        } else {
            fprintf(out, "%u", i);
        }
        fprintf(out, "_STR = {\"%.*s\", %zu};\n", (int)ns->length, ns->str, (size_t)ns->length);
    }
    fprintf(out, "\n");
}

static errorCode emitNameConsts(FILE* out, const TreeTable* tt, unsigned int count)
{
    NameSet elems;
    NameSet attrs;
    errorCode err = nameSetInit(&elems);

    if (err != EXIP_OK) return err;
    err = nameSetInit(&attrs);
    if (err != EXIP_OK) {
        nameSetDestroy(&elems);
        return err;
    }

    err = collectAllNames(tt, count, &elems, &attrs);
    if (err == EXIP_OK) {
        fprintf(out, "/* Element names */\n");
        for (Index i = 0; i < elems.count; i++) emitStringConst(out, "ELEM", elems.names[i]);
        fprintf(out, "\n/* Attribute names */\n");
        for (Index i = 0; i < attrs.count; i++) emitStringConst(out, "ATTR", attrs.names[i]);
        fprintf(out, "\n");
    }

    nameSetDestroy(&elems);
    nameSetDestroy(&attrs);
    return err;
}

static errorCode emitBindings(FILE* out, const TreeTable* tt, unsigned int count)
{
    errorCode tmp_err_code = EXIP_OK;

    fprintf(out, "#include <stddef.h>\n#include <stdint.h>\n#include <stdbool.h>\n\n");
    emitNamespaceConsts(out, tt, count);
    TRY(emitNameConsts(out, tt, count));
    emitOptionalWrappers(out, tt, count);
    for (unsigned int i = 0; i < count; i++) {
        for (Index j = 0; j < tt[i].count; j++) {
            const TreeTableEntry* e = &tt[i].tree[j];
            if (e->element == ELEMENT_COMPLEX_TYPE && e->attributePointers[ATTRIBUTE_NAME].str != NULL) {
                emitComplexType(out, e);
            }
        }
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
    err = emitBindings(out, treeT, treeTCount);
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
