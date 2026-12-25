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

#include "gui/inventorywindow.h"

#include "client.h"
#include "inventory.h"
#include "item.h"
#include "units.h"
#include "keyboardconfig.h"
#include "playerinfo.h"

#include "gui/itemamountwindow.h"
#include "gui/setup.h"
#include "gui/textpopup.h"
#include "gui/viewport.h"

#include "gui/widgets/button.h"
#include "gui/widgets/itemcontainer.h"
#include "gui/widgets/label.h"
#include "gui/widgets/layout.h"
#include "gui/widgets/progressbar.h"
#include "gui/widgets/scrollarea.h"

#include "resources/iteminfo.h"
#include "resources/theme.h"

#include "utils/format.h"
#include "utils/gettext.h"
#include "utils/stringutils.h"

#include <guichan/font.hpp>
#include <guichan/mouseinput.hpp>

#include <cstdint>
#include <string>

// These names are here because we want translations for these "use button"
// texts to be available since they are used by items read from XML.
static constexpr const char *useTexts[] = {
    N_("Activate"),
    N_("Dig"),
    N_("Drink"),
    N_("Eat"),
    N_("Open"),
    N_("Read"),
    N_("Recall"),
    N_("Squeeze"),
    N_("Unbundle"),
    N_("Use"),
};

InventoryWindow::WindowList InventoryWindow::instances;

InventoryWindow::InventoryWindow(Inventory *inventory):
    Window(inventory->isMainInventory() ? _("Inventory") : _("Storage")),
    mInventory(inventory),
    mFilterText(new TextField)
{
    listen(Event::AttributesChannel);

    setWindowName(isMainInventory() ? "Inventory" : "Storage");
    setupWindow->registerWindowForReset(this);
    setResizable(true);
    setCloseButton(true);
    setSaveVisible(true);

    setDefaultSize(387, 307, WindowAlignment::Center);
    setMinWidth(316);
    setMinHeight(179);
    addKeyListener(this);

    mFilterText->setWidth(150);
    mFilterText->addKeyListener(this);

    mItems = new ItemContainer(mInventory);
    mItems->addSelectionListener(this);

    auto invenScroll = new ScrollArea(mItems);
    invenScroll->setHorizontalScrollPolicy(gcn::ScrollArea::SHOW_NEVER);

    mSlotsLabel = new Label(_("Slots:"));
    mFilterLabel = new Label(_("Search:"));
    mSlotsBar = new ProgressBar(0.0f, 100, 20, Theme::PROG_INVY_SLOTS);

    if (isMainInventory())
    {
        std::string equip = _("Equip");
        std::string use = _("Use");
        std::string unequip = _("Unequip");

        std::string longestUseString = getFont()->getWidth(equip) >
                                       getFont()->getWidth(use) ? equip : use;

        if (getFont()->getWidth(longestUseString) <
            getFont()->getWidth(unequip))
        {
            longestUseString = unequip;
        }

        mEquipButton = new Button(_("Equip"), "equip", this);
        mUseButton = new Button(_("Activate"), "activate", this);
        mDropButton = new Button(_("Drop..."), "drop", this);
        mOutfitButton = new Button(_("Outfits"), "outfit", this);

        mWeightLabel = new Label(_("Weight:"));
        mWeightBar = new ProgressBar(0.0f, 100, 20, Theme::PROG_WEIGHT);

        place(0, 0, mWeightLabel).setPadding(3);
        place(1, 0, mWeightBar, 3);
        place(4, 0, mSlotsLabel).setPadding(3);
        place(5, 0, mSlotsBar, 3);
        place(0, 1, mFilterLabel, 4);
        place(1, 1, mFilterText, 4);
        place(0, 2, invenScroll, 8).setPadding(3);
        place(0, 3, mUseButton);
        place(1, 3, mEquipButton);
        place(3, 3, mDropButton);
        place(7, 3, mOutfitButton);

        updateWeight();

        mTextPopup = std::make_unique<TextPopup>();
        listen(Event::StorageChannel);
    }
    else
    {
        mStoreButton = new Button(_("Store"), "store", this);
        mRetrieveButton = new Button(_("Retrieve"), "retrieve", this);

        place(0, 0, mSlotsLabel).setPadding(3);
        place(1, 0, mSlotsBar, 3);
        place(0, 1, mFilterLabel).setPadding(3);
        place(1, 1, mFilterText, 3);
        place(0, 2, invenScroll, 4, 4);
        place(0, 6, mStoreButton);
        place(1, 6, mRetrieveButton);
    }

    Layout &layout = getLayout();
    layout.setRowHeight(2, Layout::AUTO_SET);

    mInventory->addInventoryListener(this);

    instances.push_back(this);

    loadWindowState();
    slotsChanged(mInventory);

    if (!isMainInventory())
    {
        setVisible(true);
        PlayerInfo::setStorageCount(PlayerInfo::getStorageCount() + 1);
    }
}

InventoryWindow::~InventoryWindow()
{
    instances.remove(this);
    mInventory->removeInventoryListener(this);

    if (!isMainInventory())
        PlayerInfo::setStorageCount(PlayerInfo::getStorageCount() - 1);
}

void InventoryWindow::action(const gcn::ActionEvent &event)
{
    if (event.getId() == "outfit")
    {
        extern Window *outfitWindow;
        outfitWindow->setVisible(!outfitWindow->isVisible());
        if (outfitWindow->isVisible())
        {
            outfitWindow->requestMoveToTop();
        }
    }
    else if (event.getId() == "store")
    {
        if (!inventoryWindow->isVisible()) return;

        Item *item = inventoryWindow->getSelectedItem();
        if (!item)
            return;

        ItemAmountWindow::showWindow(ItemAmountWindow::StoreAdd, this, item);
    }

    Item *item = mItems->getSelectedItem();
    if (!item)
        return;

    if (event.getId() == "activate")
    {
        item->doEvent(Event::DoUse);
    }
    else if (event.getId() == "equip")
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
    else if (event.getId() == "drop")
    {
        ItemAmountWindow::showWindow(ItemAmountWindow::ItemDrop, this, item);
    }
    else if (event.getId() == "retrieve")
    {
        Item *item = mItems->getSelectedItem();
        if (!item)
            return;

        ItemAmountWindow::showWindow(ItemAmountWindow::StoreRemove, this,
                                     item);
    }
}

Item *InventoryWindow::getSelectedItem() const
{
    return mItems->getSelectedItem();
}

void InventoryWindow::widgetHidden(const gcn::Event &event)
{
    Window::widgetHidden(event);
    mItems->hidePopup();

    if (mTextPopup)
        mTextPopup->setVisible(false);
}

void InventoryWindow::mouseClicked(gcn::MouseEvent &event)
{
    Window::mouseClicked(event);

    // Clicks on the other widgets in the window end up here as well
    if (event.getSource() != mItems)
        return;

    Item *item = mItems->getSelectedItem();
    if (!item)
        return;

    if (event.getButton() == gcn::MouseEvent::LEFT)
    {
        const bool storageOpen = PlayerInfo::getStorageCount() > 0;

        if (storageOpen &&
            (event.isShiftPressed() ||
             keyboard.isKeyActive(KeyboardConfig::KEY_EMOTE)))
        {
            moveItem(item);
        }
        // Not using the slot index, since the inventory and the storage have
        // the same indexes
        else if (isDoubleClick((int)(intptr_t)item))
        {
            if (storageOpen)
            {
                // Whole stacks are only moved with a modifier key
                if (item->getQuantity() == 1)
                    moveItem(item);
            }
            else if (item->getInfo().activatable)
            {
                action(gcn::ActionEvent(mUseButton,
                                        mUseButton->getActionEventId()));
            }
            else if (item->isEquippable())
            {
                action(gcn::ActionEvent(mEquipButton,
                                        mEquipButton->getActionEventId()));
            }
        }
    }
    else if (event.getButton() == gcn::MouseEvent::RIGHT)
    {
        /* Convert relative to the window coordinates to absolute screen
         * coordinates.
         */
        const int mx = event.getX() + getX();
        const int my = event.getY() + getY();
        viewport->showPopup(this, mx, my, item, isMainInventory());
    }
}

void InventoryWindow::mouseMoved(gcn::MouseEvent &event)
{
    Window::mouseMoved(event);

    if (!mTextPopup)
        return;

    // The buttons can't show this themselves, since disabled widgets don't
    // receive mouse events
    if (PlayerInfo::getStorageCount() > 0 &&
        (event.getSource() == mUseButton || event.getSource() == mEquipButton))
    {
        mTextPopup->show(event.getX() + getX(), event.getY() + getY(),
                         _("Items can't be used while the storage is open."));
    }
    else
    {
        mTextPopup->setVisible(false);
    }
}

void InventoryWindow::mouseExited(gcn::MouseEvent &event)
{
    Window::mouseExited(event);

    if (mTextPopup)
        mTextPopup->setVisible(false);
}

void InventoryWindow::moveItem(const Item *item)
{
    const bool store = isMainInventory();

    Event event = item->createEvent(Event::DoMove);
    event.setInt("amount", item->getQuantity());
    event.setInt("source", store ? Inventory::INVENTORY : Inventory::STORAGE);
    event.setInt("destination",
                 store ? Inventory::STORAGE : Inventory::INVENTORY);
    event.trigger(Event::ItemChannel);
}

void InventoryWindow::keyReleased(gcn::KeyEvent &event)
{
    if (isInputFocused())
        mItems->setFilter(mFilterText->getText());
}

void InventoryWindow::valueChanged(const gcn::SelectionEvent &event)
{
    if (!mInventory->isMainInventory())
        return;

    updateButtons();
}

void InventoryWindow::updateButtons()
{
    Item *item = mItems->getSelectedItem();

    if (!item || item->getQuantity() == 0)
    {
        mUseButton->setEnabled(false);
        mEquipButton->setEnabled(false);
        mDropButton->setEnabled(false);
        return;
    }

    const bool canUse = PlayerInfo::getStorageCount() == 0;

    mDropButton->setEnabled(true);

    mEquipButton->setCaption(item->isEquipped() ? _("Unequip") : _("Equip"));
    mEquipButton->setEnabled(canUse && item->isEquippable());
    mEquipButton->adjustSize();

    auto &itemInfo = item->getInfo();
    mUseButton->setEnabled(canUse && itemInfo.activatable);
    mUseButton->setCaption(gettext(
        itemInfo.useText.empty() ? useTexts[0] : itemInfo.useText.c_str()));

    mDropButton->setCaption(item->getQuantity() > 1 ? _("Drop...") : _("Drop"));
    mDropButton->adjustSize();
}

void InventoryWindow::close()
{
    // Only hide the window here. The storage window is deleted by the
    // inventory handler, since it can't outlive the inventory it displays.
    setVisible(false);

    if (!isMainInventory())
    {
        Event event(Event::DoCloseInventory);
        event.setInt("type", mInventory->getType());
        event.trigger(Event::ItemChannel);
    }
}

void InventoryWindow::event(Event::Channel channel, const Event &event)
{
    if (event.getType() == Event::UpdateAttribute)
    {
        const int id = event.getInt("id");
        if (id == TOTAL_WEIGHT || id == MAX_WEIGHT)
            updateWeight();
    }
    else if (event.getType() == Event::StorageCount)
    {
        updateButtons();
    }
}

void InventoryWindow::updateWeight()
{
    if (!isMainInventory())
        return;

    const int total = PlayerInfo::getAttribute(TOTAL_WEIGHT);
    const int max = PlayerInfo::getAttribute(MAX_WEIGHT);

    if (max <= 0)
        return;

    // Adjust progress bar
    mWeightBar->setProgress((float) total / max);
    mWeightBar->setText(fmt::format("{}/{}", Units::formatWeight(total),
                                    Units::formatWeight(max)));
}

bool InventoryWindow::isInputFocused() const
{
    return mFilterText->isFocused();
}

bool InventoryWindow::isAnyInputFocused()
{
    for (auto instance : instances)
        if (instance->isInputFocused())
            return true;

    return false;
}

void InventoryWindow::slotsChanged(Inventory *inventory)
{
    if (inventory == mInventory)
    {
        const int usedSlots = mInventory->getNumberOfSlotsUsed();
        const int maxSlots = mInventory->getSize();

        mSlotsBar->setProgress((float) usedSlots / maxSlots);
        mSlotsBar->setText(fmt::format("{}/{}", usedSlots, maxSlots));
    }
}
