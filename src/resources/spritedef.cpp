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

#include "resources/spritedef.h"

#include "log.h"
#include "sprite.h"

#include "resources/animation.h"
#include "resources/dye.h"
#include "resources/image.h"
#include "resources/resourcemanager.h"

#include "configuration.h"

#include "utils/format.h"
#include "utils/xml.h"

#include <algorithm>
#include <set>

static std::set<std::string> processedFiles;


Action::~Action() = default;

const Animation *Action::getAnimation(SpriteDirection direction) const
{
    auto i = mAnimations.find(direction);

    // Diagonal directions fall back to up or down, so that sprites without
    // diagonal animations don't need to repeat their up and down ones.
    if (i == mAnimations.end())
        i = mAnimations.find(fallbackDirection(direction));

    // When the given direction is not available, return the first one.
    // (either DEFAULT, or more usually DOWN).
    if (i == mAnimations.end())
        i = mAnimations.begin();

    return i == mAnimations.end() ? nullptr : &i->second;
}

void Action::setAnimation(SpriteDirection direction, Animation animation)
{
    mAnimations[direction] = std::move(animation);
}


/**
 * Converts a string into a SpriteDirection enum.
 */
static SpriteDirection makeSpriteDirection(const std::string &direction)
{
    if (direction.empty() || direction == "default")
        return DIRECTION_DEFAULT;
    if (direction == "up")
        return DIRECTION_UP;
    if (direction == "left")
        return DIRECTION_LEFT;
    if (direction == "right")
        return DIRECTION_RIGHT;
    if (direction == "down")
        return DIRECTION_DOWN;
    if (direction == "upleft")
        return DIRECTION_UPLEFT;
    if (direction == "upright")
        return DIRECTION_UPRIGHT;
    if (direction == "downleft")
        return DIRECTION_DOWNLEFT;
    if (direction == "downright")
        return DIRECTION_DOWNRIGHT;

    return DIRECTION_INVALID;
}

Action *SpriteDef::getAction(const std::string &action) const
{
    auto i = mActions.find(action);

    if (i == mActions.end())
    {
        Log::warn("No action \"{}\" defined!", action);
        return nullptr;
    }

    return i->second;
}

SpriteDef *SpriteDef::load(const std::string &animationFile, int variant,
                           const std::string &extraDye)
{
    std::string::size_type pos = animationFile.find('|');
    std::string palettes;
    if (pos != std::string::npos)
        palettes = animationFile.substr(pos + 1);

    processedFiles.clear();
    processedFiles.insert(animationFile);

    XML::Document doc(animationFile.substr(0, pos));
    XML::Node rootNode = doc.rootNode();

    if (!rootNode || rootNode.name() != "sprite")
    {
        Log::error("Failed to parse {}", animationFile);

        std::string errorFile = paths.sprites + paths.spriteErrorFile;
        if (animationFile != errorFile)
        {
            return load(errorFile, 0, extraDye);
        }

        return nullptr;
    }

    auto *def = new SpriteDef;
    def->mExtraDye = extraDye;
    def->loadSprite(rootNode, variant, palettes);
    def->substituteActions();
    def->updateMinOffsetY();
    return def;
}

void SpriteDef::substituteAction(const std::string &complete, const std::string &with)
{
    if (mActions.find(complete) == mActions.end())
    {
        auto i = mActions.find(with);
        if (i != mActions.end())
        {
            mActions[complete] = i->second;
        }
    }
}

void SpriteDef::updateMinOffsetY()
{
    mMinOffsetY = 0;

    // Only consider the stand action, since other actions (like attack) may
    // temporarily move the sprite far away from its resting position.
    const Action *action = getAction(SpriteAction::STAND);
    if (!action)
        return;

    bool first = true;
    for (const auto &[_, animation] : action->getAnimations())
    {
        for (int i = 0; i < animation.getLength(); ++i)
        {
            const Frame *frame = animation.getFrame(i);
            if (Animation::isTerminator(*frame))
                continue;

            mMinOffsetY = first ? frame->offsetY
                                : std::min(mMinOffsetY, frame->offsetY);
            first = false;
        }
    }
}

void SpriteDef::substituteActions()
{
    substituteAction(SpriteAction::STAND, SpriteAction::DEFAULT);
    substituteAction(SpriteAction::MOVE, SpriteAction::STAND);
    substituteAction(SpriteAction::ATTACK, SpriteAction::STAND);
    substituteAction(SpriteAction::CAST_MAGIC, SpriteAction::ATTACK);
    substituteAction(SpriteAction::USE_ITEM, SpriteAction::CAST_MAGIC);
    substituteAction(SpriteAction::SIT, SpriteAction::STAND);
    substituteAction(SpriteAction::SLEEP, SpriteAction::SIT);
    substituteAction(SpriteAction::HURT, SpriteAction::STAND);
    substituteAction(SpriteAction::DEAD, SpriteAction::HURT);
}

void SpriteDef::loadSprite(XML::Node spriteNode, int variant,
                           const std::string &palettes)
{
    // Get the variant
    const int variantCount = spriteNode.getProperty("variants", 0);
    int variant_offset = 0;

    if (variantCount > 0 && variant < variantCount)
    {
        variant_offset =
            variant * spriteNode.getProperty("variant_offset", 0);
    }

    for (auto node : spriteNode.children())
    {
        if (node.name() == "imageset")
        {
            loadImageSet(node, palettes);
        }
        else if (node.name() == "action")
        {
            loadAction(node, variant_offset);
        }
        else if (node.name() == "include")
        {
            includeSprite(node);
        }
    }
}

void SpriteDef::loadImageSet(XML::Node node, const std::string &palettes)
{
    const std::string name = node.getProperty("name", "");

    // We don't allow redefining image sets. This way, an included sprite
    // definition will use the already loaded image set with the same name.
    if (mImageSets.find(name) != mImageSets.end())
        return;

    const int width = node.getProperty("width", 0);
    const int height = node.getProperty("height", 0);
    std::string imageSrc = node.getProperty("src", "");
    Dye::instantiate(imageSrc, palettes);
    if (!mExtraDye.empty())
    {
        imageSrc += imageSrc.find('|') == std::string::npos ? '|' : ';';
        imageSrc += mExtraDye;
    }

    ResourceManager *resman = ResourceManager::getInstance();
    auto imageSet = resman->getImageSet(imageSrc, width, height);
    if (!imageSet)
    {
        Log::critical("Couldn't load imageset ({})!",
                      imageSrc);
    }

    imageSet->setOffsetX(node.getProperty("offsetX", 0));
    imageSet->setOffsetY(node.getProperty("offsetY", 0));
    mImageSets[name] = imageSet;
}

void SpriteDef::loadAction(XML::Node node, int variant_offset)
{
    const std::string actionName = node.getProperty("name", "");
    const std::string imageSetName = node.getProperty("imageset", "");

    auto si = mImageSets.find(imageSetName);
    if (si == mImageSets.end())
    {
        Log::error("imageset \"{}\" not defined in {}",
                  imageSetName, getIdPath());
        return;
    }
    ImageSet *imageSet = si->second;

    if (actionName == SpriteAction::INVALID)
    {
        Log::warn("Unknown action \"{}\" defined in {}",
                  actionName, getIdPath());
        return;
    }
    auto *action = new Action;
    mActions[actionName] = action;

    // When first action set it as default direction
    if (mActions.size() == 1)
    {
        mActions[SpriteAction::DEFAULT] = action;
    }

    // Load animations
    for (auto animationNode : node.children())
    {
        if (animationNode.name() == "animation")
        {
            loadAnimation(animationNode, action, imageSet, variant_offset);
        }
    }
}

void SpriteDef::loadAnimation(XML::Node animationNode,
                              Action *action, ImageSet *imageSet,
                              int variant_offset)
{
    const std::string directionName =
        animationNode.getProperty("direction", "");
    const SpriteDirection directionType = makeSpriteDirection(directionName);

    if (directionType == DIRECTION_INVALID)
    {
        Log::warn("Unknown direction \"{}\" used in {}",
                  directionName, getIdPath());
        return;
    }

    Animation animation;

    // Get animation frames
    for (auto frameNode : animationNode.children())
    {
        const int delay = frameNode.getProperty("delay", DEFAULT_FRAME_DELAY);
        int offsetX = frameNode.getProperty("offsetX", 0) +
                imageSet->getOffsetX();
        int offsetY = frameNode.getProperty("offsetY", 0) +
                imageSet->getOffsetY();

        if (frameNode.name() == "frame")
        {
            const int index = frameNode.getProperty("index", -1);

            if (index < 0)
            {
                Log::error("No valid value for 'index'");
                continue;
            }

            Image *img = imageSet->get(index + variant_offset);

            if (!img)
            {
                Log::error("No image at index {}", index + variant_offset);
                continue;
            }

            animation.addFrame(img, delay, offsetX, offsetY);
        }
        else if (frameNode.name() == "sequence")
        {
            int start = frameNode.getProperty("start", -1);
            const int end = frameNode.getProperty("end", -1);

            if (start < 0 || end < 0)
            {
                Log::error("No valid value for 'start' or 'end'");
                continue;
            }

            while (end >= start)
            {
                Image *img = imageSet->get(start + variant_offset);

                if (!img)
                {
                    Log::error("No image at index {}", start + variant_offset);
                    break;
                }

                animation.addFrame(img, delay, offsetX, offsetY);
                start++;
            }
        }
        else if (frameNode.name() == "end")
        {
            animation.addTerminator();
        }
    } // for frameNode

    action->setAnimation(directionType, std::move(animation));
}

void SpriteDef::includeSprite(XML::Node includeNode)
{
    std::string filename = includeNode.getProperty("file", "");

    if (filename.empty())
        return;
    filename = paths.sprites + filename;

    if (processedFiles.find(filename) != processedFiles.end())
    {
        Log::warn("Tried to include {} which already is included.",
                  filename);
        return;
    }
    processedFiles.insert(filename);

    XML::Document doc(filename);
    XML::Node rootNode = doc.rootNode();

    if (!rootNode || rootNode.name() != "sprite")
    {
        Log::error("No sprite root node in {}", filename);
        return;
    }

    loadSprite(rootNode, 0);
}

SpriteDef::~SpriteDef()
{
    // Actions are shared, so ensure they are deleted only once.
    std::set<Action*> actions;
    for (const auto &[_, action] : mActions)
        actions.insert(action);

    for (auto action : actions)
        delete action;
}
