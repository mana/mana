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

#pragma once

#include "resources/resource.h"

#include <ctime>
#include <string>
#include <unordered_map>

class Image;
class ImageSet;
class Music;
class SoundEffect;
class ParticleEffectDef;
class SpriteDef;

/**
 * A class for loading and managing resources.
 */
class ResourceManager
{
    friend class Resource;

    public:
        ResourceManager();

        /**
         * Destructor. Cleans up remaining resources, warning about resources
         * that were still referenced.
         */
        ~ResourceManager();

        /**
         * Adds a directory or archive to the search path. If append is true
         * then the directory is added to the end of the search path, otherwise
         * it is added at the front.
         *
         * @return <code>true</code> on success, <code>false</code> otherwise.
         */
        static bool addToSearchPath(const std::string &path, bool append);

        /**
        * Searches for zip files and adds them to the search path.
        */
        static void searchAndAddArchives(const std::string &path,
                                         const std::string &ext,
                                         bool append);

        /**
         * Returns the real path to a file. Note that this method will always
         * return a path, it does not check whether the file exists.
         *
         * @param file The file to get the real path to.
         * @return The real path.
         */
        static std::string getPath(const std::string &file);

        /**
         * Loads the Image resource found at the given identifier path. The
         * path can include a dye specification after a '|' character.
         */
        ResourceRef<Image> getImage(const std::string &idPath);

        /**
         * Loads the Music resource found at the given path.
         */
        ResourceRef<Music> getMusic(const std::string &path);

        /**
         * Loads the SoundEffect resource found at the given path.
         */
        ResourceRef<SoundEffect> getSoundEffect(const std::string &path);

        /**
         * Loads a image set based on the image referenced by the given path
         * and the supplied sprite sizes.
         */
        ResourceRef<ImageSet> getImageSet(const std::string &imagePath, int w, int h);

        /**
         * Loads a SpriteDef based on a given path and the supplied variant,
         * optionally with an extra dye applied to all of its images.
         */
        ResourceRef<SpriteDef> getSprite(const std::string &path,
                                         int variant = 0,
                                         const std::string &extraDye = {});

        /**
         * Loads a particle effect definition. The file name may be followed
         * by a '|' and a set of dye palettes to apply to its images.
         */
        ResourceRef<ParticleEffectDef> getParticleEffect(const std::string &effectFile);

        /**
         * Returns an instance of the class, creating one if it does not
         * already exist.
         */
        static ResourceManager *getInstance();

        /**
         * Deletes the class instance if it exists.
         */
        static void deleteInstance();

    private:
        /**
         * Looks up a resource, creating it with the generator function if it
         * does not exist. Does not increment the reference count of the
         * resource.
         *
         * @param idPath    The resource identifier path.
         * @param generator A function for generating the resource.
         * @return A valid resource or <code>nullptr</code> if the resource could
         *         not be generated.
         */
        template<typename Generator>
        Resource *get(const std::string &idPath, Generator &&generator)
        {
            if (Resource *resource = find(idPath))
                return resource;
            return insert(idPath, generator());
        }

        /**
         * Looks up a resource by its identifier path, reviving it from the
         * orphaned resources if necessary. Returns <code>nullptr</code> if the
         * resource is not loaded.
         */
        Resource *find(const std::string &idPath);

        /**
         * Inserts a freshly generated resource under the given identifier
         * path. A null resource is passed through unchanged.
         */
        Resource *insert(const std::string &idPath, Resource *resource);

        /**
         * Releases a resource, placing it in the set of orphaned resources.
         * Only called from Resource::decRef,
         */
        void release(Resource *);

        /**
         * Removes a resource from the list of resources managed by the
         * resource manager. Only called from Resource::decRef,
         */
        void remove(Resource *);

        void cleanOrphans();

        static ResourceManager *instance;
        std::unordered_map<std::string, Resource *> mResources;
        std::unordered_map<std::string, Resource *> mOrphanedResources;
        time_t mOldestOrphan = 0;
        uint64_t mNextInsertionOrder = 0;
};
