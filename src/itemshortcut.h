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

#include <cstdint>
#include <string>

#define SHORTCUT_ITEMS 12

/**
 * The slots in the item shortcut bar.
 */
class ItemShortcut
{
    public:
        enum class SlotType : std::uint8_t
        {
            None,
            Item,
            Chat
        };

        struct Slot
        {
            SlotType type = SlotType::None;
            int id = -1;
            std::string text;
        };

        ItemShortcut();

        int getSlotCount() const
        { return SHORTCUT_ITEMS; }

        const Slot &getSlot(int index) const
        { return mSlots[index]; }

        int getItem(int index) const
        {
            const Slot &slot = mSlots[index];
            return slot.type == SlotType::Item ? slot.id : -1;
        }

        void setItem(int index, int itemId);

        void setItem(int index)
        { setItem(index, mItemSelected); }

        bool isItemSelected() const
        { return mItemSelected > -1; }

        void setItemSelected(int itemId)
        { mItemSelected = itemId; }

        /**
         * Assigns a chat line. Returns false for blank text or control characters
         * other than a tab.
         */
        bool setChat(int index, const std::string &text);

        void swapSlots(int first, int second);

        void removeSlot(int index)
        { mSlots[index] = {}; }

        void useSlot(int index);
        void save() const;

    private:
        Slot mSlots[SHORTCUT_ITEMS];
        int mItemSelected = -1;
};

extern ItemShortcut *itemShortcut;
