/*
 *  The Mana Client
 *  Copyright (C) 2013-2026  The Mana Developers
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

#include "resources/settingsmanager.h"

#include "resources/attributes.h"
#include "resources/emotedb.h"
#include "resources/hairdb.h"
#include "resources/itemdb.h"
#include "resources/monsterdb.h"
#include "resources/npcdb.h"
#include "resources/abilitydb.h"
#include "resources/questdb.h"
#include "resources/statuseffectdb.h"

#include "net/net.h"

#include "utils/filesystem.h"
#include "utils/path.h"
#include "utils/xml.h"

#include "configuration.h"
#include "log.h"
#include "units.h"

#include <string>
#include <set>
#include <map>

namespace SettingsManager
{
    static std::set<std::string> mIncludedFiles;
    static std::map<std::string, std::string> mOptions;

    static bool loadFile(const std::string &filename);

    void load()
    {
        // initialize managers
        paths = {};
        Attributes::init();
        hairDB.init();
        itemDb->init();
        MonsterDB::init();
        QuestDB::init();
        AbilityDB::init();
        NPCDB::init();
        EmoteDB::init();
        StatusEffectDB::init();
        Units::init();

        // load stuff from settings
        if (!loadFile("settings.xml"))
        {
            // fall back to loading certain known files for TMW compatibility
            bool loaded = loadFile("paths.xml");
            loaded |= loadFile("items.xml");
            loaded |= loadFile("monsters.xml");
            loaded |= loadFile("npcs.xml");
            loaded |= loadFile("emotes.xml");
            loaded |= loadFile("status-effects.xml");
            loaded |= loadFile("itemcolors.xml");
            loaded |= loadFile("units.xml");

            if (!loaded)
                Log::error("Failed to load any of the game data files");
        }

        deserialize(mOptions, paths);
        mOptions.clear();

        Attributes::checkStatus();
        hairDB.checkStatus();
        itemDb->checkStatus();
        MonsterDB::checkStatus();
        AbilityDB::checkStatus();
        NPCDB::checkStatus();
        EmoteDB::checkStatus();
        StatusEffectDB::checkStatus();
        Units::checkStatus();

        if (Net::getNetworkType() == ServerType::ManaServ)
        {
            Attributes::informItemDB();
        }
    }

    void unload()
    {
        StatusEffectDB::unload();
        EmoteDB::unload();
        NPCDB::unload();
        AbilityDB::unload();
        MonsterDB::unload();
        QuestDB::unload();
        if (itemDb)
            itemDb->unload();
        hairDB.unload();
        Attributes::unload();
    }

    /**
     * Loads a settings file.
     */
    static bool loadFile(const std::string &filename)
    {
        Log::info("Loading game settings from {}", filename);

        XML::Document doc(filename);
        XML::Node node = doc.rootNode();

        // add file to include set
        mIncludedFiles.insert(filename);

        // FIXME: check root node's name when bjorn decides it's time
        if (!node /*|| node.name() != "settings" */)
        {
            Log::info("Settings Manager: {} is not a valid settings file!", filename);
            return false;
        }

        if (node.name() == "monsters")
        {
            if (node.hasAttribute("offset"))
            {
                MonsterDB::setMonsterIdOffset(node.getProperty("offset", 0));
            }
        }

        // go through every node
        for (auto childNode : node.children())
        {
            if (childNode.name() == "include")
            {
                // include an other file
                std::string includeFile = childNode.getProperty("file", std::string());

                if (!includeFile.empty())
                {
                    // build absolute path
                    const auto path = utils::path(filename);
                    includeFile = utils::cleanPath(utils::joinPaths(path, includeFile));
                }
                else
                {
                    // try to get name property, which has an absolute value
                    includeFile = childNode.getProperty("name", std::string());
                }

                // check if file property was given
                if (!includeFile.empty())
                {
                    const bool optional = childNode.getBoolProperty("optional", false);

                    // check if we're not entering a loop
                    if (mIncludedFiles.find(includeFile) != mIncludedFiles.end())
                    {
                        Log::warn("Circular include loop detecting while including {} from {}", includeFile, filename);
                    }
                    else if (!loadFile(includeFile))
                    {
                        // An optional include may be missing, but a file that
                        // is present should load without errors.
                        if (optional && !FS::exists(includeFile))
                        {
                            Log::info("Skipped missing optional include {} in {}",
                                      includeFile, filename);
                        }
                        else
                        {
                            Log::error("Failed to load {} included from {}",
                                       includeFile, filename);
                        }
                    }
                }
                else
                {
                    Log::error("<include> element without 'file' or 'name' attribute in {}", filename);
                }
            }
            else if (childNode.name() == "option")
            {
                // options from paths.xml
                std::string name = childNode.getProperty("name", std::string());
                std::string value = childNode.getProperty("value", std::string());

                if (!name.empty())
                    mOptions[name] = value;
                else
                    Log::warn("option without a name found in {}", filename);
            }
            else if (childNode.name() == "attribute")
            {
                Attributes::readAttributeNode(childNode, filename);
            }
            else if (childNode.name() == "points")
            {
                Attributes::readPointsNode(childNode, filename);
            }
            else if (childNode.name() == "color")
            {
                hairDB.readHairColorNode(childNode, filename);
            }
            else if (childNode.name() == "list")
            {
                // todo: consider if we need a "color DB", but in tmwa clientdata
                // I only see hair colors in the itemcolors.xml file.
                const std::string name = childNode.getProperty("name", std::string());
                if (name == "hair")
                {
                    for (auto hairColorNode : childNode.children())
                    {
                        if (hairColorNode.name() == "color")
                            hairDB.readHairColorNode(hairColorNode, filename);
                    }
                }
            }
            else if (childNode.name() == "item")
            {
                itemDb->readItemNode(childNode, filename);
            }
            else if (childNode.name() == "monster")
            {
                MonsterDB::readMonsterNode(childNode, filename);
            }
            else if (childNode.name() == "ability")
            {
                AbilityDB::readAbilityNode(childNode, filename);
            }
            else if (childNode.name() == "npc")
            {
                NPCDB::readNPCNode(childNode, filename);
            }
            else if (childNode.name() == "var")
            {
                QuestDB::readQuestVarNode(childNode, filename);
            }
            else if (childNode.name() == "emote")
            {
                EmoteDB::readEmoteNode(childNode, filename);
            }
            else if (childNode.name() == "status-effect")
            {
                StatusEffectDB::readStatusEffectNode(childNode, filename);
            }
            else if (childNode.name() == "unit")
            {
                Units::readUnitNode(childNode, filename);
            }
        }

        mIncludedFiles.erase(filename);
        return true;
    }
}
