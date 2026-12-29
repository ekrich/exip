/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions, located in LICENSE.txt     |
\===================================================================*/

/**
 * @file bindModel.c
 * @brief Builds the binding model from the linked TreeTables
 */

#include "bindModel.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bindUtil.h"
#include "errorHandle.h"
#include "treeTableSchema.h"

/** XSD built-in type names, indexed by XsdKind */
static const char* const xsdNames[XSD_BUILTIN_COUNT] = {
    [XSD_INT] = "int",
    [XSD_LONG] = "long",
    [XSD_SHORT] = "short",
    [XSD_BYTE] = "byte",
    [XSD_UNSIGNED_INT] = "unsignedInt",
    [XSD_BOOLEAN] = "boolean",
    [XSD_FLOAT] = "float",
    [XSD_DOUBLE] = "double",
    [XSD_DATETIME] = "dateTime",
    [XSD_STRING] = "string",
    [XSD_BASE64_BINARY] = "base64Binary"
};

/** Values used when the schema does not specify them (XSD defaults) */
static const BindField fieldDefaults = {
    .name = { NULL, 0 },
    .isAttribute = 0,
    .minOccurs = 1,
    .maxOccurs = 1,
    .kind = XSD_NONE,
    .maxLength = -1,
    .enumType = NULL,
    .complexType = NULL,
    .ignoredFacets = 0,
    .typeName = { NULL, 0 },
};

static XsdKind kindFromXsd(const String* xsdType)
{
    if (xsdType->str == NULL)
        return XSD_NONE;
    String t = localName(xsdType);
    for (int k = 0; k < XSD_BUILTIN_COUNT; k++) {
        if (strIs(&t, xsdNames[k]))
            return (XsdKind)k;
    }
    return XSD_NONE;
}

/** Parses an unsigned decimal; returns -1 if absent or not a number */
static long parseCount(const String* s)
{
    long v = 0;
    if (s->str == NULL || s->length == 0)
        return -1;
    for (Index i = 0; i < s->length; i++) {
        if (s->str[i] < '0' || s->str[i] > '9')
            return -1;
        v = v * 10 + (s->str[i] - '0');
    }
    return v;
}

/** Sets *value from a minOccurs/maxOccurs attribute if it is present, "unbounded" means -1 */
static void readOccurs(const String* attr, long* value)
{
    long v;

    if (attr->str == NULL)
        return; /* absent: keep the default */
    if (strIs(attr, "unbounded")) {
        *value = -1;
        return;
    }
    v = parseCount(attr);
    if (v >= 0)
        *value = v;
}

/** Returns non-zero if the entry is a named simpleType restricted by enumerations */
static int isEnumType(const TreeTableEntry* e)
{
    const TreeTableEntry* r = e->child.entry;

    if (e->element != ELEMENT_SIMPLE_TYPE || e->attributePointers[ATTRIBUTE_NAME].str == NULL)
        return 0;
    if (r == NULL || r->element != ELEMENT_RESTRICTION)
        return 0;
    for (const TreeTableEntry* f = r->child.entry; f != NULL; f = f->next) {
        if (f->element == ELEMENT_ENUMERATION)
            return 1;
    }
    return 0;
}

/** Returns the choice of a complexType, or NULL if it has none */
static const TreeTableEntry* findChoice(const TreeTableEntry* ct)
{
    for (const TreeTableEntry* c = ct->child.entry; c != NULL; c = c->next) {
        if (c->element == ELEMENT_CHOICE)
            return c;
    }
    return NULL;
}

/** A complexType is supported if it is made only of one sequence or one choice, plus attributes */
static int isFlatComplexType(const TreeTableEntry* ct)
{
    int groups = 0;

    for (const TreeTableEntry* c = ct->child.entry; c != NULL; c = c->next) {
        if (c->element == ELEMENT_SEQUENCE || c->element == ELEMENT_CHOICE)
            groups++;
        else if (c->element != ELEMENT_ATTRIBUTE)
            return 0;
    }
    return groups <= 1;
}

/** Returns the extension of a complexType whose only content is a simpleContent extension, else NULL */
static const TreeTableEntry* simpleContentExtension(const TreeTableEntry* ct)
{
    const TreeTableEntry* sc = ct->child.entry;

    if (sc == NULL || sc->element != ELEMENT_SIMPLE_CONTENT || sc->next != NULL)
        return NULL;
    if (sc->child.entry == NULL || sc->child.entry->element != ELEMENT_EXTENSION)
        return NULL;
    return sc->child.entry;
}

/** Finds the complexType a global entry defines and its name: a named complexType, or a
 *  global element with an inline complexType. Returns 0 if the entry defines none. */
static int typeSource(const TreeTableEntry* e, const TreeTableEntry** ct)
{
    if (e->element == ELEMENT_COMPLEX_TYPE && e->attributePointers[ATTRIBUTE_NAME].str != NULL) {
        *ct = e;
        return 1;
    }
    if (e->element == ELEMENT_ELEMENT && e->attributePointers[ATTRIBUTE_NAME].str != NULL && e->child.entry != NULL
        && e->child.entry->element == ELEMENT_COMPLEX_TYPE
        && e->child.entry->attributePointers[ATTRIBUTE_NAME].str == NULL) {
        *ct = e->child.entry;
        return 1;
    }
    return 0;
}

static const BindEnum* findEnum(const BindModel* model, const TreeTableEntry* src)
{
    for (Index i = 0; i < model->enumCount; i++) {
        if (model->enums[i].src == src)
            return &model->enums[i];
    }
    return NULL;
}

static const BindType* findType(const BindModel* model, const TreeTableEntry* ct)
{
    for (Index i = 0; i < model->typeCount; i++) {
        if (model->types[i].src == ct)
            return &model->types[i];
    }
    return NULL;
}

/** Returns non-zero for a facet the model does not carry yet */
static int isIgnoredFacet(ElemEnum e)
{
    return e == ELEMENT_MIN_LENGTH || e == ELEMENT_MIN_INCLUSIVE || e == ELEMENT_MAX_INCLUSIVE
        || e == ELEMENT_MIN_EXCLUSIVE || e == ELEMENT_MAX_EXCLUSIVE || e == ELEMENT_TOTAL_DIGITS
        || e == ELEMENT_FRACTION_DIGITS || e == ELEMENT_WHITE_SPACE || e == ELEMENT_PATTERN;
}

/** Resolves a simpleType entry to a kind, an enumeration or a string length facet */
static void resolveSimpleType(const BindModel* model, const TreeTableEntry* st, BindField* f, int depth)
{
    const TreeTableEntry* r = st->child.entry;

    if (r == NULL || r->element != ELEMENT_RESTRICTION || depth > 8)
        return;

    for (const TreeTableEntry* facet = r->child.entry; facet != NULL; facet = facet->next) {
        if (isIgnoredFacet(facet->element))
            f->ignoredFacets |= 1ULL << (unsigned)facet->element;
    }
    for (const TreeTableEntry* facet = r->child.entry; facet != NULL; facet = facet->next) {
        if (facet->element == ELEMENT_ENUMERATION) {
            /* only a named simpleType is a usable enumeration */
            f->enumType = findEnum(model, st);
            f->kind = (f->enumType != NULL) ? XSD_ENUM : XSD_NONE;
            return;
        }
        if (facet->element == ELEMENT_MAX_LENGTH || facet->element == ELEMENT_LENGTH) {
            long v = parseCount(&facet->attributePointers[ATTRIBUTE_VALUE]);
            if (v >= 0 && f->maxLength < 0)
                f->maxLength = v;
        }
    }
    f->kind = kindFromXsd(&r->attributePointers[ATTRIBUTE_BASE]);
    if (f->kind == XSD_NONE && r->supertype.entry != NULL && r->supertype.entry->element == ELEMENT_SIMPLE_TYPE) {
        resolveSimpleType(model, r->supertype.entry, f, depth + 1);
    }
}

/** Fills a field from an element or attribute entry (kind stays XSD_NONE if not supported) */
static void buildField(const BindModel* model, const TreeTableEntry* e, BindField* f)
{
    const TreeTableEntry* decl = e; /* the entry that declares the name and type */

    *f = fieldDefaults;
    f->isAttribute = (e->element == ELEMENT_ATTRIBUTE);
    if (e->element != ELEMENT_ELEMENT && e->element != ELEMENT_ATTRIBUTE)
        return;

    /* a ref= member takes its name and type from the global declaration it points to */
    if (e->attributePointers[ATTRIBUTE_NAME].str == NULL && e->child.entry != NULL
        && e->child.entry->element == e->element) {
        decl = e->child.entry;
    }
    f->name = decl->attributePointers[ATTRIBUTE_NAME];
    f->typeName = decl->attributePointers[ATTRIBUTE_TYPE];
    if (f->name.str == NULL)
        return;

    if (f->isAttribute) {
        /* an attribute is optional unless use="required" */
        f->minOccurs = strIs(&e->attributePointers[ATTRIBUTE_USE], "required") ? 1 : 0;
    } else {
        readOccurs(&e->attributePointers[ATTRIBUTE_MIN_OCCURS], &f->minOccurs);
        readOccurs(&e->attributePointers[ATTRIBUTE_MAX_OCCURS], &f->maxOccurs);
    }

    {
        const TreeTableEntry* link = decl->child.entry;

        if (link != NULL && link->element == ELEMENT_SIMPLE_TYPE) {
            resolveSimpleType(model, link, f, 0);
        } else if (link != NULL && link->element == ELEMENT_COMPLEX_TYPE) {
            f->complexType = findType(model, link);
            f->kind = (f->complexType != NULL) ? XSD_COMPLEX : XSD_NONE;
        } else {
            f->kind = kindFromXsd(&f->typeName);
        }
    }
}

/** Calls fn on each member of a supported complexType: for a flat type the sequence elements
 *  then the attributes, for simpleContent the extension's attributes */
static void forEachMember(const TreeTableEntry* ct,
    void (*fn)(const TreeTableEntry* member, void* ctx), void* ctx)
{
    const TreeTableEntry* ext = simpleContentExtension(ct);

    if (ext != NULL) {
        for (const TreeTableEntry* a = ext->child.entry; a != NULL; a = a->next) {
            if (a->element == ELEMENT_ATTRIBUTE)
                fn(a, ctx);
        }
        return;
    }
    for (const TreeTableEntry* c = ct->child.entry; c != NULL; c = c->next) {
        if (c->element == ELEMENT_SEQUENCE) {
            for (const TreeTableEntry* e = c->child.entry; e != NULL; e = e->next)
                fn(e, ctx);
        } else if (c->element == ELEMENT_ATTRIBUTE) {
            fn(c, ctx);
        }
    }
}

typedef struct {
    const BindModel* model;
    BindField* fields; /* NULL while counting */
    Index n;
} FieldCtx;

static void fieldFn(const TreeTableEntry* member, void* vctx)
{
    FieldCtx* ctx = (FieldCtx*)vctx;
    if (ctx->fields != NULL)
        buildField(ctx->model, member, &ctx->fields[ctx->n]);
    ctx->n++;
}

static errorCode buildEnums(BindModel* model, const TreeTable* tt, unsigned int count)
{
    Index n = 0;

    for (unsigned int i = 0; i < count; i++) {
        for (Index j = 0; j < tt[i].count; j++) {
            if (isEnumType(&tt[i].tree[j]))
                n++;
        }
    }
    if (n == 0)
        return EXIP_OK;
    model->enums = (BindEnum*)calloc(n, sizeof(BindEnum));
    if (model->enums == NULL)
        return EXIP_MEMORY_ALLOCATION_ERROR;

    for (unsigned int i = 0; i < count; i++) {
        for (Index j = 0; j < tt[i].count; j++) {
            const TreeTableEntry* e = &tt[i].tree[j];
            BindEnum* en;
            Index nv = 0;

            if (!isEnumType(e))
                continue;
            en = &model->enums[model->enumCount++];
            en->name = e->attributePointers[ATTRIBUTE_NAME];
            en->ns = tt[i].globalDefs.targetNs;
            en->src = e;
            for (const TreeTableEntry* f = e->child.entry->child.entry; f != NULL; f = f->next) {
                if (f->element == ELEMENT_ENUMERATION)
                    nv++;
            }
            en->values = (String*)calloc(nv, sizeof(String));
            if (en->values == NULL)
                return EXIP_MEMORY_ALLOCATION_ERROR;
            for (const TreeTableEntry* f = e->child.entry->child.entry; f != NULL; f = f->next) {
                if (f->element == ELEMENT_ENUMERATION) {
                    en->values[en->valueCount++] = f->attributePointers[ATTRIBUTE_VALUE];
                }
            }
        }
    }
    return EXIP_OK;
}

/** Fills the value field of a simpleContent type from its extension's base */
static void buildValue(const BindModel* model, const TreeTableEntry* ext, BindField* f)
{
    *f = fieldDefaults;
    f->typeName = ext->attributePointers[ATTRIBUTE_BASE];
    f->kind = kindFromXsd(&f->typeName);
    if (f->kind == XSD_NONE && ext->supertype.entry != NULL && ext->supertype.entry->element == ELEMENT_SIMPLE_TYPE) {
        resolveSimpleType(model, ext->supertype.entry, f, 0);
    }
}

static errorCode buildTypes(BindModel* model, const TreeTable* tt, unsigned int count)
{
    Index n = 0;
    const TreeTableEntry* ct;

    for (unsigned int i = 0; i < count; i++) {
        for (Index j = 0; j < tt[i].count; j++) {
            if (typeSource(&tt[i].tree[j], &ct))
                n++;
        }
    }
    if (n == 0)
        return EXIP_OK;
    model->types = (BindType*)calloc(n, sizeof(BindType));
    if (model->types == NULL)
        return EXIP_MEMORY_ALLOCATION_ERROR;

    /* first pass: every type exists before any field refers to one */
    for (unsigned int i = 0; i < count; i++) {
        for (Index j = 0; j < tt[i].count; j++) {
            const TreeTableEntry* e = &tt[i].tree[j];
            const TreeTableEntry* ext;
            BindType* t;

            if (!typeSource(e, &ct))
                continue;
            t = &model->types[model->typeCount++];
            t->name = e->attributePointers[ATTRIBUTE_NAME];
            t->ns = tt[i].globalDefs.targetNs;
            t->src = ct;
            ext = simpleContentExtension(ct);
            if (ext != NULL) {
                t->supported = 1;
                t->hasValue = 1;
                buildValue(model, ext, &t->value);
            } else {
                t->supported = isFlatComplexType(ct);
            }
            if (t->supported && findChoice(ct) != NULL) {
                const TreeTableEntry* ch = findChoice(ct);
                t->hasChoice = 1;
                t->choiceMin = 1;
                t->choiceMax = 1;
                readOccurs(&ch->attributePointers[ATTRIBUTE_MIN_OCCURS], &t->choiceMin);
                readOccurs(&ch->attributePointers[ATTRIBUTE_MAX_OCCURS], &t->choiceMax);
                if (t->choiceMax != 1)
                    t->supported = 0; /* a repeated choice is not supported yet */
            }
        }
    }

    /* second pass: the fields */
    for (Index i = 0; i < model->typeCount; i++) {
        BindType* t = &model->types[i];
        FieldCtx ctx = { .model = model };

        if (!t->supported)
            continue;
        forEachMember(t->src, fieldFn, &ctx); /* count */
        if (ctx.n > 0) {
            t->fields = (BindField*)calloc(ctx.n, sizeof(BindField));
            if (t->fields == NULL)
                return EXIP_MEMORY_ALLOCATION_ERROR;
            ctx.fields = t->fields;
            ctx.n = 0;
            forEachMember(t->src, fieldFn, &ctx); /* fill */
            t->fieldCount = ctx.n;
        }

        if (t->hasChoice) {
            const TreeTableEntry* ch = findChoice(t->src);
            Index nAlts = 0;
            for (const TreeTableEntry* a = ch->child.entry; a != NULL; a = a->next)
                nAlts++;
            if (nAlts == 0)
                continue;
            t->alts = (BindField*)calloc(nAlts, sizeof(BindField));
            if (t->alts == NULL)
                return EXIP_MEMORY_ALLOCATION_ERROR;
            for (const TreeTableEntry* a = ch->child.entry; a != NULL; a = a->next) {
                buildField(model, a, &t->alts[t->altCount++]);
            }
        }
    }
    return EXIP_OK;
}

errorCode bindModelBuild(BindModel* model, const TreeTable* tt, unsigned int count)
{
    errorCode err;

    memset(model, 0, sizeof(*model));
    err = buildEnums(model, tt, count); /* first: fields link to the enums */
    if (err == EXIP_OK)
        err = buildTypes(model, tt, count);
    if (err != EXIP_OK)
        bindModelFree(model);
    return err;
}

void bindModelFree(BindModel* model)
{
    for (Index i = 0; i < model->enumCount; i++)
        free(model->enums[i].values);
    for (Index i = 0; i < model->typeCount; i++) {
        free(model->types[i].fields);
        free(model->types[i].alts);
    }
    free(model->enums);
    free(model->types);
    memset(model, 0, sizeof(*model));
}
