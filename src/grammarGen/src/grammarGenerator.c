/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under BSD 3-Clause License          |
|  The full license terms and conditions, located in LICENSE-bsd.txt |
\===================================================================*/

/**
 * @file grammarGenerator.c
 * @brief Implementation of functions for generating Schema-informed Grammar definitions
 * @date Nov 22, 2010
 * @author Rumen Kyusakov
 */

#include "grammarGenerator.h"
#include "dynamicArray.h"
#include "initSchemaInstance.h"
#include "memManagement.h"
#include "sTables.h"
#include "stringManipulate.h"
#include "treeTableSchema.h"

static int compareLn(const void* lnRow1, const void* lnRow2);
static int compareUri(const void* uriRow1, const void* uriRow2);

/**
 * Sorts the pre-populated entries in the string tables according to the spec.
 */
static void sortUriTable(UriTable* uriTable);

/**
 * While a schema file is parsed, every nested TreeTableEntry stores a raw pointer to the
 * TreeTable that holds it (child.treeT). When the TreeTables live in a growing array
 * (DynArray) the array can move as tables are added, which leaves those pointers stale.
 * Before linking, a non-NULL child.treeT can only refer to the entry's own table, so this
 * resets it to the table's current address. Must run before resolveTypeHierarchy(),
 * which links entries to definitions in other tables.
 */
static void updateOwnTreeTablePointers(TreeTable* treeT);
static void updateEntryTreeTablePointers(TreeTableEntry* entry, TreeTable* treeT);

errorCode generateTreeTables(BinaryBuffer* buffers, unsigned int bufCount, SchemaFormat schemaFormat, EXIOptions* opt,
    TreeTable* treeT, EXIPSchema* schema)
{
    errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
    unsigned int i;

    // Parsing fills the schema's string tables, so a schema is required
    if (schema == NULL)
        return EXIP_NULL_POINTER_REF;

    for (i = 0; i < bufCount; i++) {
        TRY(initTreeTable(&treeT[i]));
    }

    for (i = 0; i < bufCount; i++) {
        TRY(generateTreeTable(buffers[i], schemaFormat, opt, &treeT[i], schema));
    }

    return EXIP_OK;
}

errorCode resolveSchemaReferences(EXIPSchema* schema, TreeTable* treeT, unsigned int count, SubstituteTable* subsTbl)
{
    errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
    unsigned int i;

    if (schema == NULL)
        return EXIP_NULL_POINTER_REF;

    /* Substitution groups are found while linking (resolveTypeHierarchy), so their table is created here */
    TRY(createDynArray(&subsTbl->dynArray, sizeof(SubtGroupHead), 5));

    TRY(resolveIncludeImportReferences(treeT, count));

    /* The TreeTable array may have moved while it grew; fix the pointers before linking */
    for (i = 0; i < count; i++) {
        updateOwnTreeTablePointers(&treeT[i]);
    }

    // Sort the string tables
    sortUriTable(&schema->uriTable);

    // Find the correct targetNsId in the string tables for each TreeTable
    for (i = 0; i < count; i++) {
        if (!lookupUri(&schema->uriTable, treeT[i].globalDefs.targetNs, &treeT[i].globalDefs.targetNsId))
            return EXIP_UNEXPECTED_ERROR;
    }

    TRY(resolveTypeHierarchy(schema, treeT, count, subsTbl));

    return tmp_err_code;
}

/**
 * @brief Given a set of XML schema files, generates linked TreeTable structures
 * suitable for code generation or grammar conversion.
 *
 * Performs the following steps:
 * -# Parse each schema buffer to TreeTable using generateTreeTable()
 * -# Link the TreeTables with resolveSchemaReferences()
 *
 * @param[in] buffers an array of input buffers holding the representation of the schema.
 *            Each buffer refers to one schema file.
 * @param[in] bufCount the number of buffers in the array
 * @param[in] schemaFormat EXI, XSD, DTD or any other schema representation supported
 * @param[in] opt options used for EXI schemaFormat - otherwise NULL. If options are set then they will be used
 * for processing the EXI XSD stream although no options are specified in the EXI header. If there are
 * options defined in the EXI header of the XSD stream then this parameter must be NULL.
 * @param[out] treeT pointer to an array of linked TreeTable structures (allocated by this function)
 * @param[out] treeTCount the number of TreeTable structures in the array (equals bufCount)
 * @param[out] subsTbl substitution group table mapping heads to their substitutes; created by resolveSchemaReferences()
 * @param[in, out] schema EXIPSchema for string table population during parse; must not be NULL
 * @return Error handling code; on error the TreeTables and the substitution table are freed,
 *         but the schema is not: the caller owns it and frees it with destroySchema()
 *
 * @note In the case of &lt;include&gt; - both the host- and included-schema must have identical target namespace.
 * That is, the current implementation does not support the case of using &lt;include&gt; from XML Schema
 * that has non empty target namespace and the referenced/included XML schema have an empty target
 * namespace, although this is allowed by the XML Schema spec.
 */
static errorCode generateLinkedTreeTables(const BinaryBuffer* buffers, const unsigned int bufCount,
    const SchemaFormat schemaFormat, const EXIOptions* opt, TreeTable** treeT, unsigned int* treeTCount,
    SubstituteTable* subsTbl, EXIPSchema* schema)
{
    errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;

    if (schema == NULL)
        return EXIP_NULL_POINTER_REF;

    *subsTbl = (SubstituteTable) { 0 };

    TRY(initSchema(schema, INIT_SCHEMA_SCHEMA_ENABLED));

    *treeT = (TreeTable*)EXIP_MALLOC(sizeof(TreeTable) * bufCount);
    if (*treeT == NULL)
        return EXIP_MEMORY_ALLOCATION_ERROR;
    memset(*treeT, 0, sizeof(TreeTable) * bufCount);

    *treeTCount = bufCount;

    TRY_CATCH(generateTreeTables((BinaryBuffer*)buffers, bufCount, schemaFormat, (EXIOptions*)opt, *treeT, schema),
        destroyLinkedTreeTables(*treeT, *treeTCount, subsTbl));

#if DEBUG_GRAMMAR_GEN == ON && EXIP_DEBUG_LEVEL == INFO
    {
        unsigned int i, j;
        for (i = 0; i < *treeTCount; i++) {
            DEBUG_MSG(INFO, DEBUG_GRAMMAR_GEN, ("\nElement tree %d before resolving:\n", i));
            for (j = 0; j < (*treeT)[i].count; j++) {
                DEBUG_MSG(INFO, DEBUG_GRAMMAR_GEN, ("\n>(Before) Tree Table Entry %d:\n", j));
                printTreeTableEntry(&(*treeT)[i].tree[j], 0, "");
            }

            DEBUG_MSG(ERROR, DEBUG_GRAMMAR_GEN, ("\nPrefix Namespace Table\n"));
            for (j = 0; j < (*treeT)[i].globalDefs.pfxNsTable.count; j++) {
                DEBUG_MSG(ERROR, DEBUG_GRAMMAR_GEN, ("index: %u\n", j));
                DEBUG_MSG(ERROR, DEBUG_GRAMMAR_GEN, ("prf: "));
                printString(&(*treeT)[i].globalDefs.pfxNsTable.pfxNs[j].pfx);
                DEBUG_MSG(ERROR, DEBUG_GRAMMAR_GEN, ("\n"));
                DEBUG_MSG(ERROR, DEBUG_GRAMMAR_GEN, ("uri: "));
                printString(&(*treeT)[i].globalDefs.pfxNsTable.pfxNs[j].ns);
                DEBUG_MSG(ERROR, DEBUG_GRAMMAR_GEN, ("\n"));
            }
        }

        DEBUG_MSG(ERROR, DEBUG_GRAMMAR_GEN, ("\nURI Table\n"));
        for (i = 0; i < schema->uriTable.count; i++) {
            DEBUG_MSG(ERROR, DEBUG_GRAMMAR_GEN, ("index: %u\n", i));
            DEBUG_MSG(ERROR, DEBUG_GRAMMAR_GEN, ("uri: "));
            printString(&schema->uriTable.uri[i].uriStr);
            DEBUG_MSG(ERROR, DEBUG_GRAMMAR_GEN, ("\n"));
        }
    }
#endif

    TRY_CATCH(resolveSchemaReferences(schema, *treeT, *treeTCount, subsTbl),
        destroyLinkedTreeTables(*treeT, *treeTCount, subsTbl));

#if DEBUG_GRAMMAR_GEN == ON && EXIP_DEBUG_LEVEL == INFO
    {
        unsigned int i, j;

        for (i = 0; i < *treeTCount; i++) {
            DEBUG_MSG(INFO, DEBUG_GRAMMAR_GEN, ("\nElement tree %d after resolving:\n", i));
            for (j = 0; j < (*treeT)[i].count; j++) {
                DEBUG_MSG(INFO, DEBUG_GRAMMAR_GEN, ("\n>(After) Tree Table Entry %d:\n", j));
                printTreeTableEntry(&(*treeT)[i].tree[j], 0, "");
            }
        }
    }
#endif

    return tmp_err_code;
}

errorCode generateSchemaInformedGrammars(BinaryBuffer* buffers, unsigned int bufCount, SchemaFormat schemaFormat,
    EXIOptions* opt, EXIPSchema* schema)
{
    errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
    TreeTable* treeT = NULL;
    SubstituteTable substituteTbl = { 0 };
    unsigned int treeTCount = 0;

    TRY(generateLinkedTreeTables(buffers, bufCount, schemaFormat, opt, &treeT, &treeTCount, &substituteTbl, schema));

    TRY_CATCH(convertTreeTablesToExipSchema(treeT, treeTCount, schema, &substituteTbl),
        destroyLinkedTreeTables(treeT, treeTCount, &substituteTbl));

    destroyLinkedTreeTables(treeT, treeTCount, &substituteTbl);

    return tmp_err_code;
}

void destroyLinkedTreeTables(TreeTable* treeT, unsigned int count, SubstituteTable* subsTbl)
{
    unsigned int i;

    /* Destroy all tree tables */
    for (i = 0; i < count; i++) {
        destroyTreeTable(&treeT[i]);
    }
    EXIP_MFREE(treeT);

    /* Destroy all substitution group heads if any */
    for (i = 0; i < subsTbl->count; i++) {
        destroyDynArray(&subsTbl->head[i].dynArray);
    }

    /* Destroy the substitution group table */
    destroyDynArray(&subsTbl->dynArray);
}

void destroySchema(EXIPSchema* schema)
{
    Index i;

    // Freeing the string tables

    for (i = 0; i < schema->uriTable.count; i++) {
        destroyDynArray(&schema->uriTable.uri[i].pfxTable.dynArray);
        destroyDynArray(&schema->uriTable.uri[i].lnTable.dynArray);
    }

    destroyDynArray(&schema->uriTable.dynArray);
    destroyDynArray(&schema->grammarTable.dynArray);
    destroyDynArray(&schema->simpleTypeTable.dynArray);
    destroyDynArray(&schema->enumTable.dynArray);
    freeAllocList(&schema->memList);
}

static void updateOwnTreeTablePointers(TreeTable* treeT)
{
    Index i;

    for (i = 0; i < treeT->count; i++) {
        updateEntryTreeTablePointers(&treeT->tree[i], treeT);
    }
}

static void updateEntryTreeTablePointers(TreeTableEntry* entry, TreeTable* treeT)
{
    /* Nested entries hang off child.entry; entries in the same group are chained through next */
    for (; entry != NULL; entry = entry->next) {
        if (entry->child.treeT != NULL) {
            entry->child.treeT = treeT;
            updateEntryTreeTablePointers(entry->child.entry, treeT);
        }
    }
}

static int compareLn(const void* lnRow1, const void* lnRow2)
{
    LnEntry* lnEntry1 = (LnEntry*)lnRow1;
    LnEntry* lnEntry2 = (LnEntry*)lnRow2;

    return stringCompare(lnEntry1->lnStr, lnEntry2->lnStr);
}

static int compareUri(const void* uriRow1, const void* uriRow2)
{
    UriEntry* uriEntry1 = (UriEntry*)uriRow1;
    UriEntry* uriEntry2 = (UriEntry*)uriRow2;

    return stringCompare(uriEntry1->uriStr, uriEntry2->uriStr);
}

static void sortUriTable(UriTable* uriTable)
{
    uint16_t i = 0;

    // First sort the local name tables

    for (i = 0; i < uriTable->count; i++) {
        unsigned int initialEntries = 0;

        // The initialEntries entries in "http://www.w3.org/XML/1998/namespace",
        // "http://www.w3.org/2001/XMLSchema-instance" and "http://www.w3.org/2001/XMLSchema"
        // are not sorted
        if (i == XML_NAMESPACE_ID) // "http://www.w3.org/XML/1998/namespace"
        {
            initialEntries = 4;
        } else if (i == XML_SCHEMA_INSTANCE_ID) // "http://www.w3.org/2001/XMLSchema-instance"
        {
            initialEntries = 2;
        } else if (i == XML_SCHEMA_NAMESPACE_ID) // "http://www.w3.org/2001/XMLSchema"
        {
            initialEntries = 46;
        }

        if (uriTable->uri[i].lnTable.ln != NULL)
            qsort(&uriTable->uri[i].lnTable.ln[initialEntries], uriTable->uri[i].lnTable.count - initialEntries,
                sizeof(LnEntry), compareLn);
    }

    // Then sort the uri tables

    //  The first four initial entries are not sorted
    //  URI 0   "" [empty string]
    //  URI 1   "http://www.w3.org/XML/1998/namespace"
    //  URI 2   "http://www.w3.org/2001/XMLSchema-instance"
    //  URI 3   "http://www.w3.org/2001/XMLSchema"
    qsort(&uriTable->uri[SCHEMA_FIXED_URI_COUNT], uriTable->count - SCHEMA_FIXED_URI_COUNT, sizeof(UriEntry),
        compareUri);
}
