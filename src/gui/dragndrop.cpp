/*
 *  The Mana Client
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

#include "gui/dragndrop.h"

#include "graphics.h"

#include "resources/emotedb.h"
#include "resources/image.h"
#include "resources/theme.h"
#include "utils/stringutils.h"

#include <guichan/color.hpp>

void Drag::draw(Graphics *graphics, int mouseX, int mouseY) const
{
    if (sourceType == SourceType::ChatShortcut)
    {
        drawChatShortcutIcon(graphics, mouseX, mouseY);
        return;
    }

    const Item *dragItem = item.get();
    Image *image = dragItem ? dragItem->getImage() : nullptr;
    if (!image && emoteId >= 0)
        image = EmoteDB::get(emoteId).image;
    if (!image)
        return;

    const int x = mouseX - image->getWidth() / 2;
    const int y = mouseY - image->getHeight() / 2;

    image->setUseColor(true);
    graphics->setColor(gcn::Color(0, 0, 0, 128));
    graphics->drawImage(image, x + 2, y + 2);
    image->setUseColor(false);

    image->setAlpha(1.0f);
    graphics->drawImage(image, x, y);

    if (dragItem && dragItem->getQuantity() > 1)
    {
        graphics->setColor(Theme::getThemeColor(Theme::TEXT));
        graphics->drawText(toString(dragItem->getQuantity()),
                           x + image->getWidth() / 2,
                           y + image->getHeight(),
                           gcn::Graphics::CENTER);
    }
}

void drawChatShortcutIcon(Graphics *graphics, int x, int y, int alpha)
{
    auto color = Theme::getThemeColor(Theme::TEXT);
    color.a = alpha;
    graphics->setColor(color);

    graphics->drawRectangle(gcn::Rectangle(x - 9, y - 7, 18, 12));
    graphics->drawLine(x - 6, y + 4, x - 6, y + 7);
    graphics->drawLine(x - 6, y + 7, x - 3, y + 4);
    graphics->drawLine(x - 5, y - 3, x + 4, y - 3);
    graphics->drawLine(x - 5, y, x + 1, y);
}
