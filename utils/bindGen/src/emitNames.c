/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions, located in LICENSE.txt     |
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
#include "emitC.h"

/* ---- Namespace and name constants ---------------------------------- */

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

static void emitStringConst(Emit* e, const char* prefix, const String* name)
{
    emitLine(e, "static const String %s_%s_STR = {\"%s\", %zu};", prefix, cUpper(e, name), cRaw(e, name),
             (size_t)name->length);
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

/** True if a TreeTable before index i has the same target namespace (several schema files share
 *  one namespace when they include each other). targetNsId is the namespace's index in the
 *  schema's URI table, which holds each namespace once, so equal ids mean the same namespace */
static bool namespaceSeenBefore(const TreeTable* tt, unsigned int i)
{
    for (unsigned int j = 0; j < i; j++) {
        if (tt[j].globalDefs.targetNsId == tt[i].globalDefs.targetNsId) {
            return true;
        }
    }
    return false;
}

void emitNamespaceConsts(Emit* e, const TreeTable* tt, unsigned int count)
{
    emitLine(e, "/* Namespaces */");
    emitLine(e, "static const String NS_EMPTY_STR = {NULL, 0};");
    for (unsigned int i = 0; i < count; i++) {
        const String* ns = &tt[i].globalDefs.targetNs;
        if (ns->str == NULL || ns->length == 0) continue;
        if (namespaceSeenBefore(tt, i)) continue;
        String seg = nsSegment(ns);
        if (seg.length > 0) {
            emitLine(e, "static const String NS_%s_STR = {\"%s\", %zu};", cUpper(e, &seg), cRaw(e, ns),
                     (size_t)ns->length);
        } else {
            emitLine(e, "static const String NS_%u_STR = {\"%s\", %zu};", i, cRaw(e, ns), (size_t)ns->length);
        }
    }
    emitBlank(e);
}

errorCode emitNameConsts(Emit* e, const TreeTable* tt, unsigned int count)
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
        emitLine(e, "/* Element names */");
        for (Index i = 0; i < elems.count; i++) emitStringConst(e, "ELEM", elems.names[i]);
        emitBlank(e);
        emitLine(e, "/* Attribute names */");
        for (Index i = 0; i < attrs.count; i++) emitStringConst(e, "ATTR", attrs.names[i]);
        emitBlank(e);
    }

    nameSetDestroy(&elems);
    nameSetDestroy(&attrs);
    return err;
}
