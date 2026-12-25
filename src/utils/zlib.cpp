/*
 *  The Mana Client
 *  Copyright (C) 2004-2009  The Mana World Development Team
 *  Copyright (C) 2009-2026  The Mana Developers
 *
 *  This file is part of The Mana Client.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "utils/zlib.h"

#include "log.h"

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <zlib.h>

/**
 * Inflates either zlib or gzip deflated memory. The inflated memory is
 * expected to be freed by the caller, also when an error is returned.
 *
 * At most \a maxLength bytes are inflated: a stream that would inflate to
 * more fails with Z_BUF_ERROR, as does a stream that ends early. Bytes after
 * the end of the stream are ignored.
 */
int inflateMemory(unsigned char *in, unsigned int inLength,
                  unsigned char *&out, unsigned int &outLength,
                  unsigned int maxLength)
{
    // One byte more than allowed, to tell a stream that fills the buffer
    // exactly from one that is too long.
    const size_t bufferLimit = size_t(maxLength) + 1;
    size_t bufferSize = std::min<size_t>(256 * 1024, bufferLimit);
    int ret;
    z_stream strm;

    out = (unsigned char*) malloc(bufferSize);

    strm.zalloc = Z_NULL;
    strm.zfree = Z_NULL;
    strm.opaque = Z_NULL;
    strm.next_in = in;
    strm.avail_in = inLength;
    strm.next_out = out;
    strm.avail_out = bufferSize;

    ret = inflateInit2(&strm, 15 + 32);

    if (ret != Z_OK)
        return ret;

    do
    {
        if (strm.next_out == nullptr)
        {
            inflateEnd(&strm);
            return Z_MEM_ERROR;
        }

        ret = inflate(&strm, Z_NO_FLUSH);
        assert(ret != Z_STREAM_ERROR);

        switch (ret)
        {
            case Z_NEED_DICT:
                ret = Z_DATA_ERROR;
            case Z_DATA_ERROR:
            case Z_MEM_ERROR:
            case Z_BUF_ERROR: // The input ended before the stream did
                (void) inflateEnd(&strm);
                return ret;
        }

        if (ret != Z_STREAM_END && strm.avail_out == 0)
        {
            if (bufferSize == bufferLimit)
            {
                // The stream inflates to more than maxLength bytes
                inflateEnd(&strm);
                return Z_BUF_ERROR;
            }

            const size_t newSize = std::min(bufferSize * 2, bufferLimit);
            auto *newOut = (unsigned char*) realloc(out, newSize);

            if (newOut == nullptr)
            {
                // The caller frees the old buffer
                inflateEnd(&strm);
                return Z_MEM_ERROR;
            }

            out = newOut;
            strm.next_out = out + bufferSize;
            strm.avail_out = newSize - bufferSize;
            bufferSize = newSize;
        }
    }
    while (ret != Z_STREAM_END);

    const size_t length = bufferSize - strm.avail_out;
    (void) inflateEnd(&strm);

    if (length > maxLength)
        return Z_BUF_ERROR;

    outLength = length;
    return Z_OK;
}

int inflateMemory(unsigned char *in, unsigned int inLength,
                  unsigned char *&out, unsigned int maxLength)
{
    unsigned int outLength = 0;
    int ret = inflateMemory(in, inLength, out, outLength, maxLength);

    if (ret != Z_OK || out == nullptr)
    {
        if (ret == Z_MEM_ERROR)
        {
            Log::error("Out of memory while decompressing data!");
        }
        else if (ret == Z_VERSION_ERROR)
        {
            Log::error("Incompatible zlib version!");
        }
        else if (ret == Z_DATA_ERROR)
        {
            Log::error("Incorrect zlib compressed data!");
        }
        else if (ret == Z_BUF_ERROR)
        {
            Log::error("Truncated or too long zlib compressed data!");
        }
        else
        {
            Log::error("Unknown error while decompressing data!");
        }

        free(out);
        out = nullptr;
        outLength = 0;
    }

    return outLength;
}
