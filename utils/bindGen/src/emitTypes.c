/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions, located in LICENSE.txt     |
\===================================================================*/

/**
 * @file emitTypes.c
 * @brief Emits C type declarations (structs and optional wrappers) from the TreeTable
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dynamicArray.h"
#include "errorHandle.h"
#include "treeTableSchema.h"
#include "emitTypes.h"
#include "bindUtil.h"

#ifndef EXIPB_DEFAULT_STRING_SIZE
#define EXIPB_DEFAULT_STRING_SIZE 256
#endif

/* ---- Field classification ------------------------------------------ */

/** C kinds supported for simple (leaf) values */
typedef enum {
    CK_NONE = -1,
    CK_INT32, CK_INT64, CK_INT16, CK_INT8, CK_UINT32,
    CK_BOOL, CK_FLOAT, CK_DOUBLE, CK_DATETIME, CK_STRING,
    CK_BINARY,
    CK_COUNT,      /* number of kinds in kindTable */
    CK_ENUM         /* named enumeration, not in kindTable (see FieldInfo.enumType) */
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
    [CK_DATETIME] = {"dateTime",   "DateTime", "OptionalDateTime"},
    [CK_STRING] = {"string",       "char",     NULL},
    [CK_BINARY] = {"base64Binary", "Binary",   NULL}   /* value + len, value NULL = not present */
};

typedef struct {
    CKind kind;
    long maxLength;     /* -1 if there is no length facet */
    long minOccurs;     /* default 1; 0 means optional */
    long maxOccurs;     /* default 1; -1 means unbounded */
    const TreeTableEntry* enumType;  /* the named simpleType when kind is CK_ENUM */
} FieldInfo;

/** Values used when the schema does not specify them (XSD defaults) */
static const FieldInfo fieldDefaults = { CK_NONE, -1, 1, 1, NULL };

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

/** Sets *value from a minOccurs/maxOccurs attribute if it is present, "unbounded" means -1 */
static void readOccurs(const String* attr, long* value)
{
    long v;

    if (attr->str == NULL) return;   /* absent: keep the default */
    if (strIs(attr, "unbounded")) {
        *value = -1;
        return;
    }
    v = parseCount(attr);
    if (v >= 0) *value = v;
}

/** Resolves a simpleType entry to a C kind and string length facet */
static void resolveSimpleType(const TreeTableEntry* st, FieldInfo* fi, int depth)
{
    const TreeTableEntry* r = st->child.entry;

    if (r == NULL || r->element != ELEMENT_RESTRICTION || depth > 8) return;

    for (const TreeTableEntry* f = r->child.entry; f != NULL; f = f->next) {
        if (f->element == ELEMENT_ENUMERATION) {
            /* only a named simpleType can become a C enum type */
            if (st->attributePointers[ATTRIBUTE_NAME].str != NULL) {
                fi->kind = CK_ENUM;
                fi->enumType = st;
            } else {
                fi->kind = CK_NONE;
            }
            return;
        }
        if (f->element == ELEMENT_MAX_LENGTH || f->element == ELEMENT_LENGTH) {
            long v = parseCount(&f->attributePointers[ATTRIBUTE_VALUE]);
            if (v >= 0 && fi->maxLength < 0) fi->maxLength = v;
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

    *fi = fieldDefaults;
    if ((e->element != ELEMENT_ELEMENT && e->element != ELEMENT_ATTRIBUTE) ||
        e->attributePointers[ATTRIBUTE_NAME].str == NULL) {
        return 0;
    }
    if (e->element == ELEMENT_ATTRIBUTE) {
        /* an attribute is optional unless use="required" */
        fi->minOccurs = strIs(&e->attributePointers[ATTRIBUTE_USE], "required") ? 1 : 0;
    } else {
        readOccurs(&e->attributePointers[ATTRIBUTE_MIN_OCCURS], &fi->minOccurs);
        readOccurs(&e->attributePointers[ATTRIBUTE_MAX_OCCURS], &fi->maxOccurs);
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
    return fi->minOccurs == 0 && fi->maxOccurs == 1 &&
           fi->kind != CK_STRING && fi->kind != CK_BINARY;
}

static void emitIndent(FILE* out) { fprintf(out, "    "); }

/** Writes the C type of a field: a scalar type from kindTable or the enum's typedef name */
static void emitCType(FILE* out, const FieldInfo* fi)
{
    if (fi->kind == CK_ENUM) emitName(out, &fi->enumType->attributePointers[ATTRIBUTE_NAME]);
    else fprintf(out, "%s", kindTable[fi->kind].ctype);
}

/** Writes the name of the optional wrapper typedef for a field's scalar or enum type */
static void emitOptionalType(FILE* out, const FieldInfo* fi)
{
    if (fi->kind == CK_ENUM) {
        fprintf(out, "Optional_");
        emitName(out, &fi->enumType->attributePointers[ATTRIBUTE_NAME]);
    } else {
        fprintf(out, "%s", kindTable[fi->kind].optName);
    }
}

/** Emits one struct member. Returns 0 if the member is not supported yet. */
static int emitMember(FILE* out, const String* typeName, const TreeTableEntry* e)
{
    FieldInfo fi;
    const String* name = &e->attributePointers[ATTRIBUTE_NAME];
    int unbounded, array, optionalString;
    long size;

    if (!classifyField(e, &fi)) return 0;

    unbounded = (fi.maxOccurs < 0);
    array = (fi.maxOccurs != 1);
    optionalString = (fi.kind == CK_STRING && fi.minOccurs == 0 && !array);
    size = (fi.maxLength >= 0) ? fi.maxLength + 1 : EXIPB_DEFAULT_STRING_SIZE;

    if (fi.kind == CK_STRING && fi.maxLength < 0) {
        fprintf(stderr, "WARNING: %.*s.%.*s: no maxLength, defaulting to %d\n",
                (int)typeName->length, typeName->str, (int)name->length, name->str,
                EXIPB_DEFAULT_STRING_SIZE - 1);
    }

    emitIndent(out);
    if (array && unbounded) {
        if (fi.kind == CK_STRING) {
            fprintf(out, "char** ");
        } else {
            emitCType(out, &fi);
            fprintf(out, "* ");
        }
        emitName(out, name);
        fprintf(out, ";\n");
        emitIndent(out);
        fprintf(out, "size_t ");
        emitName(out, name);
        fprintf(out, "Count;\n");
    } else if (array) {
        emitCType(out, &fi);
        fprintf(out, " ");
        emitName(out, name);
        fprintf(out, "[%ld]", fi.maxOccurs);
        if (fi.kind == CK_STRING) fprintf(out, "[%ld]", size);
        fprintf(out, ";\n");
        emitIndent(out);
        fprintf(out, "size_t ");
        emitName(out, name);
        fprintf(out, "Count;\n");
    } else if (isOptionalScalar(&fi)) {
        emitOptionalType(out, &fi);
        fprintf(out, " ");
        emitName(out, name);
        fprintf(out, ";\n");
    } else if (fi.kind == CK_STRING) {
        fprintf(out, "char ");
        emitName(out, name);
        fprintf(out, "[%ld];%s\n", size, optionalString ? "  /* empty = not present */" : "");
    } else {
        emitCType(out, &fi);
        fprintf(out, " ");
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
    unsigned int usedMask;   /* kinds used by any member (collect mode) */
    unsigned int optMask;    /* optional wrappers used (collect mode) */
    const TreeTableEntry* enumType;  /* enum to look for in collect mode */
    int enumOptional;        /* set when a member uses enumType as an optional */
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
    if (!classifyField(member, &fi)) return;

    if (fi.kind != CK_ENUM) ctx->usedMask |= 1u << fi.kind;
    if (isOptionalScalar(&fi)) {
        if (fi.kind == CK_ENUM) {
            if (fi.enumType == ctx->enumType) ctx->enumOptional = 1;
        } else {
            ctx->optMask |= 1u << fi.kind;
        }
    }
}

/** Runs memberCollectFn over every member of every flat named complexType */
static void collectMembers(const TreeTable* tt, unsigned int count, MemberCtx* ctx)
{
    for (unsigned int i = 0; i < count; i++) {
        for (Index j = 0; j < tt[i].count; j++) {
            const TreeTableEntry* e = &tt[i].tree[j];
            if (e->element == ELEMENT_COMPLEX_TYPE && e->attributePointers[ATTRIBUTE_NAME].str != NULL &&
                isFlatComplexType(e)) {
                forEachMember(e, memberCollectFn, ctx);
            }
        }
    }
}

/** Emits a struct for a global complexType made of a flat sequence plus attributes */
void emitComplexType(FILE* out, const TreeTableEntry* ct)
{
    const String* name = &ct->attributePointers[ATTRIBUTE_NAME];
    MemberCtx ctx = {.out = out, .typeName = name};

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

/** Emits the DateTime type when any struct uses xs:dateTime, so it precedes the wrappers and structs */
void emitDateTimeType(FILE* out, const TreeTable* tt, unsigned int count)
{
    MemberCtx ctx = {.out = out};

    collectMembers(tt, count, &ctx);
    if (!(ctx.usedMask & (1u << CK_DATETIME))) return;

    fprintf(out,
        "/* xs:dateTime: a C struct tm plus fractional seconds and time zone */\n"
        "typedef struct {\n"
        "    struct tm dateTime;      /* year since 1900, month 0-11, day, hour, min, sec */\n"
        "    uint32_t fSecs;          /* fractional seconds value */\n"
        "    int8_t fSecsOffset;      /* fSecs is scaled by 10^-fSecsOffset (3 = ms, 6 = us, 9 = ns) */\n"
        "    int16_t TimeZone;        /* TZHours * 64 + TZMinutes */\n"
        "    uint8_t presenceMask;    /* TZONE_PRESENCE and/or FRACT_PRESENCE */\n"
        "} DateTime;\n\n"
        "#ifndef TZONE_PRESENCE\n"
        "#define TZONE_PRESENCE 0x01\n"
        "#endif\n"
        "#ifndef FRACT_PRESENCE\n"
        "#define FRACT_PRESENCE 0x02\n"
        "#endif\n\n");
}

/** Emits the Binary type when any struct uses xs:base64Binary, so it precedes the structs */
void emitBinaryType(FILE* out, const TreeTable* tt, unsigned int count)
{
    MemberCtx ctx = {.out = out};

    collectMembers(tt, count, &ctx);
    if (!(ctx.usedMask & (1u << CK_BINARY))) return;

    fprintf(out,
        "/* xs:base64Binary: the decoded bytes (value is NULL when not present) */\n"
        "typedef struct {\n"
        "    uint8_t* value;\n"
        "    size_t len;\n"
        "} Binary;\n\n");
}

/** Emits the Optional wrapper typedefs used by any struct, so they precede the structs */
void emitOptionalWrappers(FILE* out, const TreeTable* tt, unsigned int count)
{
    MemberCtx ctx = {.out = out};

    collectMembers(tt, count, &ctx);
    if (ctx.optMask == 0) return;

    fprintf(out, "/* Wrappers for optional values (strings use an empty string instead) */\n");
    for (int k = 0; k < CK_COUNT; k++) {
        if (ctx.optMask & (1u << k)) {
            fprintf(out, "typedef struct {\n    %s value;\n    bool exists;\n} %s;\n\n",
                    kindTable[k].ctype, kindTable[k].optName);
        }
    }
}

/** Returns non-zero if the entry is a named simpleType restricted by enumerations */
static int isEnumType(const TreeTableEntry* e)
{
    const TreeTableEntry* r = e->child.entry;

    if (e->element != ELEMENT_SIMPLE_TYPE || e->attributePointers[ATTRIBUTE_NAME].str == NULL) return 0;
    if (r == NULL || r->element != ELEMENT_RESTRICTION) return 0;
    for (const TreeTableEntry* f = r->child.entry; f != NULL; f = f->next) {
        if (f->element == ELEMENT_ENUMERATION) return 1;
    }
    return 0;
}

/** Returns non-zero if any flat complexType has an optional member of the given enum type */
static int enumUsedAsOptional(const TreeTable* tt, unsigned int count, const TreeTableEntry* en)
{
    MemberCtx ctx = {.enumType = en};

    collectMembers(tt, count, &ctx);
    return ctx.enumOptional;
}

/** Emits a C enum for each named enumeration simpleType, so they precede the structs */
void emitEnumTypes(FILE* out, const TreeTable* tt, unsigned int count)
{
    for (unsigned int i = 0; i < count; i++) {
        for (Index j = 0; j < tt[i].count; j++) {
            const TreeTableEntry* e = &tt[i].tree[j];
            const String* name = &e->attributePointers[ATTRIBUTE_NAME];
            const char* sep = "";

            if (!isEnumType(e)) continue;

            fprintf(out, "typedef enum {\n");
            for (const TreeTableEntry* f = e->child.entry->child.entry; f != NULL; f = f->next) {
                const String* value = &f->attributePointers[ATTRIBUTE_VALUE];
                if (f->element != ELEMENT_ENUMERATION) continue;
                fprintf(out, "%s    ", sep);
                emitName(out, value);
                sep = ",\n";
            }
            fprintf(out, "\n} ");
            emitName(out, name);
            fprintf(out, ";\n\n");

            if (enumUsedAsOptional(tt, count, e)) {
                fprintf(out, "typedef struct {\n    ");
                emitName(out, name);
                fprintf(out, " value;\n    bool exists;\n} Optional_");
                emitName(out, name);
                fprintf(out, ";\n\n");
            }
        }
    }
}
