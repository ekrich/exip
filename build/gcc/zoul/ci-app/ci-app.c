/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under Apache License 2.0            |
|  The full license terms and conditions, located in LICENSE.txt     |
\===================================================================*/

/**
 * @file ci-app.c
 * @brief Encodes the exipe test message schema-less into a static buffer on Contiki-NG
 *
 * Built in CI to prove that libexip, heapmem and the encoder link into a Zoul image.
 *
 * @date Dec 31, 2026
 * @author EXIP Contributors
 */

#include <stdio.h>
#include "EXISerializer.h"
#include "contiki.h"
#include "exipe_data.h"
#include "os/lib/heapmem.h"

/* Holds the whole EXI stream: no output callback, nothing is flushed */
#define EXI_BUFFER_SIZE 600
static char exiBuf[EXI_BUFFER_SIZE];

static errorCode encodeTestMessage(Index* exiLength)
{
    errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;
    errorCode close_err_code = EXIP_UNEXPECTED_ERROR;
    MultipleXSDsTest testData;
    EXIStream strm;
    BinaryBuffer buffer;

    fillTestData(&testData);

    // Header options for a small device: no cookie, options in the header, small string tables
    serialize.initHeader(&strm);
    strm.header.has_options = true;
    strm.header.opts.valueMaxLength = 64;
    strm.header.opts.valuePartitionCapacity = 16;

    initBinaryBuffer(&buffer, exiBuf, EXI_BUFFER_SIZE, 0, NULL, NULL);

    tmp_err_code = serialize.initStream(&strm, buffer, NULL);
    if (tmp_err_code == EXIP_OK)
        tmp_err_code = encode_MultipleXSDsTest(&strm, &testData, NULL);
    // The bytes written, as closeEXIStream() counts them when it flushes
    *exiLength = strm.context.bufferIndx + 1;
    // Free the stream's memory, also after an error
    close_err_code = serialize.closeEXIStream(&strm);
    if (tmp_err_code == EXIP_OK)
        tmp_err_code = close_err_code;
    return tmp_err_code;
}

PROCESS(ci_app_process, "EXIP CI app");
AUTOSTART_PROCESSES(&ci_app_process);

PROCESS_THREAD(ci_app_process, ev, data)
{
    static Index exiLength;
    static errorCode err;
    static heapmem_stats_t stats;

    PROCESS_BEGIN();
    err = encodeTestMessage(&exiLength);
    printf("EXIP encode: error %d, %u bytes\n", (int)err, (unsigned)exiLength);
    heapmem_stats(&stats);
    printf("EXIP heap: peak %u of %u bytes\n", (unsigned)stats.max_heap_usage, (unsigned)HEAPMEM_CONF_ARENA_SIZE);
    PROCESS_END();
}
