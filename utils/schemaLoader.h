/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions, located in LICENSE.txt     |
\===================================================================*/

/**
 * @file schemaLoader.h
 * @brief Shared utilities for loading and parsing EXI schemas
 * @date May 18, 2026
 */

#ifndef SCHEMA_LOADER_H_
#define SCHEMA_LOADER_H_

#include "procTypes.h"
#include "treeTableSchema.h"
#include <stdio.h>

#define MAX_XSD_FILES_COUNT 10

/**
 * @brief Load a single schema file into a BinaryBuffer
 *
 * Reads entire file into memory and initializes buffer in file mode
 * (bufLen == bufContent, no streaming).
 *
 * @param[in] filename Path to schema file to load
 * @param[out] buffer BinaryBuffer to initialize (caller must free with freeBinaryBuffer)
 * @return Error code (EXIP_OK on success)
 */
errorCode loadSchemaFile(const char* filename, BinaryBuffer* buffer);

/**
 * @brief Free the data of a buffer filled by loadSchemaFile()
 *
 * The data must come from malloc, as loadSchemaFile() allocates it. Sets the data pointer to
 * NULL, so calling it again is safe.
 *
 * @param[in, out] buffer BinaryBuffer to free
 */
void freeBinaryBuffer(BinaryBuffer* buffer);

/**
 * @brief Join a directory and a file name: dir + "/" + name
 *
 * @param[in] dir directory; an empty dir ("") gives name alone
 * @param[in] name file name, or a path relative to dir
 * @param[out] path buffer of FILENAME_MAX chars, owned by the caller, that receives the joined path
 * @return EXIP_OK; EXIP_OUT_OF_BOUND_BUFFER if the joined path does not fit in FILENAME_MAX chars
 *         (the reason is printed)
 */
errorCode joinPath(const char* dir, const char* name, char* path);

/**
 * @brief Open dir/name with fopen()
 *
 * @return the open file, or NULL if the path is too long (the reason is printed) or fopen() fails
 */
FILE* openFile(const char* dir, const char* name, const char* mode);

/**
 * @brief Free an array of BinaryBuffers
 *
 * Calls freeBinaryBuffer() on each buffer in the array.
 *
 * @param[in, out] buffers Array of BinaryBuffers to free
 * @param[in] count Number of buffers in the array
 */
void freeBinaryBuffers(BinaryBuffer* buffers, unsigned int count);

/**
 * @brief Load multiple schema files into BinaryBuffer array
 *
 * Takes an array of filenames and loads each into a buffer.
 * Does NOT call generateSchemaInformedGrammars - just loads files.
 *
 * @param[in] filenames Array of schema file paths
 * @param[in] count Number of files to load
 * @param[out] buffers Array to store loaded buffers (caller must free with freeBinaryBuffers)
 * @return Error code (EXIP_OK on success, buffers freed on error)
 */
errorCode loadSchemaFiles(const char** filenames, unsigned int count,
                           BinaryBuffer* buffers);

/**
 * @brief Load schema files into linked TreeTables, one file at a time
 *
 * Each file is read into a buffer and parsed into a TreeTable, and the buffer is freed before
 * the next file is read. The TreeTables are kept in a growing array. <xs:include> is followed
 * from the first file and, recursively, from the files it includes: the location is resolved
 * against the including file's directory with ".exi" appended; a file already loaded is skipped.
 * After all files are loaded, every <xs:import> must name the target namespace of a loaded file (nothing is
 * loaded from schemaLocation); then the TreeTables are linked with resolveSchemaReferences().
 *
 * @param[in] files EXI-encoded XSD files; the first is the main schema
 * @param[in] fileCount number of files (at least 1)
 * @param[in] opt options for decoding the schema files (e.g. preserve prefixes)
 * @param[out] treeT the linked TreeTables
 * @param[out] treeTCount number of TreeTables
 * @param[out] subsTbl substitution group table
 * @param[out] schema string tables, filled while the TreeTables are built
 * @return EXIP_OK on success; on error the TreeTables and the substitution table are freed,
 *         but the schema is not: the caller owns it and frees it with destroySchema()
 *
 * Free with destroyLinkedTreeTables(*treeT, *treeTCount, subsTbl) and destroySchema(schema).
 */
errorCode loadLinkedTreeTables(const char** files, unsigned int fileCount, EXIOptions* opt,
                               TreeTable** treeT, unsigned int* treeTCount,
                               SubstituteTable* subsTbl, EXIPSchema* schema);

/**
 * @brief Load schema files and build their grammars into schema
 *
 * The file-based counterpart of generateSchemaInformedGrammars(): loads the files with
 * loadLinkedTreeTables() (following <xs:include>), builds the grammars with
 * convertTreeTablesToExipSchema(), then frees the TreeTables.
 *
 * @param[in] files EXI-encoded XSD files; the first is the main schema
 * @param[in] fileCount number of files (at least 1)
 * @param[in] opt options for decoding the schema files, or NULL to use each file's EXI header
 * @param[out] schema the schema with its grammars
 * @return EXIP_OK on success; the caller owns schema and frees it with destroySchema(), also after an error
 */
errorCode loadSchemas(const char** files, unsigned int fileCount, EXIOptions* opt, EXIPSchema* schema);

/**
 * @brief Load one schema file, dir/name, and build its grammars into schema
 *
 * joinPath() followed by loadSchemas() with one file and no options (they come from the file's EXI header).
 *
 * @param[in] dir directory of the file
 * @param[in] name file name, or a path relative to dir
 * @param[out] schema the schema with its grammars
 * @return EXIP_OK on success; the caller owns schema and frees it with destroySchema(), also after an error
 */
errorCode loadSchema(const char* dir, const char* name, EXIPSchema* schema);

#endif /* SCHEMA_LOADER_H_ */
