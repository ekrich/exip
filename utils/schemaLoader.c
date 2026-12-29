/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions, located in LICENSE.txt     |
\===================================================================*/

/**
 * @file schemaLoader.c
 * @brief Shared utilities for loading and parsing EXI schemas
 * @date May 18, 2026
 */

#include "schemaLoader.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dynamicArray.h"
#include "grammarGenerator.h"
#include "initSchemaInstance.h"
#include "stringManipulate.h"

/** Suffix appended to a <xs:include> entry: EXI-encoded schemas are named file.xsd.exi */
static const char EXI_SUFFIX[] = ".exi";

/* Types used by loadLinkedTreeTables() and its helpers (internal to this file) */

/** TreeTables in a growing array (DynArray layout: the DynArray, then the base pointer and count) */
typedef struct {
    DynArray dynArray;
    TreeTable* table;
    Index count;
} TreeTableArray;

/** Paths of the loaded files, in TreeTable order (DynArray layout) */
typedef struct {
    DynArray dynArray;
    const char** path;
    Index count;
} PathList;

/** What loadLinkedTreeTables() works with while it loads */
typedef struct {
    TreeTableArray tables; /**< one TreeTable per loaded file */
    PathList paths; /**< their paths: the first fileCount are the caller's, the rest are allocated here */
    unsigned int fileCount; /**< number of command-line files */
    EXIOptions* opt;
    EXIPSchema* schema;
    SubstituteTable* subsTbl;
} Loader;

errorCode loadSchemaFile(const char* filename, BinaryBuffer* buffer)
{
    FILE* file = fopen(filename, "rb");
    if (!file) {
        fprintf(stderr, "Unable to open file %s\n", filename);
        return EXIP_UNEXPECTED_ERROR;
    }

    // Get file length
    long endPos = -1;
    if (fseek(file, 0, SEEK_END) == 0)
        endPos = ftell(file);
    if (endPos <= 0 || fseek(file, 0, SEEK_SET) != 0) {
        fprintf(stderr, "Unable to read the size of file %s, or the file is empty\n", filename);
        fclose(file);
        return EXIP_UNEXPECTED_ERROR;
    }
    size_t fileLen = (size_t)endPos;

    // Allocate and read file contents
    char* fileBuf = (char*)malloc(fileLen);
    if (!fileBuf) {
        fprintf(stderr, "Memory allocation error!\n");
        fclose(file);
        return EXIP_MEMORY_ALLOCATION_ERROR;
    }
    size_t bytesRead = fread(fileBuf, 1, fileLen, file);
    if (bytesRead != fileLen) {
        fprintf(stderr, "Unable to read file %s: read %zu of %zu bytes\n", filename, bytesRead, fileLen);
        free(fileBuf);
        fclose(file);
        return EXIP_UNEXPECTED_ERROR;
    }
    fclose(file);

    // Initialize buffer in file mode
    initBinaryBuffer(buffer, fileBuf, fileLen, fileLen, NULL, NULL);

    return EXIP_OK;
}

void freeBinaryBuffer(BinaryBuffer* buffer)
{
    if (buffer != NULL && buffer->buf != NULL) {
        free(buffer->buf);
        buffer->buf = NULL;
    }
}

errorCode joinPath(const char* dir, const char* name, char* path)
{
    const char* sep = dir[0] == '\0' ? "" : "/";
    int len = snprintf(path, FILENAME_MAX, "%s%s%s", dir, sep, name);

    if (len < 0 || len >= FILENAME_MAX) {
        fprintf(stderr, "Path too long (max %d characters): %s%s%s\n", FILENAME_MAX - 1, dir, sep, name);
        return EXIP_OUT_OF_BOUND_BUFFER;
    }
    return EXIP_OK;
}

FILE* openFile(const char* dir, const char* name, const char* mode)
{
    char path[FILENAME_MAX];

    if (joinPath(dir, name, path) != EXIP_OK)
        return NULL;
    return fopen(path, mode);
}

/** Free the paths allocated for included files, and the path list */
static void freePaths(Loader* ld)
{
    for (Index i = ld->fileCount; i < ld->paths.count; i++)
        free((char*)ld->paths.path[i]);
    destroyDynArray(&ld->paths.dynArray);
}

/** Free everything loaded so far, after an error. The schema stays with the caller. */
static void destroyLoaded(Loader* ld)
{
    freePaths(ld);
    destroyLinkedTreeTables(ld->tables.table, (unsigned int)ld->tables.count, ld->subsTbl);
}

/** Read one schema file, parse it into a new TreeTable at the end of the array, then free the buffer */
static errorCode loadTreeTable(Loader* ld, const char* file)
{
    errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
    BinaryBuffer buffer;
    TreeTable* treeT = NULL;
    Index id;

    fprintf(stderr, "Loading schema: %s\n", file);
    TRY(loadSchemaFile(file, &buffer));

    // Adding can move the array; resolveSchemaReferences() fixes the pointers into it later
    TRY_CATCH(addEmptyDynEntry(&ld->tables.dynArray, (void**)&treeT, &id), freeBinaryBuffer(&buffer));

    // A partly built table stays counted so that the caller's cleanup frees it
    TRY_CATCH(generateTreeTables(&buffer, 1, SCHEMA_FORMAT_XSD_EXI, ld->opt, treeT, ld->schema),
        fprintf(stderr, "Unable to parse schema file %s (error %d)\n", file, tmp_err_code);
        freeBinaryBuffer(&buffer));

    // The TreeTable keeps copies of the strings it needs, so the buffer can go now
    freeBinaryBuffer(&buffer);
    return EXIP_OK;
}

/** True if a location is a URL; only local files are loaded */
static bool isUrl(const String* location)
{
    for (size_t i = 0; i + 3 <= location->length; i++)
        if (memcmp(&location->str[i], "://", 3) == 0)
            return true;
    return false;
}

/** The path of an included file: the including file's directory, then schemaLocation with ".exi"
 *  appended (types/common.xsd -> <dir>/types/common.xsd.exi). NULL if out of memory. */
static char* includePath(const char* includer, const String* location)
{
    size_t dirLen = 0;
    for (size_t i = 0; includer[i] != '\0'; i++)
        if (includer[i] == '/' || includer[i] == '\\')
            dirLen = i + 1;

    char* path = (char*)malloc(dirLen + location->length + sizeof(EXI_SUFFIX));
    if (path == NULL)
        return NULL;
    memcpy(path, includer, dirLen);
    memcpy(path + dirLen, location->str, location->length);
    memcpy(path + dirLen + location->length, EXI_SUFFIX, sizeof(EXI_SUFFIX)); // includes the terminating NUL
    return path;
}

/** True if a file with this path is already loaded (plain string compare) */
static bool isLoaded(const Loader* ld, const char* path)
{
    for (Index i = 0; i < ld->paths.count; i++)
        if (strcmp(ld->paths.path[i], path) == 0)
            return true;
    return false;
}

/** Load the files that TreeTable k includes and that are not loaded yet. Each must have the same
 *  target namespace as the including file. */
static errorCode followIncludes(Loader* ld, Index k)
{
    errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
    const char* includer = ld->paths.path[k];
    Index id;

    for (Index g = 0; g < ld->tables.table[k].count; g++) {
        // Adding a table can move ld->tables.table, so it is indexed again on every pass
        const TreeTableEntry* entry = &ld->tables.table[k].tree[g];
        if (entry->element != ELEMENT_INCLUDE)
            continue;

        String location = entry->attributePointers[ATTRIBUTE_SCHEMA_LOCATION];
        if (isUrl(&location)) {
            fprintf(stderr, "%s includes \"%.*s\": only local schema files can be included\n",
                includer, (int)location.length, location.str);
            return EXIP_INVALID_EXIP_CONFIGURATION;
        }

        char* path = includePath(includer, &location);
        if (path == NULL)
            return EXIP_MEMORY_ALLOCATION_ERROR;
        if (isLoaded(ld, path)) {
            free(path);
            continue;
        }

        // From here the path list owns path, and freePaths() frees it
        TRY_CATCH(addDynEntry(&ld->paths.dynArray, &path, &id), free(path));
        TRY_CATCH(loadTreeTable(ld, path), fprintf(stderr, "  included from %s\n", includer));

        const String* ns = &ld->tables.table[k].globalDefs.targetNs;
        const String* incNs = &ld->tables.table[ld->tables.count - 1].globalDefs.targetNs;
        if (!stringEqual(*ns, *incNs)) {
            if (incNs->length == 0)
                fprintf(stderr, "%s includes %s, which has no target namespace (a chameleon include)."
                                " This is not supported: give it a target namespace and use xs:import\n",
                    includer, path);
            else
                fprintf(stderr,
                    "%s includes %s, which has target namespace \"%.*s\" instead of \"%.*s\"."
                    " A schema in another namespace must be imported (xs:import) and given on the command line\n",
                    includer, path, (int)incNs->length, incNs->str, (int)ns->length, ns->str);
            return EXIP_INVALID_EXIP_CONFIGURATION;
        }
    }
    return EXIP_OK;
}

/** Check that every <xs:import> names the target namespace of another loaded file. Nothing is
 *  loaded for an import: the file that provides the namespace must be on the command line. */
static errorCode checkImports(const Loader* ld)
{
    const TreeTable* treeT = ld->tables.table;
    Index count = ld->tables.count;

    for (Index i = 0; i < count; i++) {
        for (Index g = 0; g < treeT[i].count; g++) {
            const TreeTableEntry* entry = &treeT[i].tree[g];
            if (entry->element != ELEMENT_IMPORT)
                continue;

            const String* ns = &entry->attributePointers[ATTRIBUTE_NAMESPACE];
            bool found = false;
            for (Index j = 0; j < count && !found; j++)
                found = (j != i && stringEqual(*ns, treeT[j].globalDefs.targetNs));

            if (!found) {
                fprintf(stderr, "%s imports namespace \"%.*s\", but no schema file with that target namespace"
                                " was given; add that schema's file to the command line\n",
                    ld->paths.path[i], (int)ns->length, ns->str);
                return EXIP_INVALID_EXIP_CONFIGURATION;
            }
        }
    }
    return EXIP_OK;
}

errorCode loadLinkedTreeTables(const char** files, unsigned int fileCount, EXIOptions* opt,
    TreeTable** treeT, unsigned int* treeTCount,
    SubstituteTable* subsTbl, EXIPSchema* schema)
{
    errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
    Loader ld = { .fileCount = fileCount, .opt = opt, .schema = schema, .subsTbl = subsTbl };
    Index id;

    // resolveSchemaReferences() creates the substitution table; zeroed so that cleanup before linking is safe
    *subsTbl = (SubstituteTable) { 0 };

    // The schema's string tables are filled while each TreeTable is built. It is initialized first,
    // so that the caller can always free it with destroySchema(), also after an error.
    TRY(initSchema(schema, INIT_SCHEMA_SCHEMA_ENABLED));

    if (fileCount == 0)
        return EXIP_UNEXPECTED_ERROR;

    TRY(createDynArray(&ld.tables.dynArray, sizeof(TreeTable), (uint16_t)fileCount));
    TRY_CATCH(createDynArray(&ld.paths.dynArray, sizeof(char*), (uint16_t)fileCount),
        destroyDynArray(&ld.tables.dynArray));

    for (unsigned int i = 0; i < fileCount; i++) {
        TRY_CATCH(addDynEntry(&ld.paths.dynArray, &files[i], &id), destroyLoaded(&ld));
        TRY_CATCH(loadTreeTable(&ld, files[i]), destroyLoaded(&ld));
    }

    // Includes are followed from the main schema (index 0) and from every file it brings in, which
    // are added after the command-line files, so this loop also reaches includes of includes
    for (Index k = 0; k < ld.tables.count; k++)
        if (k == 0 || k >= fileCount)
            TRY_CATCH(followIncludes(&ld, k), destroyLoaded(&ld));

    TRY_CATCH(checkImports(&ld), destroyLoaded(&ld));
    TRY_CATCH(resolveSchemaReferences(schema, ld.tables.table, (unsigned int)ld.tables.count, subsTbl),
        destroyLoaded(&ld));

    freePaths(&ld);
    *treeT = ld.tables.table;
    *treeTCount = (unsigned int)ld.tables.count;
    return EXIP_OK;
}

errorCode loadSchemas(const char** files, unsigned int fileCount, EXIOptions* opt, EXIPSchema* schema)
{
    errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
    TreeTable* treeT = NULL;
    unsigned int treeTCount = 0;
    SubstituteTable subsTbl = { 0 };

    TRY(loadLinkedTreeTables(files, fileCount, opt, &treeT, &treeTCount, &subsTbl, schema));

    tmp_err_code = convertTreeTablesToExipSchema(treeT, treeTCount, schema, &subsTbl);
    destroyLinkedTreeTables(treeT, treeTCount, &subsTbl);
    if (tmp_err_code != EXIP_OK)
        fprintf(stderr, "Grammar generation error occurred: %d\n", tmp_err_code);
    return tmp_err_code;
}

errorCode loadSchema(const char* dir, const char* name, EXIPSchema* schema)
{
    errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
    char path[FILENAME_MAX];
    const char* file = path;

    TRY(joinPath(dir, name, path));
    return loadSchemas(&file, 1, NULL, schema);
}

/** File names split from a comma-separated list */
typedef struct
{
    const char** names;
    unsigned int count;
} Filenames;

/** Split a comma-separated list into one allocation: the pointer array followed by a copy of the list */
static errorCode splitFilenames(const char* list, Filenames* files)
{
    size_t len = strlen(list);
    unsigned int count = 1;
    unsigned int n = 0;
    const char** names = NULL;
    char* copy = NULL;

    files->names = NULL;
    files->count = 0;
    for (size_t p = 0; p < len; p++)
        if (list[p] == ',')
            count++;

    names = malloc(count * sizeof(*names) + len + 1);
    if (names == NULL)
        return EXIP_MEMORY_ALLOCATION_ERROR;
    copy = (char*)(names + count);
    memcpy(copy, list, len + 1);

    names[n++] = copy;
    for (size_t p = 0; p < len; p++) {
        if (copy[p] == ',') {
            copy[p] = '\0';
            names[n++] = &copy[p + 1];
        }
    }

    for (n = 0; n < count; n++) {
        if (names[n][0] == '\0') {
            fprintf(stderr, "Empty file name in the list: \"%s\"\n", list);
            free((void*)names);
            return EXIP_INVALID_EXIP_CONFIGURATION;
        }
    }

    files->names = names;
    files->count = count;
    return EXIP_OK;
}

static void freeFilenames(Filenames* files)
{
    free((void*)files->names);
    files->names = NULL;
    files->count = 0;
}

errorCode loadSchemaList(const char* list, EXIOptions* opt, EXIPSchema* schema)
{
    errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
    Filenames files = { 0 };

    TRY(splitFilenames(list, &files));
    tmp_err_code = loadSchemas(files.names, files.count, opt, schema);
    freeFilenames(&files);
    return tmp_err_code;
}
