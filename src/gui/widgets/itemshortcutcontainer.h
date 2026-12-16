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

#include "gui/dragndrop.h"
#include "gui/widgets/shortcutcontainer.h"

#include <guichan/actionlistener.hpp>

#include <memory>

class ItemPopup;
class TextDialog;
class TextPopup;

/**
 * Shows the slots used to quickly use items and send chat lines.
 *
 * \ingroup GUI
 */
class ItemShortcutContainer : public ShortcutContainer
                            , public DragTarget
                            , private gcn::ActionListener
{
    public:
        ItemShortcutContainer();

        ~ItemShortcutContainer() override;

        /**
         * Draws the items.
         */
        void draw(gcn::Graphics *graphics) override;

        /**
         * Handles mouse when dragged.
         */
        void mouseDragged(gcn::MouseEvent &event) override;

        /**
         * Handles mouse when pressed.
         */
        void mousePressed(gcn::MouseEvent &event) override;

        /**
         * Handles mouse release.
         */
        void mouseReleased(gcn::MouseEvent &event) override;

        bool handleDrop(const Drag &drag, int absX, int absY) override;

    private:
        int getSlotItemId(int index) const override;
        void removeSlot(int index) override;

        void action(const gcn::ActionEvent &event) override;
        void mouseExited(gcn::MouseEvent &event) override;
        void mouseMoved(gcn::MouseEvent &event) override;

        void showSlotMenu(int index, int x, int y);
        void hideTooltips();

        std::unique_ptr<ItemPopup> mItemPopup;
        std::unique_ptr<TextPopup> mChatPopup;
        TextDialog *mChatEditor = nullptr;
};
