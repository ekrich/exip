/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions, located in LICENSE.txt     |
\===================================================================*/

/**
 * @file emitTypes.c
 * @brief Emits C type declarations (structs and optional wrappers) from the binding model
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "errorHandle.h"
#include "bindModel.h"
#include "emitTypes.h"
#include "bindUtil.h"

/* ---- C types for the model's value kinds ---------------------------- */

static const struct {
    const char* ctype;     /* C type */
    const char* optName;   /* wrapper typedef name (not used for strings and binary) */
} kindTable[XSD_BUILTIN_COUNT] = {
    [XSD_INT]    = {"int32_t",  "OptionalInt32"},
    [XSD_LONG]   = {"int64_t",  "OptionalInt64"},
    [XSD_SHORT]  = {"int16_t",  "OptionalInt16"},
    [XSD_BYTE]   = {"int8_t",   "OptionalInt8"},
    [XSD_UNSIGNED_INT] = {"uint32_t", "OptionalUint32"},
    [XSD_BOOLEAN]  = {"bool",   "OptionalBool"},
    [XSD_FLOAT]    = {"float",  "OptionalFloat"},
    [XSD_DOUBLE]   = {"double", "OptionalDouble"},
    [XSD_DATETIME] = {"DateTime", "OptionalDateTime"},
    [XSD_STRING]   = {"char",   NULL},
    [XSD_BASE64_BINARY] = {"Binary", NULL}   /* value + len, value NULL = not present */
};

static int isOptionalScalar(const BindField* f)
{
    return f->minOccurs == 0 && f->maxOccurs == 1 &&
           f->kind != XSD_STRING && f->kind != XSD_BASE64_BINARY;
}

static void emitIndent(FILE* out) { fprintf(out, "    "); }

/** Writes the C type of a field: a scalar type from kindTable or the enum's typedef name */
static void emitCType(FILE* out, const BindField* f)
{
    if (f->kind == XSD_ENUM) emitName(out, &f->enumType->name);
    else if (f->kind == XSD_COMPLEX) emitName(out, &f->complexType->name);
    else fprintf(out, "%s", kindTable[f->kind].ctype);
}

/** Writes the name of the optional wrapper typedef for a field's scalar or enum type */
static void emitOptionalType(FILE* out, const BindField* f)
{
    if (f->kind == XSD_ENUM || f->kind == XSD_COMPLEX) {
        fprintf(out, "Optional_");
        emitName(out, f->kind == XSD_ENUM ? &f->enumType->name : &f->complexType->name);
    } else {
        fprintf(out, "%s", kindTable[f->kind].optName);
    }
}

/** Emits one struct member */
static void emitMember(FILE* out, const BindType* t, const BindField* f)
{
    int unbounded, array, pointerString;
    long size;

    /* a member whose type could not be emitted is a TODO, so the header stays valid C */
    if (f->kind == XSD_NONE || (f->kind == XSD_COMPLEX && !f->complexType->supported)) {
        const char* what = f->isAttribute ? "attribute" : "element";
        int nl = (f->name.str != NULL) ? (int)f->name.length : 1;
        const char* ns = (f->name.str != NULL) ? f->name.str : "?";
        int tl = (f->typeName.str != NULL) ? (int)f->typeName.length : 1;
        const char* ts = (f->typeName.str != NULL) ? f->typeName.str : "?";
        fprintf(stderr, "WARNING: %.*s: unsupported %s '%.*s' (type '%.*s')\n",
                (int)t->name.length, t->name.str, what, nl, ns, tl, ts);
        fprintf(out, "    /* TODO unsupported %s '%.*s' (type '%.*s') */\n", what, nl, ns, tl, ts);
        return;
    }

    unbounded = (f->maxOccurs < 0);
    array = (f->maxOccurs != 1);
    pointerString = (f->kind == XSD_STRING && f->maxLength < 0);   /* no limit: a char* */
    size = f->maxLength + 1;

    if (pointerString) {
        fprintf(stderr, "WARNING: %.*s.%.*s: no maxLength, using char* (no size limit)\n",
                (int)t->name.length, t->name.str, (int)f->name.length, f->name.str);
    }

    emitIndent(out);
    if (array && unbounded) {
        if (f->kind == XSD_STRING) {
            fprintf(out, "char** ");
        } else {
            emitCType(out, f);
            fprintf(out, "* ");
        }
        emitName(out, &f->name);
        fprintf(out, ";\n");
        emitIndent(out);
        fprintf(out, "size_t ");
        emitName(out, &f->name);
        fprintf(out, "Count;\n");
    } else if (array) {
        emitCType(out, f);
        fprintf(out, "%s", pointerString ? "* " : " ");
        emitName(out, &f->name);
        fprintf(out, "[%ld]", f->maxOccurs);
        if (f->kind == XSD_STRING && !pointerString) fprintf(out, "[%ld]", size);
        fprintf(out, ";\n");
        emitIndent(out);
        fprintf(out, "size_t ");
        emitName(out, &f->name);
        fprintf(out, "Count;\n");
    } else if (isOptionalScalar(f)) {
        emitOptionalType(out, f);
        fprintf(out, " ");
        emitName(out, &f->name);
        fprintf(out, ";\n");
    } else if (pointerString) {
        fprintf(out, "char* ");
        emitName(out, &f->name);
        fprintf(out, ";%s\n", f->minOccurs == 0 ? "  /* NULL = not present */" : "");
    } else if (f->kind == XSD_STRING) {
        fprintf(out, "char ");
        emitName(out, &f->name);
        fprintf(out, "[%ld];%s\n", size, f->minOccurs == 0 ? "  /* empty = not present */" : "");
    } else {
        emitCType(out, f);
        fprintf(out, " ");
        emitName(out, &f->name);
        fprintf(out, ";\n");
    }
}

/** What the structs use: which kinds, which optional wrappers, which optional enums */
typedef struct {
    unsigned int usedMask;   /* kinds used by any member, as a set of bits (1u << kind) */
    unsigned int optMask;    /* kinds used as an optional wrapper */
} Usage;

static Usage collectUsage(const BindModel* model)
{
    Usage u = {0, 0};

    for (Index i = 0; i < model->typeCount; i++) {
        const BindType* t = &model->types[i];
        for (Index j = 0; j < t->fieldCount + (t->hasValue ? 1 : 0); j++) {
            const BindField* f = (j < t->fieldCount) ? &t->fields[j] : &t->value;
            if (f->kind == XSD_NONE) continue;
            if (f->kind < XSD_BUILTIN_COUNT) u.usedMask |= 1u << f->kind;
            if (isOptionalScalar(f) && f->kind < XSD_BUILTIN_COUNT) u.optMask |= 1u << f->kind;
        }
    }
    return u;
}

/** Returns non-zero if any struct has an optional member of the given enum type */
static int enumUsedAsOptional(const BindModel* model, const BindEnum* en)
{
    for (Index i = 0; i < model->typeCount; i++) {
        const BindType* t = &model->types[i];
        for (Index j = 0; j < t->fieldCount + (t->hasValue ? 1 : 0); j++) {
            const BindField* f = (j < t->fieldCount) ? &t->fields[j] : &t->value;
            if (f->kind == XSD_ENUM && f->enumType == en && isOptionalScalar(f)) return 1;
        }
    }
    return 0;
}

/** Returns non-zero if any struct has an optional member of the given complexType */
static int typeUsedAsOptional(const BindModel* model, const BindType* ct)
{
    for (Index i = 0; i < model->typeCount; i++) {
        const BindType* t = &model->types[i];
        for (Index j = 0; j < t->fieldCount; j++) {
            const BindField* f = &t->fields[j];
            if (f->kind == XSD_COMPLEX && f->complexType == ct && isOptionalScalar(f)) return 1;
        }
    }
    return 0;
}

/** Emits a struct for a complexType (a flat sequence plus attributes, or a simple value plus attributes) */
static void emitComplexType(FILE* out, const BindModel* model, const BindType* t)
{
    if (!t->supported) {
        fprintf(stderr, "WARNING: %.*s: skipping complexType (only sequences and attributes supported)\n",
                (int)t->name.length, t->name.str);
        fprintf(out, "/* TODO unsupported complexType '%.*s' */\n\n", (int)t->name.length, t->name.str);
        return;
    }

    fprintf(out, "typedef struct {\n");
    if (t->hasValue) {
        BindField value = t->value;
        static char valueName[] = "value";   /* the text content of a simpleContent type */
        value.name.str = valueName;
        value.name.length = sizeof(valueName) - 1;
        emitMember(out, t, &value);
    }
    for (Index j = 0; j < t->fieldCount; j++) emitMember(out, t, &t->fields[j]);
    fprintf(out, "} ");
    emitName(out, &t->name);
    fprintf(out, ";\n\n");

    if (typeUsedAsOptional(model, t)) {
        fprintf(out, "typedef struct {\n    ");
        emitName(out, &t->name);
        fprintf(out, " value;\n    bool exists;\n} Optional_");
        emitName(out, &t->name);
        fprintf(out, ";\n\n");
    }
}

/** Emits a type after the types its members use, so each is declared before it is used.
 *  state: 0 = not visited, 1 = being emitted (a cycle), 2 = done */
static void emitTypeInOrder(FILE* out, const BindModel* model, const BindType* t, unsigned char* state)
{
    unsigned char* st = &state[t - model->types];

    if (*st != 0) return;
    *st = 1;
    for (Index j = 0; j < t->fieldCount; j++) {
        const BindField* f = &t->fields[j];
        if (f->kind != XSD_COMPLEX || !f->complexType->supported) continue;
        if (state[f->complexType - model->types] == 1) {
            fprintf(stderr, "WARNING: %.*s.%.*s: recursive type, not supported in C yet\n",
                    (int)t->name.length, t->name.str, (int)f->name.length, f->name.str);
            continue;
        }
        emitTypeInOrder(out, model, f->complexType, state);
    }
    emitComplexType(out, model, t);
    *st = 2;
}

/** Emits a struct for every type, ordered so a type precedes the types that use it */
errorCode emitComplexTypes(FILE* out, const BindModel* model)
{
    unsigned char* state;

    if (model->typeCount == 0) return EXIP_OK;
    state = (unsigned char*)calloc(model->typeCount, 1);
    if (state == NULL) return EXIP_MEMORY_ALLOCATION_ERROR;
    for (Index i = 0; i < model->typeCount; i++) emitTypeInOrder(out, model, &model->types[i], state);
    free(state);
    return EXIP_OK;
}

/** Emits the DateTime type when any struct uses xs:dateTime, so it precedes the wrappers and structs */
void emitDateTimeType(FILE* out, const BindModel* model)
{
    if (!(collectUsage(model).usedMask & (1u << XSD_DATETIME))) return;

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
void emitBinaryType(FILE* out, const BindModel* model)
{
    if (!(collectUsage(model).usedMask & (1u << XSD_BASE64_BINARY))) return;

    fprintf(out,
        "/* xs:base64Binary: the decoded bytes (value is NULL when not present) */\n"
        "typedef struct {\n"
        "    uint8_t* value;\n"
        "    size_t len;\n"
        "} Binary;\n\n");
}

/** Emits the Optional wrapper typedefs used by any struct, so they precede the structs */
void emitOptionalWrappers(FILE* out, const BindModel* model)
{
    Usage u = collectUsage(model);

    if (u.optMask == 0) return;

    fprintf(out, "/* Wrappers for optional values (strings and binary use an empty value or NULL instead) */\n");
    for (int k = 0; k < XSD_BUILTIN_COUNT; k++) {
        if (u.optMask & (1u << k)) {
            fprintf(out, "typedef struct {\n    %s value;\n    bool exists;\n} %s;\n\n",
                    kindTable[k].ctype, kindTable[k].optName);
        }
    }
}

/** Emits a C enum for each named enumeration simpleType, so they precede the structs */
void emitEnumTypes(FILE* out, const BindModel* model)
{
    for (Index i = 0; i < model->enumCount; i++) {
        const BindEnum* en = &model->enums[i];
        const char* sep = "";

        fprintf(out, "typedef enum {\n");
        for (Index v = 0; v < en->valueCount; v++) {
            fprintf(out, "%s    ", sep);
            emitName(out, &en->values[v]);
            sep = ",\n";
        }
        fprintf(out, "\n} ");
        emitName(out, &en->name);
        fprintf(out, ";\n\n");

        if (enumUsedAsOptional(model, en)) {
            fprintf(out, "typedef struct {\n    ");
            emitName(out, &en->name);
            fprintf(out, " value;\n    bool exists;\n} Optional_");
            emitName(out, &en->name);
            fprintf(out, ";\n\n");
        }
    }
}
