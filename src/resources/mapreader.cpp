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

#include "resources/mapreader.h"

#include "configuration.h"
#include "log.h"
#include "map.h"
#include "tileset.h"

#include "resources/animation.h"
#include "resources/image.h"
#include "resources/resourcemanager.h"

#include "utils/base64.h"
#include "utils/stringutils.h"
#include "utils/zlib.h"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <memory>

// Limit each map and layer to the tile count of a 2048 x 2048 map.
static bool isValidSize(int w, int h)
{
    constexpr int maxTiles = 1 << 22;
    return w > 0 && h > 0 && w <= maxTiles / h;
}

static void readProperties(XML::Node node, Properties* props);

static bool readLayer(XML::Node node, Map *map, const std::string &path);

static Tileset *readTileset(XML::Node node,
                            const std::string &path,
                            Map *map);

static void readTileAnimation(XML::Node tileNode,
                              Tileset *set,
                              unsigned tileGID,
                              Map *map);

static std::string resolveRelativePath(std::string base, std::string relative)
{
    // Remove trailing "/", if present
    size_t i = base.length();
    if (base.at(i - 1) == '/')
        base.erase(i - 1, i);

    while (relative.substr(0, 3) == "../")
    {
        relative.erase(0, 3);  // Remove "../"
        if (!base.empty()) // If base is already empty, we can't trim anymore
        {
            i = base.find_last_of('/');
            if (i == std::string::npos)
                i = 0;
            base.erase(i, base.length()); // Remove deepest folder in base
        }
    }

    // Re-add trailing slash, if needed
    if (!base.empty() && base[base.length() - 1] != '/')
        base += '/';

    return base + relative;
}

Map *MapReader::readMap(const std::string &filename)
{
    Log::info("Attempting to read map {}", filename);
    Map *map = nullptr;

    XML::Document doc(filename);

    XML::Node node = doc.rootNode();

    // Parse the inflated map data
    if (node)
    {
        if (node.name() != "map")
        {
            Log::error("Not a map file ({})!", filename);
        }
        else
        {
            map = readMap(node, filename);
        }
    }
    else
    {
        Log::error("Failed to parse map file {}", filename);
    }

    if (map)
        map->setProperty("_filename", filename);

    return map;
}

Map *MapReader::readMap(XML::Node node, const std::string &path)
{
    // Take the filename off the path
    const std::string pathDir = path.substr(0, path.rfind("/") + 1);

    const int w = node.getProperty("width", 0);
    const int h = node.getProperty("height", 0);
    const int tilew = node.getProperty("tilewidth", -1);
    const int tileh = node.getProperty("tileheight", -1);

    if (tilew <= 0 || tileh <= 0)
    {
        Log::error("MapReader: "
                   "Missing or invalid tilewidth or tileheight attributes "
                   "for map: {}", path);
        return nullptr;
    }

    if (!isValidSize(w, h))
    {
        Log::error("MapReader: Invalid map size {}x{} for map: {}",
                   w, h, path);
        return nullptr;
    }

    auto map = std::make_unique<Map>(w, h, tilew, tileh);

    for (auto childNode : node.children())
    {
        if (childNode.name() == "tileset")
        {
            Tileset *tileset = readTileset(childNode, pathDir, map.get());
            if (tileset)
            {
                map->addTileset(tileset);
            }
        }
        else if (childNode.name() == "layer")
        {
            if (!readLayer(childNode, map.get(), path))
                return nullptr;
        }
        else if (childNode.name() == "properties")
        {
            readProperties(childNode, map.get());
        }
        else if (childNode.name() == "objectgroup")
        {
            // The object group offset is applied to each object individually
            const int tileOffsetX = childNode.getProperty("x", 0);
            const int tileOffsetY = childNode.getProperty("y", 0);
            const int offsetX = tileOffsetX * tilew;
            const int offsetY = tileOffsetY * tileh;

            for (auto objectNode : childNode.children())
            {
                if (objectNode.name() == "object")
                {
                    std::string objType = objectNode.getProperty("type", "");
                    objType = toUpper(objType);

                    if (objType == "NPC" ||
                        objType == "SCRIPT" ||
                        objType == "SPAWN")
                    {
                        // Silently skip server-side objects.
                        continue;
                    }

                    const std::string objName = objectNode.getProperty("name", "");
                    const int objX = objectNode.getProperty("x", 0);
                    const int objY = objectNode.getProperty("y", 0);
                    const int objW = objectNode.getProperty("width", 0);
                    const int objH = objectNode.getProperty("height", 0);

                    Log::info("- Loading object name: {} type: {} at {}:{}",
                              objName, objType,
                              objX, objY);

                    if (objType == "PARTICLE_EFFECT")
                    {
                        if (objName.empty())
                        {
                            Log::warn("No particle file given");
                            continue;
                        }

                        map->addParticleEffect(objName,
                                               objX + offsetX,
                                               objY + offsetY,
                                               objW, objH);
                    }
                    else if (objType == "WARP")
                    {
                        if (config.showWarps)
                        {
                            map->addParticleEffect(paths.particles + paths.portalEffectFile,
                                                   objX + offsetX,
                                                   objY + offsetY,
                                                   objW, objH);
                        }
                    }
                    else
                    {
                        Log::debug("Ignoring unsupported object type {}", objType);
                    }
                }
            }
        }
    }

    map->initializeAmbientLayers();

    return map.release();
}

/**
 * Reads the properties element.
 *
 * @param node  The <code>properties</code> element.
 * @param props The Properties instance to which the properties will
 *              be assigned.
 */
static void readProperties(XML::Node node, Properties *props)
{
    for (auto childNode : node.children())
    {
        if (childNode.name() != "property")
            continue;

        // Example: <property name="name" value="value"/>
        const std::string name = childNode.getProperty("name", "");
        const std::string value = childNode.getProperty("value", "");

        if (!name.empty() && !value.empty())
            props->setProperty(name, value);
    }
}

static void setTile(Map *map, MapLayer *layer, int width, int index, unsigned gid)
{
    // Bits on the far end of the 32-bit global tile ID are used for tile flags
    const unsigned FlippedHorizontallyFlag   = 0x80000000;
    const unsigned FlippedVerticallyFlag     = 0x40000000;
    const unsigned FlippedAntiDiagonallyFlag = 0x20000000;

    // Clear the flags
    // TODO: It would be nice to properly support these flags later
    gid &= ~(FlippedHorizontallyFlag |
             FlippedVerticallyFlag |
             FlippedAntiDiagonallyFlag);

    const Tileset * const set = map->getTilesetWithGid(gid);
    if (layer)
    {
        // Set regular tile on a layer
        Image * const img = set ? set->get(gid - set->getFirstGid()) : nullptr;
        layer->setTile(index, img);

        if (TileAnimation *ani = map->getAnimationForGid(gid))
            ani->addAffectedTile(layer, index);
    }
    else
    {
        // Set collision tile
        if (set && (gid - set->getFirstGid() == 1))
            map->blockTile(index % width, index / width, Map::BLOCKTYPE_WALL);
    }
}

static bool readLayerData(XML::Node data, Map *map, MapLayer *layer, int w, int h)
{
    const auto encoding = data.getProperty("encoding", "");
    const auto compression = data.getProperty("compression", "");
    const int count = w * h;

    if (encoding == "base64")
    {
        if (!compression.empty() && compression != "gzip" && compression != "zlib")
            return false;

        // The base64 decoder treats spaces as plus signs.
        std::string text(data.textContent());
        text.erase(std::remove_if(text.begin(), text.end(),
                                  [](char c) { return c <= ' '; }), text.end());

        int length = 0;
        auto *encoded = reinterpret_cast<const unsigned char *>(text.c_str());
        std::unique_ptr<unsigned char[], decltype(&std::free)> decoded(
            php3_base64_decode(encoded, text.size(), &length), std::free);
        if (!decoded)
            return false;

        // Each tile is one little-endian 32-bit global ID.
        const int bytes = count * 4;
        std::unique_ptr<unsigned char[]> inflated;
        const unsigned char *tiles = decoded.get();
        if (!compression.empty())
        {
            inflated = std::make_unique<unsigned char[]>(bytes);
            if (!inflateMemory(decoded.get(), length, inflated.get(), bytes))
                return false;
            tiles = inflated.get();
        }
        else if (length != bytes)
        {
            return false;
        }

        for (int i = 0; i < count; ++i, tiles += 4)
        {
            const unsigned gid = tiles[0] | tiles[1] << 8 |
                                 tiles[2] << 16 | unsigned(tiles[3]) << 24;
            setTile(map, layer, w, i, gid);
        }
        return true;
    }

    if (!compression.empty())
        return false;

    if (encoding == "csv")
    {
        const auto text = data.textContent();
        if (text.empty())
            return false;

        auto *pos = text.data();
        const auto *end = pos + text.size();
        for (int i = 0; i < count; ++i)
        {
            while (pos != end && *pos <= ' ')
                ++pos;

            unsigned gid;
            const auto result = std::from_chars(pos, end, gid);
            if (result.ec != std::errc())
                return false;

            setTile(map, layer, w, i, gid);

            pos = result.ptr;
            while (pos != end && *pos <= ' ')
                ++pos;
            if (pos == end)
                return i + 1 == count;
            if (*pos++ != ',')
                return false;
        }

        // Allow a trailing comma, but no additional tiles.
        while (pos != end && *pos <= ' ')
            ++pos;
        return pos == end;
    }

    if (!encoding.empty())
        return false;

    int i = 0;
    for (auto tile : data.children())
    {
        if (tile.name() != "tile")
            continue;

        // Read as unsigned since the flip flags occupy the high bits.
        unsigned gid = 0;
        if (i == count)
            return false;
        if (tile.hasAttribute("gid") && !tile.attribute("gid", gid))
            return false;

        setTile(map, layer, w, i, gid);
        ++i;
    }
    return i == count;
}

static bool readLayer(XML::Node node, Map *map, const std::string &path)
{
    // Layers are not necessarily the same size as the map.
    const int w = node.hasAttribute("width") ? node.getProperty("width", 0)
                                             : map->getWidth();
    const int h = node.hasAttribute("height") ? node.getProperty("height", 0)
                                              : map->getHeight();
    auto name = node.getProperty("name", "");
    toLower(name);

    if (!isValidSize(w, h))
    {
        Log::error("MapReader: Invalid size {}x{} of layer '{}' in {}",
                   w, h, name, path);
        return false;
    }

    Log::info("- Loading layer \"{}\"", name);
    MapLayer *layer = nullptr;

    // Collision tiles go directly into the map and have no layer to mask.
    if (name.substr(0, 9) != "collision")
    {
        const int offsetX = node.getProperty("x", 0);
        const int offsetY = node.getProperty("y", 0);
        const bool isFringeLayer = name.substr(0, 6) == "fringe";
        layer = new MapLayer(offsetX, offsetY, w, h, isFringeLayer, map);
        map->addLayer(layer);

        if (auto properties = node.findFirstChildByName("properties"))
        {
            for (auto prop : properties.children())
            {
                if (prop.name() == "property" &&
                    prop.getProperty("name", "") == "Mask")
                    layer->setMask(prop.getProperty("value", 0));
            }
        }
    }

    auto data = node.findFirstChildByName("data");
    if (!data)
    {
        Log::error("MapReader: Missing data for layer '{}' in {}", name, path);
        return false;
    }

    if (!readLayerData(data, map, layer, w, h))
    {
        Log::error("MapReader: Invalid data for layer '{}' in {} "
                   "({}x{}, encoding '{}', compression '{}')",
                   name, path, w, h, data.getProperty("encoding", "xml"),
                   data.getProperty("compression", "none"));
        return false;
    }
    return true;
}

/**
 * Reads a tile set.
 */
static Tileset *readTileset(XML::Node node, const std::string &path,
                            Map *map)
{
    const unsigned firstGid = node.getProperty("firstgid", 0);
    const int margin = node.getProperty("margin", 0);
    const int spacing = node.getProperty("spacing", 0);
    XML::Document *doc = nullptr;
    Tileset *set = nullptr;
    std::string pathDir(path);

    if (node.hasAttribute("source"))
    {
        std::string filename = node.getProperty("source", std::string());
        filename = resolveRelativePath(path, filename);

        doc = new XML::Document(filename);
        node = doc->rootNode();

        // Reset path to be realtive to the tsx file
        pathDir = filename.substr(0, filename.rfind("/") + 1);
    }

    const int tw = node.getProperty("tilewidth", map->getTileWidth());
    const int th = node.getProperty("tileheight", map->getTileHeight());

    for (auto childNode : node.children())
    {
        if (childNode.name() == "image")
        {
            const auto source = childNode.getProperty("source", std::string());
            if (!source.empty())
            {
                std::string sourceStr = resolveRelativePath(pathDir, source);

                ResourceManager *resman = ResourceManager::getInstance();
                auto tilebmp = resman->getImage(sourceStr);

                if (tilebmp)
                {
                    set = new Tileset(tilebmp, tw, th, firstGid, margin,
                                      spacing);
                }
                else
                {
                    Log::error("Failed to load tileset ({})", source);
                }
            }
        }
        else if (set && childNode.name() == "tile")
        {
            const int tileGID = firstGid + childNode.getProperty("id", 0);

            for (auto tileNode : childNode.children())
            {
                if (tileNode.name() == "animation")
                    readTileAnimation(tileNode, set, tileGID, map);
            }
        }
    }

    delete doc;

    return set;
}

static void readTileAnimation(XML::Node tileNode,
                              Tileset *set,
                              unsigned tileGID,
                              Map *map)
{
    Animation ani;
    for (auto frameNode : tileNode.children())
    {
        if (frameNode.name() == "frame")
        {
            const int tileId = frameNode.getProperty("tileid", 0);
            const int duration = frameNode.getProperty("duration", 0);
            ani.addFrame(set->get(tileId), duration, 0, 0);
        }
    }

    if (ani.getLength() > 0)
        map->addAnimation(tileGID, TileAnimation(std::move(ani)));
}
