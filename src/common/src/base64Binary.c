/*
 * base64Binary.c - Base64 encode/decode for xs:base64Binary values
 *
 * Copyright (c) 2025, Eric Richardson
 * Licensed under the Apache License, Version 2.0.
 * See the LICENSE file in the project root for full license text.
 */

#include "base64Binary.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Encode binary data to Base64 string
// Caller must allocate output using encodeBufferSize(len)
// Writes '\0' terminator
// Returns actual length (not including '\0') in *outLen
void encodeBase64Binary(const uint8_t* in, size_t len, char* out, size_t* outLen)
{
    static const char base64Table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

    size_t i = 0, j = 0;
    while (i + 2 < len) {
        out[j++] = base64Table[(in[i] >> 2) & 0x3F];
        out[j++] = base64Table[((in[i] & 0x03) << 4) | ((in[i + 1] & 0xF0) >> 4)];
        out[j++] = base64Table[((in[i + 1] & 0x0F) << 2) | ((in[i + 2] & 0xC0) >> 6)];
        out[j++] = base64Table[in[i + 2] & 0x3F];
        i += 3;
    }

    if (i < len) {
        out[j++] = base64Table[(in[i] >> 2) & 0x3F];
        if (i + 1 < len) {
            out[j++] = base64Table[((in[i] & 0x03) << 4) | ((in[i + 1] & 0xF0) >> 4)];
            out[j++] = base64Table[(in[i + 1] & 0x0F) << 2];
            out[j++] = '=';
        } else {
            out[j++] = base64Table[(in[i] & 0x03) << 4];
            out[j++] = '=';
            out[j++] = '=';
        }
    }

    out[j] = '\0'; // null-terminate
    *outLen = j; // store actual string length
}

size_t encodeBufferSize(size_t len)
{
    // 4 chars for every 3 bytes, rounded up
    // Add space for null terminator
    return ((len + 2) / 3) * 4 + 1;
}

/* Value 0-63 of a base64 character, or -1 if c is not one */
static int base64Value(unsigned char c)
{
    if (c >= 'A' && c <= 'Z')
        return c - 'A';
    if (c >= 'a' && c <= 'z')
        return c - 'a' + 26;
    if (c >= '0' && c <= '9')
        return c - '0' + 52;
    if (c == '+')
        return 62;
    if (c == '/')
        return 63;
    return -1;
}

static inline bool isInvalidChar(unsigned char c)
{
    return base64Value(c) < 0;
}

// Decode Base64 string into binary data
// Caller must allocate output using decodeBufferSize(inLen)
// Returns number of bytes written in *outLen
// Returns 0 on success, nonzero on error
int decodeBase64Binary(const char* in, size_t inLen, uint8_t* out, size_t* outLen)
{
    if (inLen % 4 != 0)
        return -1; // invalid length

    size_t i = 0, j = 0;
    while (i < inLen) {
        unsigned char c1 = (unsigned char)in[i++];
        unsigned char c2 = (unsigned char)in[i++];
        unsigned char c3 = (unsigned char)in[i++];
        unsigned char c4 = (unsigned char)in[i++];

        if (isInvalidChar(c1) || isInvalidChar(c2)
            || (c3 != '=' && isInvalidChar(c3))
            || (c4 != '=' && isInvalidChar(c4))) {
            return -2; // invalid character
        }

        uint32_t b1 = (uint32_t)base64Value(c1);
        uint32_t b2 = (uint32_t)base64Value(c2);
        uint32_t b3 = (c3 == '=') ? 0 : (uint32_t)base64Value(c3);
        uint32_t b4 = (c4 == '=') ? 0 : (uint32_t)base64Value(c4);

        out[j++] = (uint8_t)((b1 << 2) | (b2 >> 4));
        if (c3 != '=') {
            out[j++] = (uint8_t)(((b2 & 0x0F) << 4) | (b3 >> 2));
            if (c4 != '=') {
                out[j++] = (uint8_t)(((b3 & 0x03) << 6) | b4);
            }
        }
    }

    *outLen = j;
    return 0; // success
}

size_t decodeBufferSize(size_t in)
{
    return (in / 4) * 3;
}
