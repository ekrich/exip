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

errorCode loadSchemaFile(const char* filename, BinaryBuffer* buffer)
{
	FILE* file = fopen(filename, "rb");
	if (!file)
	{
		fprintf(stderr, "Unable to open file %s\n", filename);
		return EXIP_UNEXPECTED_ERROR;
	}

	// Get file length
	long endPos = -1;
	if (fseek(file, 0, SEEK_END) == 0)
		endPos = ftell(file);
	if (endPos <= 0 || fseek(file, 0, SEEK_SET) != 0)
	{
		fprintf(stderr, "Unable to read the size of file %s, or the file is empty\n", filename);
		fclose(file);
		return EXIP_UNEXPECTED_ERROR;
	}
	size_t fileLen = (size_t) endPos;

	// Allocate and read file contents
	char* fileBuf = (char *) malloc(fileLen);
	if (!fileBuf)
	{
		fprintf(stderr, "Memory allocation error!\n");
		fclose(file);
		return EXIP_MEMORY_ALLOCATION_ERROR;
	}
	size_t bytesRead = fread(fileBuf, 1, fileLen, file);
	if (bytesRead != fileLen)
	{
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

void freeBinaryBuffers(BinaryBuffer* buffers, unsigned int count)
{
	for (unsigned int i = 0; i < count; i++)
	{
		freeBinaryBuffer(&buffers[i]);
	}
}

errorCode loadSchemaFiles(const char** filenames, unsigned int count,
                           BinaryBuffer* buffers)
{
	errorCode tmp_err_code = EXIP_OK;

	for (unsigned int i = 0; i < count; i++)
	{
		tmp_err_code = loadSchemaFile(filenames[i], &buffers[i]);
		if (tmp_err_code != EXIP_OK)
		{
			freeBinaryBuffers(buffers, i);
			return tmp_err_code;
		}
	}

	return EXIP_OK;
}

/** TreeTables in a growing array (DynArray layout: the DynArray, then the base pointer and count) */
typedef struct {
	DynArray dynArray;
	TreeTable* table;
	Index count;
} TreeTableArray;

/** Free what loadLinkedTreeTables() has built so far, after an error */
static void destroyLoaded(TreeTableArray* tables, SubstituteTable* subsTbl, EXIPSchema* schema)
{
	destroyLinkedTreeTables(tables->table, (unsigned int) tables->count, subsTbl);
	destroySchema(schema);
}

/** Read one schema file, parse it into a new TreeTable at the end of the array, then free the buffer */
static errorCode loadTreeTable(const char* file, EXIOptions* opt, TreeTableArray* tables, EXIPSchema* schema)
{
	errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
	BinaryBuffer buffer;
	TreeTable* treeT = NULL;
	Index id;

	fprintf(stderr, "Loading schema: %s\n", file);
	TRY(loadSchemaFile(file, &buffer));

	// Adding can move the array; resolveSchemaReferences() fixes the pointers into it later
	TRY_CATCH(addEmptyDynEntry(&tables->dynArray, (void**) &treeT, &id), freeBinaryBuffer(&buffer));

	// A partly built table stays counted so that the caller's cleanup frees it
	TRY_CATCH(generateTreeTables(&buffer, 1, SCHEMA_FORMAT_XSD_EXI, opt, treeT, schema),
			  fprintf(stderr, "Unable to parse schema file %s (error %d)\n", file, tmp_err_code);
			  freeBinaryBuffer(&buffer));

	// The TreeTable keeps copies of the strings it needs, so the buffer can go now
	freeBinaryBuffer(&buffer);
	return EXIP_OK;
}

/** Check that every <xs:import> names the target namespace of another loaded file. Nothing is
 *  loaded for an import: the file that provides the namespace must be on the command line. */
static errorCode checkImports(const TreeTable* treeT, unsigned int count, const char** files)
{
	for (unsigned int i = 0; i < count; i++)
	{
		for (Index g = 0; g < treeT[i].count; g++)
		{
			const TreeTableEntry* entry = &treeT[i].tree[g];
			if (entry->element != ELEMENT_IMPORT)
				continue;

			const String* ns = &entry->attributePointers[ATTRIBUTE_NAMESPACE];
			bool found = false;
			for (unsigned int j = 0; j < count && !found; j++)
				found = (j != i && stringEqual(*ns, treeT[j].globalDefs.targetNs));

			if (!found)
			{
				fprintf(stderr, "%s imports namespace \"%.*s\", but no schema file with that target namespace "
						"was given; add that schema's file to the command line\n",
						files[i], (int) ns->length, ns->str);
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
	TreeTableArray tables;

	if (fileCount == 0)
		return EXIP_UNEXPECTED_ERROR;

	// The schema's string tables are filled while each TreeTable is built
	TRY(initSchema(schema, INIT_SCHEMA_SCHEMA_ENABLED));
	TRY_CATCH(createDynArray(&subsTbl->dynArray, sizeof(SubtGroupHead), 5), destroySchema(schema));
	TRY_CATCH(createDynArray(&tables.dynArray, sizeof(TreeTable), (uint16_t) fileCount),
			  destroyDynArray(&subsTbl->dynArray); destroySchema(schema));

	for (unsigned int i = 0; i < fileCount; i++)
		TRY_CATCH(loadTreeTable(files[i], opt, &tables, schema), destroyLoaded(&tables, subsTbl, schema));

	TRY_CATCH(checkImports(tables.table, (unsigned int) tables.count, files), destroyLoaded(&tables, subsTbl, schema));
	TRY_CATCH(resolveSchemaReferences(schema, tables.table, (unsigned int) tables.count, subsTbl),
			  destroyLoaded(&tables, subsTbl, schema));

	*treeT = tables.table;
	*treeTCount = (unsigned int) tables.count;
	return EXIP_OK;
}
