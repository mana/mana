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

#include "inventory.h"
#include "eventlistener.h"

#include "gui/widgets/window.h"
#include "gui/widgets/textfield.h"

#include <guichan/actionlistener.hpp>
#include <guichan/keylistener.hpp>
#include <guichan/selectionlistener.hpp>

#include <memory>

class Item;
class ItemContainer;
class ProgressBar;
class TextBox;
class TextPopup;

/**
 * Inventory dialog.
 *
 * \ingroup Interface
 */
class InventoryWindow final : public Window,
                              public gcn::ActionListener,
                              public gcn::KeyListener,
                              public gcn::SelectionListener,
                              public InventoryListener,
                              public EventListener
{
    public:
        InventoryWindow(Inventory *inventory);

        ~InventoryWindow() override;

        /**
         * Called when receiving actions from the widgets.
         */
        void action(const gcn::ActionEvent &event) override;

        /**
         * Returns the selected item.
         */
        Item *getSelectedItem() const;

        /**
         * Handles closing of the window
         */
        void widgetHidden(const gcn::Event &event) override;

        /**
         * Handles the mouse clicks.
         */
        void mouseClicked(gcn::MouseEvent &event) override;

        /**
         * Explains why the use buttons are disabled when hovering them while
         * the storage is open.
         */
        void mouseMoved(gcn::MouseEvent &event) override;

        void mouseExited(gcn::MouseEvent &event) override;

        /**
         * Handles the key releases.
         */
        void keyReleased(gcn::KeyEvent &event) override;

        /**
         * Updates labels to currently selected item.
         */
        void valueChanged(const gcn::SelectionEvent &event) override;

        /**
         * Closes the Storage Window, as well as telling the server that the
         * window has been closed.
         */
        void close() override;

        /**
         * Updates the buttons.
         */
        void updateButtons();

        bool isInputFocused() const;

        static bool isAnyInputFocused();

        void slotsChanged(Inventory *inventory) override;

        bool isMainInventory() const { return mInventory->isMainInventory(); }

        void event(Event::Channel channel, const Event &event) override;

    private:
        /**
         * Moves all of an item in this window to the storage, or from the
         * storage to the inventory.
         */
        void moveItem(const Item *item);

        /**
         * Updates the weight bar.
         */
        void updateWeight();


        using WindowList = std::list<InventoryWindow *>;
        static WindowList instances;

        Inventory *mInventory;
        ItemContainer *mItems;

        TextField *mFilterText;

        std::string mWeight, mSlots;

        gcn::Button *mUseButton, *mEquipButton, *mDropButton,
                    *mOutfitButton, *mStoreButton, *mRetrieveButton;

        gcn::Label *mWeightLabel, *mSlotsLabel, *mFilterLabel;

        ProgressBar *mWeightBar, *mSlotsBar;

        std::unique_ptr<TextPopup> mTextPopup;  /**< Main inventory only */
};

extern InventoryWindow *inventoryWindow;
