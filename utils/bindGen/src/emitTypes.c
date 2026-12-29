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

#include "emitTypes.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bindModel.h"
#include "emitC.h"
#include "errorHandle.h"

/* ---- C types for the model's value kinds ---------------------------- */

static const struct {
    const char* ctype; /* C type */
    const char* optName; /* wrapper typedef name (not used for strings and binary) */
} kindTable[XSD_BUILTIN_COUNT] = {
    [XSD_INT] = { "int32_t", "OptionalInt32" },
    [XSD_LONG] = { "int64_t", "OptionalInt64" },
    [XSD_SHORT] = { "int16_t", "OptionalInt16" },
    [XSD_BYTE] = { "int8_t", "OptionalInt8" },
    [XSD_UNSIGNED_INT] = { "uint32_t", "OptionalUint32" },
    [XSD_BOOLEAN] = { "bool", "OptionalBool" },
    [XSD_FLOAT] = { "float", "OptionalFloat" },
    [XSD_DOUBLE] = { "double", "OptionalDouble" },
    [XSD_DATETIME] = { "DateTime", "OptionalDateTime" },
    [XSD_STRING] = { "char", NULL },
    [XSD_BASE64_BINARY] = { "Binary", NULL } /* value + len, value NULL = not present */
};

static int isOptionalScalar(const BindField* f)
{
    return f->minOccurs == 0 && f->maxOccurs == 1 && f->kind != XSD_STRING && f->kind != XSD_BASE64_BINARY;
}

/** The name of the enumeration or complexType a field uses (kind XSD_ENUM or XSD_COMPLEX) */
static const String* customTypeName(const BindField* f)
{
    return (f->kind == XSD_ENUM) ? &f->enumType->name : &f->complexType->name;
}

/** The C type of a field: a scalar type from kindTable or the typedef name of the enum or struct */
static const char* typeStr(Emit* e, const BindField* f)
{
    if (f->kind == XSD_ENUM || f->kind == XSD_COMPLEX)
        return cIdent(e, customTypeName(f));
    return kindTable[f->kind].ctype;
}

/** Writes a TODO comment (and a warning) for a member that is not supported yet */
static void emitTodo(Emit* e, const BindType* t, const BindField* f)
{
    const char* what = f->isAttribute ? "attribute" : "element";

    fprintf(stderr, "WARNING: %.*s: unsupported %s '%.*s' (type '%.*s')\n",
        (int)t->name.length, t->name.str, what,
        (int)(f->name.str != NULL ? f->name.length : 1), f->name.str != NULL ? f->name.str : "?",
        (int)(f->typeName.str != NULL ? f->typeName.length : 1),
        f->typeName.str != NULL ? f->typeName.str : "?");
    emitLine(e, "/* TODO unsupported %s '%s' (type '%s') */", what,
        f->name.str != NULL ? cRaw(e, &f->name) : "?",
        f->typeName.str != NULL ? cRaw(e, &f->typeName) : "?");
}

/** Warns about the facets the generator does not use yet, so a constraint is never dropped silently */
static void warnIgnoredFacets(const BindType* t, const BindField* f)
{
    for (unsigned int i = 0; i < 64; i++) {
        if (f->ignoredFacets & (1ULL << i)) {
            fprintf(stderr, "WARNING: %.*s.%.*s: facet '%s' is ignored\n",
                (int)t->name.length, t->name.str,
                (int)(f->name.str != NULL ? f->name.length : 1), f->name.str != NULL ? f->name.str : "?",
                elemStrings[i]);
        }
    }
}

/** Emits one struct member */
static void emitMember(Emit* e, const BindType* t, const BindField* f)
{
    int unbounded, array, pointerString;
    long size;

    /* a member whose type could not be emitted is a TODO, so the header stays valid C */
    if (f->kind == XSD_NONE || (f->kind == XSD_COMPLEX && !f->complexType->supported)) {
        emitTodo(e, t, f);
        return;
    }

    warnIgnoredFacets(t, f);
    unbounded = (f->maxOccurs < 0);
    array = (f->maxOccurs != 1);
    pointerString = (f->kind == XSD_STRING && f->maxLength < 0); /* no limit: a char* */
    size = f->maxLength + 1;

    if (array && unbounded) {
        fprintf(stderr, "WARNING: %.*s.%.*s: maxOccurs is unbounded, using a pointer and a count (needs heap memory)\n",
            (int)t->name.length, t->name.str, (int)f->name.length, f->name.str);
    }
    if (pointerString) {
        fprintf(stderr, "WARNING: %.*s.%.*s: no maxLength, using char* (no size limit)\n",
            (int)t->name.length, t->name.str, (int)f->name.length, f->name.str);
    }

    if (array && unbounded) {
        if (f->kind == XSD_STRING)
            emitLine(e, "char** %s;", cIdent(e, &f->name));
        else
            emitLine(e, "%s* %s;", typeStr(e, f), cIdent(e, &f->name));
        emitLine(e, "size_t %sCount;", cIdent(e, &f->name));
    } else if (array) {
        if (pointerString)
            emitLine(e, "%s* %s[%ld];", typeStr(e, f), cIdent(e, &f->name), f->maxOccurs);
        else if (f->kind == XSD_STRING)
            emitLine(e, "%s %s[%ld][%ld];", typeStr(e, f), cIdent(e, &f->name), f->maxOccurs, size);
        else
            emitLine(e, "%s %s[%ld];", typeStr(e, f), cIdent(e, &f->name), f->maxOccurs);
        emitLine(e, "size_t %sCount;", cIdent(e, &f->name));
    } else if (isOptionalScalar(f)) {
        if (f->kind == XSD_ENUM || f->kind == XSD_COMPLEX) {
            emitLine(e, "Optional_%s %s;", cPart(e, customTypeName(f)), cIdent(e, &f->name));
        } else {
            emitLine(e, "%s %s;", kindTable[f->kind].optName, cIdent(e, &f->name));
        }
    } else if (pointerString) {
        emitLine(e, "char* %s;%s", cIdent(e, &f->name), f->minOccurs == 0 ? " /* NULL = not present */" : "");
    } else if (f->kind == XSD_STRING) {
        emitLine(e, "char %s[%ld];%s", cIdent(e, &f->name), size,
            f->minOccurs == 0 ? " /* empty = not present */" : "");
    } else {
        emitLine(e, "%s %s;", typeStr(e, f), cIdent(e, &f->name));
    }
}

/** What the structs use: which kinds, which optional wrappers, which optional enums */
typedef struct {
    unsigned int usedMask; /* kinds used by any member, as a set of bits (1u << kind) */
    unsigned int optMask; /* kinds used as an optional wrapper */
} Usage;

/** The k-th member of a type that is written as a struct member or union member: the text value,
 *  then the fields, then the choice alternatives. *inChoice is set for an alternative. */
static const BindField* memberAt(const BindType* t, Index k, int* inChoice)
{
    *inChoice = 0;
    if (t->hasValue) {
        if (k == 0)
            return &t->value;
        k--;
    }
    if (k < t->fieldCount)
        return &t->fields[k];
    *inChoice = 1;
    return &t->alts[k - t->fieldCount];
}

static Index memberCount(const BindType* t)
{
    return (t->hasValue ? 1 : 0) + t->fieldCount + t->altCount;
}

static Usage collectUsage(const BindModel* model)
{
    Usage u = { 0, 0 };

    for (Index i = 0; i < model->typeCount; i++) {
        const BindType* t = &model->types[i];
        for (Index j = 0; j < memberCount(t); j++) {
            int inChoice;
            const BindField* f = memberAt(t, j, &inChoice);
            if (f->kind == XSD_NONE)
                continue;
            if (f->kind < XSD_BUILTIN_COUNT)
                u.usedMask |= 1u << f->kind;
            /* an alternative of a choice is either selected or not, so it is never wrapped */
            if (!inChoice && isOptionalScalar(f) && f->kind < XSD_BUILTIN_COUNT)
                u.optMask |= 1u << f->kind;
        }
    }
    return u;
}

/** Returns non-zero if any struct has an optional member of the given enum type */
static int enumUsedAsOptional(const BindModel* model, const BindEnum* en)
{
    for (Index i = 0; i < model->typeCount; i++) {
        const BindType* t = &model->types[i];
        for (Index j = 0; j < memberCount(t); j++) {
            int inChoice;
            const BindField* f = memberAt(t, j, &inChoice);
            if (!inChoice && f->kind == XSD_ENUM && f->enumType == en && isOptionalScalar(f))
                return 1;
        }
    }
    return 0;
}

/** Returns non-zero if any struct has an optional member of the given complexType */
static int typeUsedAsOptional(const BindModel* model, const BindType* ct)
{
    for (Index i = 0; i < model->typeCount; i++) {
        const BindType* t = &model->types[i];
        for (Index j = 0; j < memberCount(t); j++) {
            int inChoice;
            const BindField* f = memberAt(t, j, &inChoice);
            if (!inChoice && f->kind == XSD_COMPLEX && f->complexType == ct && isOptionalScalar(f))
                return 1;
        }
    }
    return 0;
}

/** Emits the wrapper struct for an optional value of a typedef'd type (an enum or a struct) */
static void emitOptionalOf(Emit* e, const String* name)
{
    emitOpen(e, "typedef struct {");
    emitLine(e, "%s value;", cIdent(e, name));
    emitLine(e, "bool exists;");
    emitClose(e, "} Optional_%s;", cPart(e, name));
    emitBlank(e);
}

/** Emits a struct for a complexType (a flat sequence plus attributes, or a simple value plus attributes) */
static void emitComplexType(Emit* e, const BindModel* model, const BindType* t)
{
    if (!t->supported) {
        fprintf(stderr,
            "WARNING: %.*s: skipping complexType (only a sequence or a choice, plus attributes, supported)\n",
            (int)t->name.length, t->name.str);
        emitLine(e, "/* TODO unsupported complexType '%s' */", cRaw(e, &t->name));
        emitBlank(e);
        return;
    }

    if (t->hasChoice) {
        /* the tag enum: none (nothing selected, the zero value) then one value per alternative */
        emitOpen(e, "typedef enum {");
        emitLine(e, "%s_none%s", cPart(e, &t->name), t->altCount > 0 ? "," : "");
        for (Index j = 0; j < t->altCount; j++) {
            emitLine(e, "%s_%s%s", cPart(e, &t->name), cPart(e, &t->alts[j].name),
                (j + 1 < t->altCount) ? "," : "");
        }
        emitClose(e, "} %sChoice;", cPart(e, &t->name));
        emitBlank(e);
    }

    emitOpen(e, "typedef struct {");
    if (t->hasValue) {
        BindField value = t->value;
        static char valueName[] = "value"; /* the text content of a simpleContent type */
        value.name.str = valueName;
        value.name.length = sizeof(valueName) - 1;
        emitMember(e, t, &value);
    }
    if (t->hasChoice) {
        emitLine(e, "%sChoice choiceType;%s", cPart(e, &t->name),
            t->choiceMin == 0 ? " /* none = choice not present */" : "");
        emitOpen(e, "union {");
        for (Index j = 0; j < t->altCount; j++) {
            BindField alt = t->alts[j];
            if (alt.kind != XSD_NONE && alt.maxOccurs != 1) {
                alt.kind = XSD_NONE; /* a repeated alternative is not supported yet */
            }
            alt.minOccurs = 1; /* a union member is either selected or not */
            emitMember(e, t, &alt);
        }
        emitClose(e, "} choice;");
    }
    for (Index j = 0; j < t->fieldCount; j++)
        emitMember(e, t, &t->fields[j]);
    emitClose(e, "} %s;", cIdent(e, &t->name));
    emitBlank(e);

    if (typeUsedAsOptional(model, t))
        emitOptionalOf(e, &t->name);
}

/** Emits a type after the types its members use, so each is declared before it is used.
 *  state: 0 = not visited, 1 = being emitted (a cycle), 2 = done */
static void emitTypeInOrder(Emit* e, const BindModel* model, const BindType* t, unsigned char* state)
{
    unsigned char* st = &state[t - model->types];

    if (*st != 0)
        return;
    *st = 1;
    for (Index j = 0; j < memberCount(t); j++) {
        int inChoice;
        const BindField* f = memberAt(t, j, &inChoice);
        if (f->kind != XSD_COMPLEX || !f->complexType->supported)
            continue;
        if (state[f->complexType - model->types] == 1) {
            fprintf(stderr, "WARNING: %.*s.%.*s: recursive type, not supported in C yet\n",
                (int)t->name.length, t->name.str, (int)f->name.length, f->name.str);
            continue;
        }
        emitTypeInOrder(e, model, f->complexType, state);
    }
    emitComplexType(e, model, t);
    *st = 2;
}

/** Emits a struct for every type, ordered so a type precedes the types that use it */
errorCode emitComplexTypes(Emit* e, const BindModel* model)
{
    unsigned char* state;

    if (model->typeCount == 0)
        return EXIP_OK;
    state = (unsigned char*)calloc(model->typeCount, 1);
    if (state == NULL)
        return EXIP_MEMORY_ALLOCATION_ERROR;
    for (Index i = 0; i < model->typeCount; i++)
        emitTypeInOrder(e, model, &model->types[i], state);
    free(state);
    return EXIP_OK;
}

/** Emits the DateTime type when any struct uses xs:dateTime, so it precedes the wrappers and structs */
void emitDateTimeType(Emit* e, const BindModel* model)
{
    if (!(collectUsage(model).usedMask & (1u << XSD_DATETIME)))
        return;

    emitLine(e, "/* xs:dateTime: a C struct tm plus fractional seconds and time zone */");
    emitOpen(e, "typedef struct {");
    emitLine(e, "struct tm dateTime; /* year since 1900, month 0-11, day, hour, min, sec */");
    emitLine(e, "uint32_t fSecs; /* fractional seconds value */");
    emitLine(e, "int8_t fSecsOffset; /* fSecs is scaled by 10^-fSecsOffset (3 = ms, 6 = us, 9 = ns) */");
    emitLine(e, "int16_t TimeZone; /* TZHours * 64 + TZMinutes */");
    emitLine(e, "uint8_t presenceMask; /* TZONE_PRESENCE and/or FRACT_PRESENCE */");
    emitClose(e, "} DateTime;");
    emitBlank(e);
    emitLine(e, "#ifndef TZONE_PRESENCE");
    emitLine(e, "#define TZONE_PRESENCE 0x01");
    emitLine(e, "#endif");
    emitLine(e, "#ifndef FRACT_PRESENCE");
    emitLine(e, "#define FRACT_PRESENCE 0x02");
    emitLine(e, "#endif");
    emitBlank(e);
}

/** Emits the Binary type when any struct uses xs:base64Binary, so it precedes the structs */
void emitBinaryType(Emit* e, const BindModel* model)
{
    if (!(collectUsage(model).usedMask & (1u << XSD_BASE64_BINARY)))
        return;

    emitLine(e, "/* xs:base64Binary: the decoded bytes (value is NULL when not present) */");
    emitOpen(e, "typedef struct {");
    emitLine(e, "uint8_t* value;");
    emitLine(e, "size_t len;");
    emitClose(e, "} Binary;");
    emitBlank(e);
}

/** Emits the Optional wrapper typedefs used by any struct, so they precede the structs */
void emitOptionalWrappers(Emit* e, const BindModel* model)
{
    Usage u = collectUsage(model);

    if (u.optMask == 0)
        return;

    emitLine(e, "/* Wrappers for optional values (strings and binary use an empty value or NULL instead) */");
    for (int k = 0; k < XSD_BUILTIN_COUNT; k++) {
        if (u.optMask & (1u << k)) {
            emitOpen(e, "typedef struct {");
            emitLine(e, "%s value;", kindTable[k].ctype);
            emitLine(e, "bool exists;");
            emitClose(e, "} %s;", kindTable[k].optName);
            emitBlank(e);
        }
    }
}

/** Emits a C enum for each named enumeration simpleType, so they precede the structs */
void emitEnumTypes(Emit* e, const BindModel* model)
{
    for (Index i = 0; i < model->enumCount; i++) {
        const BindEnum* en = &model->enums[i];

        emitOpen(e, "typedef enum {");
        for (Index v = 0; v < en->valueCount; v++) {
            emitLine(e, "%s%s", cIdent(e, &en->values[v]), (v + 1 < en->valueCount) ? "," : "");
        }
        emitClose(e, "} %s;", cIdent(e, &en->name));
        emitBlank(e);

        if (enumUsedAsOptional(model, en))
            emitOptionalOf(e, &en->name);
    }
}
