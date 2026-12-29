/*
 *  The Mana Client
 *  Copyright (C) 2008  The Legend of Mazzeroth Development Team
 *  Copyright (C) 2008-2009  The Mana World Development Team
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

#include "gui/widgets/popup.h"

#include "resources/iteminfo.h"

class Icon;
class Label;
class Separator;
class TextBox;

/**
 * Returns the theme color ID used for the name of items of the given type.
 */
int getColorIdFromItemType(ItemType type);

/**
 * A popup that displays information about an item.
 */
class ItemPopup : public Popup
{
    public:
        /**
         * Constructor. Initializes the item popup.
         */
        ItemPopup();

        /**
         * Destructor. Cleans up the item popup on deletion.
         */
        ~ItemPopup() override;

        /**
         * Tells the item popup to say: No Item.
         */
        void setNoItem();

        /**
         * Tells in which equipment slot the item is equipped.
         */
        void setEquipmentText(const std::string& text = std::string());

        /**
         * Sets the info to be displayed given a particular item.
         * @param item The item info to display.
         * @param quantity The number of items in the stack.
         * @param showImage Whether the item image should be shown.
         */
        void setItem(const ItemInfo &item, int quantity,
                     bool showImage = false);

        void mouseMoved(gcn::MouseEvent &mouseEvent) override;

    private:
        Label *mItemName;
        TextBox *mItemDesc;
        TextBox *mItemEffect;
        TextBox *mItemWeight;
        Separator *mSeparator;
        TextBox *mItemTotalWeight;
        std::string mItemEquipSlot;
        ItemType mItemType;
        Icon *mIcon;
        std::string mLastItemName;
        std::string mLastItemEquipSlot;
        int mLastItemQuantity = -1;
};
