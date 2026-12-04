/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions are located in LICENSE.txt  |
|            Copyright (C) 2024 - 2026, ekrich.org                   |
\===================================================================*/

/**
 * @file emitNames.c
 * @brief Emits namespace and element/attribute name constants from the TreeTable
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dynamicArray.h"
#include "errorHandle.h"
#include "treeTableSchema.h"
#include "emitNames.h"
#include "bindUtil.h"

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

void emitNamespaceConsts(FILE* out, const TreeTable* tt, unsigned int count)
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

errorCode emitNameConsts(FILE* out, const TreeTable* tt, unsigned int count)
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
