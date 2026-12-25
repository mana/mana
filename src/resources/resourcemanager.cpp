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

#include "resources/resourcemanager.h"

#include "client.h"
#include "log.h"

#include "resources/dye.h"
#include "resources/image.h"
#include "resources/imageset.h"
#include "resources/music.h"
#include "resources/soundeffect.h"
#include "resources/particleeffectdef.h"
#include "resources/spritedef.h"

#include "utils/filesystem.h"

#include <SDL_image.h>

#include <algorithm>
#include <cassert>
#include <memory>
#include <vector>

#include <sys/time.h>

ResourceManager *ResourceManager::instance = nullptr;

ResourceManager::ResourceManager()
{
    Log::info("Initializing resource manager...");
}

ResourceManager::~ResourceManager()
{
    mResources.merge(mOrphanedResources);

    // Delete in reverse order of insertion. Since a resource is inserted
    // after the resources it references, this deletes each resource before
    // the ones it references, and only actual leaks are still referenced.
    std::vector<Resource *> resources;
    resources.reserve(mResources.size());

    for (auto &[_, resource] : mResources)
        resources.push_back(resource);

    std::sort(resources.begin(), resources.end(),
              [] (const Resource *a, const Resource *b) {
        return a->mInsertionOrder > b->mInsertionOrder;
    });

    for (Resource *resource : resources)
    {
        if (resource->mRefCount > 0)
        {
            Log::info("ResourceManager::~ResourceManager() cleaning up {} "
                      "reference{} to {}",
                      resource->mRefCount,
                      (resource->mRefCount == 1) ? "" : "s",
                      resource->mIdPath);
        }

        // Deleting the resource releases the ones it references, which are
        // still in the maps to be found by release().
        delete resource;
    }
}

void ResourceManager::cleanOrphans()
{
    // Delete orphaned resources after 30 seconds.
    time_t oldest = time(nullptr);
    const time_t threshold = oldest - 30;

    if (mOrphanedResources.empty() || mOldestOrphan >= threshold)
        return;

    // Collect the expired orphans first, since deleting a resource may orphan
    // the resources it references, which would invalidate the iterator.
    std::vector<Resource *> expired;
    for (auto iter = mOrphanedResources.begin(); iter != mOrphanedResources.end(); )
    {
        Resource *res = iter->second;
        const time_t t = res->mTimeStamp;
        if (t >= threshold)
        {
            if (t < oldest)
                oldest = t;
            ++iter;
        }
        else
        {
            expired.push_back(res);
            iter = mOrphanedResources.erase(iter);
        }
    }

    for (Resource *res : expired)
    {
        Log::info("Deleting orphaned resource: {}", res->mIdPath);
        delete res;
    }

    mOldestOrphan = oldest;
}

bool ResourceManager::addToSearchPath(const std::string &path, bool append)
{
    if (!FS::addToSearchPath(path, append))
    {
        Log::warn("Couldn't add search path: {} ({})", path, FS::getLastError());
        return false;
    }
    Log::info("Added search path: {}", path);
    return true;
}

void ResourceManager::searchAndAddArchives(const std::string &path,
                                           const std::string &ext,
                                           bool append)
{
    const char *dirSep = FS::getDirSeparator();

    for (auto fileName : FS::enumerateFiles(path))
    {
        const size_t len = strlen(fileName);

        if (len > ext.length() && ext == (fileName + (len - ext.length())))
        {
            std::string file = path + fileName;
            if (auto realDir = FS::getRealDir(file))
            {
                std::string archive = std::string(*realDir) + dirSep + file;
                addToSearchPath(archive, append);
            }
        }
    }
}

std::string ResourceManager::getPath(const std::string &file)
{
    // Get the real directory of the file
    auto realDir = FS::getRealDir(file);
    std::string path;

    if (realDir)
    {
        path = std::string(*realDir) + "/" + file;
    }
    else
    {
        // if not found in search path return the default path
        path = Client::getPackageDirectory() + "/" + file;
    }

    return path;
}

Resource *ResourceManager::find(const std::string &idPath)
{
    // Check if the id exists, and return the value if it does.
    auto resIter = mResources.find(idPath);
    if (resIter != mResources.end())
    {
        return resIter->second;
    }

    resIter = mOrphanedResources.find(idPath);
    if (resIter != mOrphanedResources.end())
    {
        Resource *res = resIter->second;
        mResources.insert(mOrphanedResources.extract(resIter));
        return res;
    }

    return nullptr;
}

Resource *ResourceManager::insert(const std::string &idPath, Resource *resource)
{
    if (resource)
    {
        resource->mIdPath = idPath;
        resource->mInsertionOrder = mNextInsertionOrder++;
        mResources[idPath] = resource;
        cleanOrphans();
    }

    return resource;
}

ResourceRef<Music> ResourceManager::getMusic(const std::string &path)
{
    return static_cast<Music*>(get(path, [&] () -> Resource * {
        if (SDL_RWops *rw = FS::openBufferedRWops(path))
            return Music::load(rw);

        return nullptr;
    }));
}

ResourceRef<SoundEffect> ResourceManager::getSoundEffect(const std::string &path)
{
    return static_cast<SoundEffect*>(get(path, [&] () -> Resource * {
        if (SDL_RWops *rw = FS::openBufferedRWops(path))
            return SoundEffect::load(rw);

        return nullptr;
    }));
}

ResourceRef<Image> ResourceManager::getImage(const std::string &idPath)
{
    return static_cast<Image*>(get(idPath, [&] () -> Resource * {
        std::string path = idPath;
        std::string::size_type p = path.find('|');
        std::unique_ptr<Dye> d;
        if (p != std::string::npos)
        {
            d = std::make_unique<Dye>(path.substr(p + 1));
            path = path.substr(0, p);
        }
        SDL_RWops *rw = FS::openRWops(path);
        if (!rw)
            return nullptr;

        Resource *res = d ? Image::load(rw, *d)
                          : Image::load(rw);
        return res;
    }));
}

ResourceRef<ImageSet> ResourceManager::getImageSet(const std::string &imagePath,
                                                   int w, int h)
{
    const std::string idPath = imagePath + "[" + std::to_string(w) + "x" +
                               std::to_string(h) + "]";

    return static_cast<ImageSet*>(get(idPath, [&] () -> Resource * {
        auto img = getImage(imagePath);
        if (!img)
            return nullptr;

        return new ImageSet(img, w, h);
    }));
}

ResourceRef<SpriteDef> ResourceManager::getSprite(const std::string &path,
                                                  int variant,
                                                  const std::string &extraDye)
{
    std::string idPath = path + "[" + std::to_string(variant) + "]";
    if (!extraDye.empty())
        idPath += "[" + extraDye + "]";

    return static_cast<SpriteDef*>(get(idPath, [&] () -> Resource * {
        return SpriteDef::load(path, variant, extraDye);
    }));
}

ResourceRef<ParticleEffectDef> ResourceManager::getParticleEffect(const std::string &effectFile)
{
    return static_cast<ParticleEffectDef*>(get(effectFile, [&] () -> Resource * {
        return ParticleEffectDef::load(effectFile);
    }));
}

void ResourceManager::release(Resource *res)
{
    auto resIter = mResources.find(res->mIdPath);

    // The resource has to exist
    assert(resIter != mResources.end() && resIter->second == res);

    const time_t timestamp = time(nullptr);

    res->mTimeStamp = timestamp;
    if (mOrphanedResources.empty())
        mOldestOrphan = timestamp;

    mOrphanedResources.insert(mResources.extract(resIter));
}

void ResourceManager::remove(Resource *res)
{
    mResources.erase(res->mIdPath);
}

ResourceManager *ResourceManager::getInstance()
{
    // Create a new instance if necessary.
    if (!instance)
        instance = new ResourceManager;
    return instance;
}

void ResourceManager::deleteInstance()
{
    delete instance;
    instance = nullptr;
}
