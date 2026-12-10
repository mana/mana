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

#include "itemshortcut.h"

#include "configuration.h"
#include "event.h"
#include "inventory.h"
#include "item.h"
#include "playerinfo.h"

#include "gui/chatwindow.h"

#include <algorithm>
#include <utility>

ItemShortcut *itemShortcut;

ItemShortcut::ItemShortcut()
{
    for (const auto &shortcut : config.itemShortcuts)
    {
        if (shortcut.index < 0 || shortcut.index >= SHORTCUT_ITEMS)
            continue;

        if (shortcut.type == "chat")
            setChat(shortcut.index, shortcut.text);
        else if (shortcut.type.empty() || shortcut.type == "item")
            setItem(shortcut.index, shortcut.id);
    }
}

void ItemShortcut::save() const
{
    config.itemShortcuts.clear();

    for (int i = 0; i < SHORTCUT_ITEMS; i++)
    {
        const Slot &slot = mSlots[i];

        switch (slot.type)
        {
            case SlotType::None:
                break;
            case SlotType::Item:
                config.itemShortcuts.push_back({ i, slot.id, {}, {} });
                break;
            case SlotType::Chat:
                config.itemShortcuts.push_back({ i, -1, "chat", slot.text });
                break;
        }
    }
}

void ItemShortcut::setItem(int index, int itemId)
{
    if (itemId < 0)
        removeSlot(index);
    else
        mSlots[index] = { SlotType::Item, itemId, {} };
}

bool ItemShortcut::setChat(int index, const std::string &text)
{
    // Chat shortcuts must fit on one line and be safe to store in XML.
    const bool hasControlCharacter = std::any_of(text.begin(), text.end(),
        [](unsigned char ch) { return ch < ' ' && ch != '\t'; });
    if (hasControlCharacter || text.find_first_not_of(" \t") == std::string::npos)
        return false;

    mSlots[index] = { SlotType::Chat, -1, text };
    return true;
}

void ItemShortcut::swapSlots(int first, int second)
{
    std::swap(mSlots[first], mSlots[second]);
}

void ItemShortcut::useSlot(int index)
{
    const Slot &slot = mSlots[index];

    if (slot.type == SlotType::Chat)
    {
        chatWindow->chatInput(slot.text);
        return;
    }

    if (slot.type != SlotType::Item || slot.id == 0)
        return;

    Item *item = PlayerInfo::getInventory()->findItem(slot.id);
    if (item && item->getQuantity())
    {
        if (item->isEquippable())
        {
            if (item->isEquipped())
                item->doEvent(Event::DoUnequip);
            else
                item->doEvent(Event::DoEquip);
        }
        else
        {
            item->doEvent(Event::DoUse);
        }
    }
}
