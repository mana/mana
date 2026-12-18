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

#include "utils/xml.h"

#include <libxml/xmlerror.h>

#include "log.h"

#include "utils/filesystem.h"

#include <string_view>

namespace XML
{
    struct XMLContext
    {
        std::string file;
        bool reportedError = false;
    };

#if LIBXML_VERSION >= 21200
    static void xmlLogger(void *ctx, const xmlError *error)
#else
    static void xmlLogger(void *ctx, xmlErrorPtr error)
#endif
    {
        auto *context = static_cast<XMLContext*>(ctx);

        const bool warning = error->level == XML_ERR_WARNING;
        if (context && !warning)
            context->reportedError = true;

        std::string_view message = error->message ? error->message : "XML parse error";
        if (!message.empty() && message.back() == '\n')
            message.remove_suffix(1);

        Log::message(warning ? Log::Priority::Warn : Log::Priority::Error,
                     fmt::format("{}:{}: {}", context ? context->file : "XML",
                                 error->line, message));

        // No need to keep errors around
        xmlCtxtResetLastError(error->ctxt);
    }

    Document::Document(const std::string &filename, bool useResman):
        mDoc(nullptr)
    {
        XMLContext ctx;
        ctx.file = filename;
        xmlSetStructuredErrorFunc(&ctx, xmlLogger);

        size_t size;
        char *data = nullptr;

        if (useResman)
            data = (char *) FS::loadFile(filename, size);
        else
            data = (char *) SDL_LoadFile(filename.c_str(), &size);

        if (data)
        {
            mDoc = xmlParseMemory(data, size);
            SDL_free(data);

            if (!mDoc && !ctx.reportedError)
                Log::error("Failed to parse XML file {}", filename);
        }
        else if (useResman && FS::exists(filename))
        {
            Log::error("Failed to read {}: {}", filename, SDL_GetError());
        }
        else
        {
            Log::info("Error loading {}: {}", filename, SDL_GetError());
        }

        xmlSetStructuredErrorFunc(nullptr, xmlLogger);
    }

    Document::~Document()
    {
        if (mDoc)
            xmlFreeDoc(mDoc);
    }

    void init()
    {
        // Initialize libxml2 and check for potential ABI mismatches between
        // compiled version and the shared library actually used.
        xmlInitParser();
        LIBXML_TEST_VERSION;

        // Handle libxml2 error messages
        xmlSetStructuredErrorFunc(nullptr, xmlLogger);
    }


    Writer::Writer(const std::string &fileName)
    {
        mWriter = xmlNewTextWriterFilename(fileName.c_str(), 0);
        if (!mWriter)
        {
            Log::info("Error creating XML writer for file {}", fileName);
            return;
        }

        xmlTextWriterSetIndent(mWriter, 1);
        xmlTextWriterStartDocument(mWriter, nullptr, nullptr, nullptr);
    }

    Writer::~Writer()
    {
        if (!mWriter)
            return;

        xmlTextWriterEndDocument(mWriter);
        xmlFreeTextWriter(mWriter);
    }

} // namespace XML
