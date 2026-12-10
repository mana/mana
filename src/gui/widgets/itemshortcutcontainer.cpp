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

#include "gui/widgets/itemshortcutcontainer.h"

#include "graphics.h"
#include "inventory.h"
#include "item.h"
#include "itemshortcut.h"
#include "keyboardconfig.h"
#include "playerinfo.h"

#include "gui/inventorywindow.h"
#include "gui/gui.h"
#include "gui/itempopup.h"
#include "gui/popupmenu.h"
#include "gui/textdialog.h"
#include "gui/textpopup.h"
#include "gui/truetypefont.h"
#include "gui/viewport.h"

#include "resources/image.h"
#include "resources/theme.h"

#include "utils/gettext.h"
#include "utils/stringutils.h"

#include <guichan/actionevent.hpp>

namespace
{
class ChatShortcutDialog final : public TextDialog
{
    public:
        explicit ChatShortcutDialog(int index)
            : TextDialog(_("Chat shortcut"),
                         _("Enter a line to send to the active chat tab."))
            , mIndex(index)
        {
            setText(itemShortcut->getSlot(index).text);
        }

        void action(const gcn::ActionEvent &event) override
        {
            if (event.getId() != "CANCEL" &&
                !itemShortcut->setChat(mIndex, getText()))
            {
                setPrompt(_("Enter one nonempty line of chat."));
                return;
            }

            TextDialog::action(event);
        }

    private:
        int mIndex;
};
}

ItemShortcutContainer::ItemShortcutContainer()
    : mItemPopup(new ItemPopup)
    , mChatPopup(new TextPopup)
{
    mMaxItems = itemShortcut->getSlotCount();
}

ItemShortcutContainer::~ItemShortcutContainer()
{
    delete mChatEditor;
}

void ItemShortcutContainer::draw(gcn::Graphics *graphics)
{
    cleanupFallbackItems();

    auto *g = static_cast<Graphics*>(graphics);
    auto theme = gui->getTheme();
    auto &skin = theme->getSkin(SkinType::ShortcutBox);

    graphics->setFont(getFont());

    const auto &textColor = Theme::getThemeColor(Theme::TEXT);
    const auto &equippedColor = Theme::getThemeColor(Theme::ITEM_EQUIPPED);

    for (int i = 0; i < mMaxItems; i++)
    {
        WidgetState state;
        state.x = (i % mGridWidth) * mBoxWidth;
        state.y = (i / mGridWidth) * mBoxHeight;
        skin.draw(g, state);

        // Draw item keyboard shortcut.
        const char *key = SDL_GetKeyName(
                    keyboard.getKeyValue(KeyboardConfig::KEY_SHORTCUT_1 + i));
        graphics->setColor(textColor);
        g->drawText(key,
                    state.x + skin.padding + 2,
                    state.y + skin.padding + 2,
                    gcn::Graphics::LEFT);

        const auto &slot = itemShortcut->getSlot(i);
        if (slot.type == ItemShortcut::SlotType::Chat)
        {
            drawChatShortcutIcon(g,
                                 state.x + mBoxWidth / 2,
                                 state.y + mBoxHeight * 2 / 3,
                                 isSlotDragged(i) ? 128 : 255);
        }

        if (slot.type != ItemShortcut::SlotType::Item)
            continue;

        Item *item = getDisplayItem(slot.id);
        const bool isGhost = item->getQuantity() == 0;
        const float alpha = isGhost ? 0.25f : (isSlotDragged(i) ? 0.5f : 1.0f);

        if (Image *image = item->getImage())
        {
            image->setAlpha(alpha);
            g->drawImage(image,
                        state.x + skin.padding,
                        state.y + skin.padding);
        }

        std::string caption;
        if (item->getQuantity() > 1)
            caption = toString(item->getQuantity());
        else if (item->isEquipped())
            caption = "Eq.";
        else
            continue;

        auto color = item->isEquipped() ? equippedColor : textColor;
        color.a = alpha * 255.f;

        g->setColor(color);
        g->drawText(caption,
                    state.x + mBoxWidth / 2,
                    state.y + mBoxHeight - 14,
                    gcn::Graphics::CENTER);
    }
}

int ItemShortcutContainer::getSlotItemId(int index) const
{
    return itemShortcut->getItem(index);
}

void ItemShortcutContainer::mouseDragged(gcn::MouseEvent &event)
{
    if (event.getButton() != gcn::MouseEvent::LEFT ||
        gui->getActiveDrag() || mClickedIndex == -1)
        return;

    const auto &slot = itemShortcut->getSlot(mClickedIndex);
    if (slot.type == ItemShortcut::SlotType::Chat)
    {
        hideTooltips();
        gui->startDrag(Drag::fromChatShortcut(this, mClickedIndex));
    }
    else if (slot.type == ItemShortcut::SlotType::Item)
    {
        hideTooltips();
        gui->startDrag(Drag::fromItemShortcut(getDisplayItem(slot.id), this,
                                             mClickedIndex));
    }
}

void ItemShortcutContainer::mousePressed(gcn::MouseEvent &event)
{
    const int index = getIndexFromGrid(event.getX(), event.getY());
    if (index == -1)
        return;

    if (event.getButton() == gcn::MouseEvent::LEFT)
    {
        mClickedIndex = index;
        if (itemShortcut->isItemSelected() && inventoryWindow->isVisible())
        {
            itemShortcut->setItem(index);
            itemShortcut->setItemSelected(-1);
            mClickedIndex = -1;
        }
    }
    else if (event.getButton() == gcn::MouseEvent::RIGHT)
    {
        mClickedIndex = -1;
        int x, y;
        getAbsolutePosition(x, y);
        showSlotMenu(index, x + event.getX(), y + event.getY());
    }
}

void ItemShortcutContainer::showSlotMenu(int index, int x, int y)
{
    hideTooltips();

    auto &menu = viewport->getPopupMenu();
    menu.clear();

    const auto &slot = itemShortcut->getSlot(index);
    if (slot.type == ItemShortcut::SlotType::Item)
    {
        if (Item *item = PlayerInfo::getInventory()->findItem(slot.id))
        {
            menu.addItemActions(nullptr, item, true);
            menu.addSeparator();
        }
    }

    menu.addItem(slot.type == ItemShortcut::SlotType::Chat
                     ? _("Edit chat shortcut...") : _("Set chat shortcut..."),
                 [this, index] {
        mChatEditor = new ChatShortcutDialog(index);
        mChatEditor->addActionListener(this);
    });

    if (slot.type != ItemShortcut::SlotType::None)
    {
        menu.addItem(_("Clear shortcut"), [index] {
            itemShortcut->removeSlot(index);
        });
    }

    menu.showAt(x, y);
}

void ItemShortcutContainer::action(const gcn::ActionEvent &)
{
    // TextDialog schedules itself for deletion after notifying its listeners.
    mChatEditor = nullptr;
}

void ItemShortcutContainer::mouseReleased(gcn::MouseEvent &event)
{
    if (event.getButton() == gcn::MouseEvent::LEFT)
    {
        if (itemShortcut->isItemSelected())
            itemShortcut->setItemSelected(-1);

        const int index = getIndexFromGrid(event.getX(), event.getY());
        if (index != -1 && mClickedIndex == index)
            itemShortcut->useSlot(index);

        mClickedIndex = -1;
    }
}

void ItemShortcutContainer::removeSlot(int index)
{
    itemShortcut->removeSlot(index);
}

bool ItemShortcutContainer::handleDrop(const Drag &drag, int absX, int absY)
{
    const int index = getIndexFromAbsolute(absX, absY);
    if (index == -1)
        return false;

    if (drag.source == this)
    {
        if (drag.sourceIndex != index)
            itemShortcut->swapSlots(drag.sourceIndex, index);
        return true;
    }

    if (!drag.item)
        return false;

    itemShortcut->setItem(index, drag.item->getId());
    return true;
}

void ItemShortcutContainer::mouseMoved(gcn::MouseEvent &event)
{
    hideTooltips();
    const int index = getIndexFromGrid(event.getX(), event.getY());
    if (index == -1 || gui->getActiveDrag())
        return;

    int x, y;
    getAbsolutePosition(x, y);
    x += event.getX();
    y += event.getY();
    const auto &slot = itemShortcut->getSlot(index);
    if (slot.type == ItemShortcut::SlotType::Chat)
    {
        const int screenWidth = graphics->getWidth();
        mChatPopup->setMaxWidth(screenWidth);
        const int textWidth = screenWidth - 2 * mChatPopup->getPadding();
        const auto *font = static_cast<TrueTypeFont *>(mChatPopup->getFont());

        std::string preview = slot.text;
        if (font->getWidth(preview) > textWidth)
        {
            const std::string ellipsis = "…";
            preview.resize(font->measureString(
                    preview.c_str(), textWidth - font->getWidth(ellipsis)));
            preview += ellipsis;
        }

        mChatPopup->show(x, y, _("Uses the active chat tab"), preview);
    }
    else if (slot.type == ItemShortcut::SlotType::Item)
    {
        if (Item *item = PlayerInfo::getInventory()->findItem(slot.id))
        {
            mItemPopup->setItem(item->getInfo());
            mItemPopup->position(x, y);
        }
    }
}

void ItemShortcutContainer::mouseExited(gcn::MouseEvent &event)
{
    hideTooltips();
}

void ItemShortcutContainer::hideTooltips()
{
    mItemPopup->setVisible(false);
    mChatPopup->setVisible(false);
}
