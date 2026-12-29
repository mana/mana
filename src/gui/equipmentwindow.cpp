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

#include "gui/widgets/button.h"

#include "being.h"
#include "equipment.h"
#include "graphics.h"
#include "inventory.h"
#include "item.h"
#include "localplayer.h"
#include "playerinfo.h"

#include "gui/equipmentwindow.h"
#include "gui/gui.h"
#include "gui/itempopup.h"
#include "gui/setup.h"
#include "gui/viewport.h"

#include "gui/widgets/playerbox.h"
#include "net/inventoryhandler.h"
#include "net/net.h"

#include "resources/image.h"
#include "resources/iteminfo.h"
#include "resources/resourcemanager.h"
#include "resources/theme.h"

#include "utils/gettext.h"
#include "utils/stringutils.h"

#include <guichan/font.hpp>

EquipmentWindow::EquipmentWindow(Equipment *equipment):
    Window(_("Equipment")),
    mEquipment(equipment)
{
    mItemPopup = new ItemPopup;
    setupWindow->registerWindowForReset(this);

    // Control that shows the Player
    auto *playerBox = new PlayerBox;
    playerBox->setDimension(gcn::Rectangle(50, 80, 74, 123));
    playerBox->setPlayer(local_player);

    setWindowName("Equipment");
    setCloseButton(true);
    setSaveVisible(true);
    setContentSize(175, 290);
    setDefaultSize(getWidth(), getHeight(), WindowAlignment::Center);
    loadWindowState();

    mUnequip = new Button(_("Unequip"), "unequip", this);
    const gcn::Rectangle &area = getChildrenArea();
    mUnequip->setPosition(area.width  - mUnequip->getWidth() - getPadding(),
                          area.height - mUnequip->getHeight() - getPadding());
    mUnequip->setEnabled(false);

    add(playerBox);
    add(mUnequip);
}

EquipmentWindow::EquipmentWindow(const Being *player):
    Window(player->getName()),
    mEquipment(PlayerInfo::getEquipment()),
    mPlayer(player)
{
    mItemPopup = new ItemPopup;

    auto *playerBox = new PlayerBox(player);
    playerBox->setDimension(gcn::Rectangle(50, 80, 74, 123));
    add(playerBox);

    setCloseButton(true);
    setContentSize(175, 290);
    center();
    setVisible(true);

    listen(Event::ActorSpriteChannel);
}

EquipmentWindow::~EquipmentWindow()
{
    delete mItemPopup;
}

void EquipmentWindow::draw(gcn::Graphics *graphics)
{
    Window::draw(graphics);

    auto *g = static_cast<Graphics*>(graphics);

    auto theme = gui->getTheme();
    auto &boxSkin = theme->getSkin(SkinType::EquipmentBox);

    // Draw equipment boxes
    const int boxCount = mEquipment->getSlotNumber();
    for (int i = 0; i < boxCount; ++i)
    {
        Position boxPos = Net::getInventoryHandler()->getBoxPosition(i);
        boxPos.x += getPadding();
        boxPos.y += getTitleBarHeight();

        WidgetState boxState(gcn::Rectangle(boxPos.x, boxPos.y, boxSkin.width, boxSkin.height));
        if (i == mSelected)
            boxState.flags |= STATE_SELECTED;

        boxSkin.draw(g, boxState);

        Item *item = getEquipment(i);
        float alpha = 1.0f;

        if (item)
        {
            const Drag *drag = gui->getActiveDrag();
            if (drag && drag->source == this && drag->sourceIndex == i)
                alpha = 0.5f;
        }
        else if ((item = getTwoHandedWeaponBlocking(i)))
        {
            // Show the weapon faded, since it merely blocks this slot
            alpha = 0.5f;
        }

        if (item)
        {
            if (Image *image = item->getImage())
            {
                image->setAlpha(alpha);
                g->drawImage(image,
                             boxPos.x + boxSkin.padding,
                             boxPos.y + boxSkin.padding);
            }

            if (i == TmwAthena::EQUIP_PROJECTILE_SLOT)
            {
                graphics->setFont(getFont());
                g->setColor(Theme::getThemeColor(Theme::TEXT));
                graphics->drawText(toString(item->getQuantity()),
                                   boxPos.x + boxSkin.width / 2,
                                   boxPos.y - getFont()->getHeight(),
                                   gcn::Graphics::CENTER);
            }
        }
        else
        {
            auto &icon = Net::getInventoryHandler()->getBoxIcon(i);
            if (!icon.empty())
                if (auto image = theme->getIcon(icon))
                    g->drawImage(image, boxPos.x + boxSkin.padding, boxPos.y + boxSkin.padding);

            if (!isSlotKnown(i))
            {
                const int fontHeight = getFont()->getHeight();

                g->setFont(getFont());
                g->setColor(Theme::getThemeColor(Theme::TEXT));
                g->drawText("?",
                            boxPos.x + boxSkin.width / 2,
                            boxPos.y + (boxSkin.height - fontHeight) / 2,
                            gcn::Graphics::CENTER);
            }
        }
    }
}

/**
 * Returns whether we know what is in the given equipment slot, which is not
 * the case for all slots of other players.
 */
bool EquipmentWindow::isSlotKnown(int slotIndex) const
{
    return !mPlayer ||
           Net::getInventoryHandler()->getEquipmentSpriteSlot(slotIndex) >= 0;
}

/**
 * Returns the item in the given equipment slot, if any. For other players, it
 * is based on the items shown on their character.
 */
Item *EquipmentWindow::getEquipment(int slotIndex) const
{
    if (!mPlayer)
        return mEquipment->getEquipment(slotIndex);

    auto *inventoryHandler = Net::getInventoryHandler();
    const int spriteSlot = inventoryHandler->getEquipmentSpriteSlot(slotIndex);
    const int itemId = spriteSlot >= 0 ? mPlayer->getSpriteID(spriteSlot) : 0;
    if (itemId <= 0)
        return nullptr;

    auto &item = mPlayerItems[slotIndex];
    if (!item || item->getId() != itemId)
        item = std::make_unique<Item>(itemId, 1);

    return item.get();
}

/**
 * Returns the two-handed weapon blocking the given slot, if any. A two-handed
 * weapon is equipped in the first hand slot, but also blocks the second one.
 */
Item *EquipmentWindow::getTwoHandedWeaponBlocking(int slotIndex) const
{
    // The slot constants below don't apply to manaserv
    if (Net::getNetworkType() == ServerType::ManaServ)
        return nullptr;

    if (slotIndex != TmwAthena::EQUIP_FIGHT2_SLOT)
        return nullptr;

    Item *item = getEquipment(TmwAthena::EQUIP_FIGHT1_SLOT);
    if (item && item->getInfo().type == ITEM_EQUIPMENT_TWO_HANDS_WEAPON)
        return item;

    return nullptr;
}

void EquipmentWindow::close()
{
    Window::close();

    if (mPlayer)
        scheduleDelete();
}

void EquipmentWindow::event(Event::Channel channel, const Event &event)
{
    if (channel == Event::ActorSpriteChannel &&
        event.getType() == Event::Destroyed &&
        event.getActor("source") == mPlayer)
    {
        // This hides the window, so the player is no longer accessed
        close();
    }
}

void EquipmentWindow::action(const gcn::ActionEvent &event)
{
    if (event.getId() == "unequip" && mSelected > -1)
    {
        mEquipment->triggerUnequip(mSelected);
        setSelected(-1);
    }
}

/**
 * Allows equipping items by dragging them from the inventory, shortcuts, or outfits.
 */
bool EquipmentWindow::handleDrop(const Drag &drag, int absX, int absY)
{
    if (mPlayer)
        return false;

    if (drag.source == this)
    {
        int widgetX = 0;
        int widgetY = 0;
        getAbsolutePosition(widgetX, widgetY);

        const int dropIndex = getBoxIndex(absX - widgetX, absY - widgetY);
        return dropIndex == drag.sourceIndex;
    }

    if (drag.sourceType != Drag::SourceType::Inventory &&
        drag.sourceType != Drag::SourceType::ItemShortcut &&
        drag.sourceType != Drag::SourceType::Outfit)
        return false;

    Item *item = drag.item.get();
    if (!item)
        return false;

    if (!item->isEquippable() || item->isEquipped())
        return true;

    item->doEvent(Event::DoEquip);
    return true;
}

/**
 * Returns an index of an equipment box at the given position, or -1 if there
 * is no box.
 */
int EquipmentWindow::getBoxIndex(int x, int y) const
{
    auto &boxSkin = gui->getTheme()->getSkin(SkinType::EquipmentBox);

    // Translate coordinates to content area
    const auto childrenArea = const_cast<EquipmentWindow*>(this)->getChildrenArea();
    x -= childrenArea.x;
    y -= childrenArea.y;

    const int boxCount = mEquipment->getSlotNumber();
    for (int i = 0; i < boxCount; ++i)
    {
        const Position boxPos = Net::getInventoryHandler()->getBoxPosition(i);
        const gcn::Rectangle tRect(boxPos.x, boxPos.y, boxSkin.width, boxSkin.height);
        if (tRect.isPointInRect(x, y))
            return i;
    }

    return -1;
}

/**
 * Returns the item shown in the equipment box at the given position, if any.
 */
Item *EquipmentWindow::getItem(int x, int y) const
{
    const int index = getBoxIndex(x, y);
    if (index == -1)
        return nullptr;

    if (Item *item = getEquipment(index))
        return item;

    return getTwoHandedWeaponBlocking(index);
}

std::string EquipmentWindow::getSlotName(int x, int y) const
{
    const int index = getBoxIndex(x, y);
    return index != -1 ? mEquipment->getSlotName(index) : std::string();
}

void EquipmentWindow::mousePressed(gcn::MouseEvent& mouseEvent)
{
    Window::mousePressed(mouseEvent);

    // The equipment of other players can only be looked at
    if (mPlayer)
        return;

    if (mouseEvent.getButton() == gcn::MouseEvent::LEFT)
        mClickedIndex = -1;

    const int x = mouseEvent.getX();
    const int y = mouseEvent.getY();
    Item *item = nullptr;

    const int index = getBoxIndex(x, y);
    if (index != -1)
    {
        item = mEquipment->getEquipment(index);
        if (item)
        {
            setSelected(index);
            if (mouseEvent.getButton() == gcn::MouseEvent::LEFT)
            {
                mClickedIndex = index;
                mMoved = false;
            }
        }
    }

    if (mouseEvent.getButton() == gcn::MouseEvent::RIGHT)
    {
        if (item)
        {
            /* Convert relative to the window coordinates to absolute screen
             * coordinates.
             */
            const int mx = x + getX();
            const int my = y + getY();
            viewport->showPopup(this, mx, my, item, true, false);
        }
    }
}

void EquipmentWindow::mouseDragged(gcn::MouseEvent &event)
{
    Window::mouseDragged(event);

    if (event.getButton() != gcn::MouseEvent::LEFT)
        return;

    if (mMoved)
        return;

    if (!gui->getActiveDrag() && mClickedIndex != -1)
    {
        if (Item *item = mEquipment->getEquipment(mClickedIndex))
        {
            gui->startDrag(Drag::fromEquipment(item, this, mClickedIndex));
        }
    }
}

void EquipmentWindow::mouseMoved(gcn::MouseEvent &event)
{
    Window::mouseMoved(event);

    const int x = event.getX();
    const int y = event.getY();

    // Show ItemTooltip
    std::string slotName = getSlotName(x, y);
    if (!slotName.empty() && isSlotKnown(getBoxIndex(x, y)))
    {
        mItemPopup->setEquipmentText(slotName);

        if (Item *item = getItem(x, y))
            mItemPopup->setItem(item->getInfo());
        else
            mItemPopup->setNoItem();

        mItemPopup->position(x + getX(), y + getY());
    }
    else
    {
        mItemPopup->setVisible(false);
    }
}

void EquipmentWindow::mouseExited(gcn::MouseEvent &event)
{
    Window::mouseExited(event);

    mItemPopup->setVisible(false);
}

void EquipmentWindow::dragFinished(const Drag &drag, DragResult result)
{
    if (result == DragResult::Ignored &&
        drag.source == this &&
        drag.sourceIndex >= 0)
    {
        mEquipment->triggerUnequip(drag.sourceIndex);
    }

    mClickedIndex = -1;
}

void EquipmentWindow::setSelected(int index)
{
    mSelected = index;
    mUnequip->setEnabled(mSelected != -1);
}
