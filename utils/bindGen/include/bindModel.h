/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions, located in LICENSE.txt     |
\===================================================================*/

/**
 * @file bindModel.h
 * @brief Binding model: the XSD semantics of the schemas, independent of any target language
 *
 * The model sits between the TreeTable (the parsed schema) and the code emitters.
 * It holds only what the schema says (names, namespaces, resolved types, occurrence,
 * enumerations, length facets). Choices such as C types, wrappers and naming belong
 * to the emitters.
 */

#ifndef BINDMODEL_H_
#define BINDMODEL_H_

#include "errorHandle.h"
#include "procTypes.h"
#include "treeTableSchema.h"

/** The category of type the model resolved for an element or attribute: a built-in value type,
 *  an enumeration or a complexType. Enumerations and complexTypes are references to a definition. */
typedef enum {
    XSD_NONE = -1,           /* not resolved (not supported yet) */
    XSD_INT, XSD_LONG, XSD_SHORT, XSD_BYTE, XSD_UNSIGNED_INT,
    XSD_BOOLEAN, XSD_FLOAT, XSD_DOUBLE, XSD_DATETIME, XSD_STRING,
    XSD_BASE64_BINARY,
    XSD_BUILTIN_COUNT,       /* number of built-in kinds */
    XSD_ENUM,               /* a named enumeration, see BindField.enumType */
    XSD_COMPLEX             /* a complexType, see BindField.complexType */
} XsdKind;

/** A named simpleType restricted by enumeration facets */
typedef struct {
    String name;
    String ns;                  /* target namespace of the schema defining it */
    String* values;             /* the enumeration values, in schema order */
    Index valueCount;
    const TreeTableEntry* src;  /* the schema entry this was built from */
} BindEnum;

/** An element or attribute of a type */
struct BindType;

typedef struct {
    String name;                /* name.str is NULL for a member that has no name (e.g. ref=) */
    int isAttribute;            /* non-zero for an attribute, zero for an element */
    long minOccurs;             /* XSD defaults applied; 0 means optional */
    long maxOccurs;             /* XSD defaults applied; -1 means unbounded */
    XsdKind kind;               /* XSD_NONE if the type is not supported yet */
    long maxLength;             /* string length facet, -1 if there is none */
    const BindEnum* enumType;   /* the enumeration when kind is XSD_ENUM */
    const struct BindType* complexType;  /* the type when kind is XSD_COMPLEX */
    unsigned long long ignoredFacets;    /* facets the model does not carry: bit (1 << ElemEnum) for each */
    String typeName;            /* the type= attribute as written (for diagnostics) */
} BindField;

/** A global complexType, or a global element with an inline complexType (named after the element) */
typedef struct BindType {
    String name;
    String ns;                  /* target namespace of the schema defining it */
    const TreeTableEntry* src;  /* the complexType entry this was built from */
    int supported;              /* zero if its content is more than a sequence plus attributes,
                                   or a simple value plus attributes */
    int hasValue;               /* non-zero for simpleContent: a text value plus attributes */
    BindField value;            /* the value's type, when hasValue (name and occurrence unused) */
    BindField* fields;          /* sequence elements first, then attributes */
    Index fieldCount;
    int hasChoice;              /* non-zero if the content is a choice instead of a sequence */
    long choiceMin;             /* occurrence of the choice itself; 0 means none may be present */
    long choiceMax;             /* 1 (a choice repeated more than once is not supported yet) */
    BindField* alts;            /* the alternatives of the choice, in schema order */
    Index altCount;
} BindType;

typedef struct {
    BindEnum* enums;
    Index enumCount;
    BindType* types;
    Index typeCount;
} BindModel;

/** Builds the model from the linked TreeTables. Release it with bindModelFree. */
errorCode bindModelBuild(BindModel* model, const TreeTable* tt, unsigned int count);

/** Releases everything allocated by bindModelBuild */
void bindModelFree(BindModel* model);

#endif /* BINDMODEL_H_ */
