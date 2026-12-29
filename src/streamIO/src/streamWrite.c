/*==================================================================*\
|                EXIP - Embeddable EXI Processor in C                |
|--------------------------------------------------------------------|
|          This work is licensed under BSD 3-Clause License          |
|  The full license terms and conditions, located in LICENSE-bsd.txt |
\===================================================================*/

/**
 * @file streamWrite.c
 * @brief Implementing the interface to a low-level EXI stream writer
 *
 * @date Aug 23, 2010
 * @author Rumen Kyusakov
 */

#include "streamWrite.h"
#include "ioUtil.h"

errorCode writeNextBit(EXIStream* strm, bool bit_val)
{
    if (strm->buffer.bufLen <= strm->context.bufferIndx) // the whole buffer is filled! flush it!
    {
        Index numBytesWritten = 0;
        if (strm->buffer.ioStrm.readWriteToStream == NULL)
            return EXIP_BUFFER_END_REACHED;
        numBytesWritten
            = strm->buffer.ioStrm.readWriteToStream(strm->buffer.buf, strm->buffer.bufLen, strm->buffer.ioStrm.stream);
        if (numBytesWritten < strm->buffer.bufLen)
            return EXIP_BUFFER_END_REACHED;
        strm->context.bitPointer = 0;
        strm->context.bufferIndx = 0;
    }

    if (bit_val == false)
        strm->buffer.buf[strm->context.bufferIndx]
            = strm->buffer.buf[strm->context.bufferIndx] & (~(1 << REVERSE_BIT_POSITION(strm->context.bitPointer)));
    else
        strm->buffer.buf[strm->context.bufferIndx]
            = strm->buffer.buf[strm->context.bufferIndx] | (1 << REVERSE_BIT_POSITION(strm->context.bitPointer));

    moveBitPointer(strm, 1);
    DEBUG_MSG(INFO, DEBUG_STREAM_IO, ("  @%u:%u", (unsigned int)strm->context.bufferIndx, strm->context.bitPointer));
    return EXIP_OK;
}

errorCode writeNBits(EXIStream* strm, unsigned char nbits, unsigned long bits_val)
{
    unsigned int numBitsWrite = 0; // Number of the bits written so far
    unsigned char tmp = 0;
    int bits_in_byte = 0; // Number of bits written in one iteration
    // Replaced (* 8) with (<< 3) and replaced (nbits & 7) with (nbits % 8)
    unsigned int numBytesToBeWritten = (((unsigned int)nbits) >> 3) + (8 - strm->context.bitPointer < (nbits & 7));

    if (strm->buffer.bufLen <= strm->context.bufferIndx + numBytesToBeWritten) {
        // The buffer end is reached: there are fewer than nbits bits left in the buffer
        // Flush the buffer if possible
        errorCode tmp_err_code = EXIP_UNEXPECTED_ERROR;

        TRY(writeEncodedEXIChunk(strm));
    }

    while (numBitsWrite < nbits) {
        // The rest of the unwritten bits can be put in the current byte from the stream
        if ((unsigned int)(nbits - numBitsWrite) <= (unsigned int)(8 - strm->context.bitPointer))
            bits_in_byte = nbits - numBitsWrite;
        else // The rest of the unwritten bits are more than the bits in the current byte from the stream
            bits_in_byte = 8 - strm->context.bitPointer;

        // Creates a mask of 1s on the fly by shifting 1 and subtracting 1
        unsigned int mask = (1U << bits_in_byte) - 1;
        tmp = (unsigned char)((bits_val >> (nbits - numBitsWrite - bits_in_byte)) & mask);
        tmp = tmp << (8 - strm->context.bitPointer - bits_in_byte);
        // Creates an eraser mask to clear unused bit slots without 8-bit overflow
        unsigned int clear_mask = 0xFFFFFFFFU << (8 - strm->context.bitPointer);
        strm->buffer.buf[strm->context.bufferIndx] = strm->buffer.buf[strm->context.bufferIndx] & clear_mask;
        strm->buffer.buf[strm->context.bufferIndx] = strm->buffer.buf[strm->context.bufferIndx] | tmp;

        numBitsWrite += bits_in_byte;
        moveBitPointer(strm, bits_in_byte);
    }
    DEBUG_MSG(INFO, DEBUG_STREAM_IO, ("  @%u:%u\n", (unsigned int)strm->context.bufferIndx, strm->context.bitPointer));

    return EXIP_OK;
}
