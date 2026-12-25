/*
 *  The Mana Client
 *  Copyright (C) 2007-2009  The Mana World Development Team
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

#pragma once

/**
 * Inflates either zlib or gzip deflated memory. The inflated memory is
 * expected to be freed by the caller, also when an error is returned.
 *
 * At most \a maxLength bytes are inflated: a stream that would inflate to
 * more fails with Z_BUF_ERROR, as does a stream that ends early. Bytes after
 * the end of the stream are ignored.
 *
 * @return a zlib status code, Z_OK on success
 */
int inflateMemory(unsigned char *in, unsigned int inLength,
                  unsigned char *&out, unsigned int &outLength,
                  unsigned int maxLength);

/**
 * Inflates either zlib or gzip deflated memory into at most \a maxLength
 * bytes, logging any error.
 *
 * @return the inflated length, with \a out set to memory the caller frees,
 *         or 0 on error, with \a out set to nullptr
 */
int inflateMemory(unsigned char *in, unsigned int inLength,
                  unsigned char *&out, unsigned int maxLength);
